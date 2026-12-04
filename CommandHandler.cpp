/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CommandHandler.cpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jbastiat <marvin@d42.fr>                   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/12/04 12:01:22 by jbastiat          #+#    #+#             */
/*   Updated: 2026/12/04 12:16:57 by jbastiat         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "CommandHandler.hpp"
#include "IrcUser.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include <iostream>
#include <cctype>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <vector>
#include <sstream>
#include <string>
#include <algorithm>
#include <limits>


CommandHandler::CommandHandler(): _server(NULL) //je ne peux pas l'utiliser sans le constructeur par default de server il me semble
{
}

CommandHandler::CommandHandler(Server &server): _server(&server)
{
}

CommandHandler::CommandHandler(const CommandHandler& other): _server(other._server), _users(other._users), _quitRequested(other._quitRequested)
{
    try
    {
        for (std::map<std::string, Channel *>::const_iterator it = other._channels.begin(); it != other._channels.end(); ++it)
            _channels[it->first] = new Channel(*it->second);
    }
    catch (...)
    {
        for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
            delete it->second;
        throw;
    }
}

CommandHandler& CommandHandler::operator=(const CommandHandler& other)
{
    if (this != &other)
    {
        std::map<std::string, Channel *> newChannels;
        try
        {
            for (std::map<std::string, Channel *>::const_iterator it = other._channels.begin(); it != other._channels.end(); ++it)
                newChannels[it->first] = new Channel(*it->second);
        }
        catch (...)
        {
            for (std::map<std::string, Channel *>::iterator it = newChannels.begin(); it != newChannels.end(); ++it)
                delete it->second;
            throw;
        }
        for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
            delete it->second;
        _channels.clear();
        _channels.swap(newChannels);
        _server = other._server;
        _users = other._users;
        _quitRequested = other._quitRequested;
    }
    return *this;
}

static std::vector<std::string> split(const std::string &str, char c)
{
	std::vector<std::string> result;
	std::string::size_type start = 0;
	std::string::size_type pos;

	pos = str.find(c, start);
	while (pos != std::string::npos)
	{
		pos = str.find(c, start);
		result.push_back(str.substr(start, pos - start));
		start = pos + 1;
	}
	result.push_back(str.substr(start));
	return result;
}

void CommandHandler::execute(Client &client, const std::string &line)
{
	if (!_server)
		return;
	Message msg = parsing(line);
	if (!msg.valid)
		return ;
	//un toUpper, les commandes sont pas sensible au majs
	std::transform((msg.command).begin(), (msg.command).end(), (msg.command).begin(), ::toupper);
	if (msg.command == "PASS")
		_handlePass(client, msg);
	else if (msg.command == "NICK")
		_handleNick(client, msg);
	else if (msg.command == "USER")
		_handleUser(client, msg);
	else if (msg.command =="JOIN")
		_handleJoin(client, msg);
	else if (msg.command == "PART")
		_handlePart(client, msg);
	else if (msg.command == "PRIVMSG")
		_handlePrivmsg(client, msg);
	else if (msg.command == "QUIT")
		_handleQuit(client, msg);
	else if (msg.command == "PING")
		_handlePing(client, msg);
	else if (msg.command == "PONG")
		_handlePong(client, msg);
	else if (msg.command == "KICK")
		_handleKick(client, msg);
	else if (msg.command == "INVITE")
		_handleInvite(client, msg);
	else if (msg.command == "TOPIC")
		_handleTopic(client, msg);
	else if (msg.command == "MODE")
		_handleMode(client, msg);
	else
	{
		std::map<int, IrcUser>::iterator it = _users.find(client.getFd());
		std::string nick = "*";
		if (it != _users.end() && it->second.hasNickname)
			nick = it->second.nickname;
		_server->sendTo(client, ":localhost 421 " + nick + " " + msg.command + " :Unknown command \r\n");
	}
}

void CommandHandler::_handlePass(Client &client, const Message &msg)
{
	int fd = client.getFd();
	IrcUser &user = _users[fd];
	if (user.registered)
	{
		_server->sendTo(client, ":localhost 462 * :You may not reregister\r\n");
		return;
	}
	if (msg.parameters.size() != 1) //mdp = NULL
	{
		_server->sendTo(client, ":localhost 461 * PASS :Not enough parameters\r\n");
		return;
	}
	if (msg.parameters[0] != _server->getPassword())
	{
		user.passwordAccepted = false;
		_server->sendTo(client, ":localhost 464 * :Password incorrect\r\n");
		return;
	}
	user.passwordAccepted = true;
	_checkRegistration(client);
}

static std::string toLower(const std::string &str)
{
    std::string result = str;

    for (std::string::size_type i = 0; i < result.size(); ++i)
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));
    return result;
}

void CommandHandler::_handleNick(Client &client, const Message &msg)
{
	int fd = client.getFd();
	IrcUser &user = _users[fd];

	if (msg.parameters.size() != 1 || msg.parameters[0].empty())
	{
		_server->sendTo(client, ":localhost 431 * :No nickname given\r\n");
		return;
	}
	const std::string &nickname = msg.parameters[0];
	if (nickname.size() > 9)
	{
		_server->sendTo(client, ":localhost 432 * :Erroneous nickname\r\n");
		return;
	}
	if (nickname[0] == '#' || nickname[0] == '&' || nickname[0] == ':' || nickname[0] == '+' || std::isdigit(static_cast<unsigned char>(nickname[0])) || nickname[0] == '-')
    {
        _server->sendTo(client, ":localhost 432 * " + nickname + " :Erroneous nickname\r\n");
        return;
    }
    for (std::size_t i = 0; i < nickname.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(nickname[i]);
        if (std::isspace(c) || c == ',' || c == '*' || c == '?' || c == '!' || c == '@' || c == ':')
        {
            _server->sendTo(client, ":localhost 432 * " + nickname + " :Erroneous nickname\r\n");
            return;
        }
	}
	for (std::map<int, IrcUser>::const_iterator it = _users.begin(); it != _users.end(); it++)
	{
		if (it->first != fd && it->second.hasNickname && toLower(it->second.nickname) == toLower(nickname))
		{
			_server->sendTo(client, ":localhost 433 * " + nickname + " :Nickname is already in use\r\n");
			return;
		}
	}
	if (user.hasNickname && toLower(user.nickname) == toLower(nickname))
		return;
	std::string prefix = user.nickname + "!" + user.username + "@localhost";
	std::string output = ":" + prefix + " NICK :" + nickname + "\r\n";
	if (user.registered)
	{
		std::set<int> recipients;
		recipients.insert(fd);
		for (std::map<std::string, Channel *>::const_iterator it = _channels.begin(); it != _channels.end(); it++)
		{
			if (it != _channels.end() && it->second->hasMember(fd))
			{
				const std::map<int, bool> &members = it->second->getMembers();
				for (std::map<int, bool>::const_iterator memberIt = members.begin(); memberIt != members.end(); memberIt++)
					recipients.insert(memberIt->first);
			}
		}
		for (std::set<int>::const_iterator it = recipients.begin(); it != recipients.end(); it++)
		{
			std::map<int, Client *>::iterator target = _server->_clients.find(*it);
			if (target != _server->_clients.end())
				_server->sendTo(*target->second, output);
		}
	}
	user.nickname = nickname;
	user.hasNickname = true;
	_checkRegistration(client);
}

void CommandHandler::_handleUser(Client &client, const Message &msg)
{
	int fd = client.getFd();
	IrcUser &user = _users[fd];

	if (user.registered)
	{
		_server->sendTo(client, ":localhost 462 * :You are already logged in\r\n");
		return;
	}
	if (msg.parameters.size() != 3 || !msg.hasTrailing || msg.parameters[0].empty() || msg.trailing.empty())
	{
		_server->sendTo(client, ":localhost 461 * :Not enough parameters\r\n");
		return;
	}
	user.username = msg.parameters[0];
	user.realname = msg.trailing;
	user.hasUsername = true;
	_checkRegistration(client);
}

void CommandHandler::_checkRegistration(Client &client)
{
	int fd = client.getFd();
	IrcUser &user = _users[fd];

	if (user.registered)
		return;
	if (user.passwordAccepted && user.hasNickname && user.hasUsername)
	{
		user.registered = true;
	    _server->sendTo(client, ":localhost 001 " + user.nickname + " :Welcome to the IRC Network " + user.nickname + "!" + user.username + "@localhost\r\n");
		std::cout << "Client registered: " << user.nickname << std::endl;
	}
}

void CommandHandler::_broadcast(
    Channel &channel,
    const std::string &msg)
{
    const std::map<int, bool> &members = channel.getMembers();

    for (std::map<int, bool>::const_iterator it = members.begin();
         it != members.end(); ++it)
    {
        std::map<int, Client *>::iterator clientIt =
            _server->_clients.find(it->first);

        if (clientIt != _server->_clients.end())
            _server->sendTo(*clientIt->second, msg);
    }
}

void CommandHandler::_handleJoin(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);

    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if (msg.parameters.empty())
    {
        _server->sendTo(client,
            ":localhost 461 " + user.nickname
            + " JOIN :Not enough parameters\r\n");
        return;
    }
	std::vector<std::string> channels = split(msg.parameters[0], ',');
	for (std::vector<std::string>::iterator it = channels.begin(); it != channels.end(); ++it)
	{
		if (it->empty())
				continue;
		const std::string &channelName = *it;
		if (channelName.empty() || (channelName[0] != '#' && channelName[0] != '&'))
		{
			_server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + "  : No such channel\r\n");
			continue;
		}
		bool invalid = false;
		for (std::size_t i = 0; i < channelName.size(); i++)
		{
			if (channelName[i] == ' ' || channelName[i] == 7 || channelName[i] == ',')
			{
				invalid = true;
				break;
			}
		}
		if (invalid)
		{
			_server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " :No such channel\r\n");
			continue;
		}
		Channel *channel = NULL;
		std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
		if (channelIt == _channels.end())
		{
			channel = new Channel(channelName);
			_channels[channelName] = channel;
			channel->addMember(fd);
			channel->addOperator(fd);
		}
		else
		{
			channel = channelIt->second;
			if (channel->hasMember(fd))
				continue;
			if (channel->isInviteOnly() && !channel->isInvited(fd))
			{
				_server->sendTo(client, ":localhost 473 " + user.nickname + " " + channelName + " :Cannot join channel (+i)\r\n");
				continue;
			}
			if (channel->hasKey())
			{
				if (msg.parameters.size() < 2 || msg.parameters[1] != channel->getKey())
				{
					_server->sendTo(client, ":localhost 475 " + user.nickname + " " + channelName + " :cannot join the channel (+k)\r\n");
					continue;
				}
			}
			if (channel->hasUserLimit() && channel->getMembers().size() >= channel->getUserLimit())
			{
				_server->sendTo(client, ":localhost 471 " + user.nickname + " " +channelName + " :cannot join, channel full(+l)\r\n");
				continue;
			}
			channel->addMember(fd);
			channel->removeInvitation(fd);
		}
		std::string prefix = user.nickname + "!" + user.username + "@localhost";
		std::string joinMessage = ":" + prefix + " JOIN " + channelName + "\r\n";
		_broadcast(*channel, joinMessage);
		std::string names;
		const std::map<int, bool> &members = channel->getMembers();
		for (std::map<int, bool>::const_iterator it = members.begin(); it != members.end(); it++)
		{
			std::map<int, IrcUser>::const_iterator memberIt = _users.find(it->first);
			if (memberIt == _users.end())
				continue;
			if (!names.empty())
				names += " ";
			if (it->second)
				names += "@";
			names +=memberIt->second.nickname;
		}
		_server->sendTo(client, ":localhost 353 " + user.nickname + " = " + channelName + " :" + names + "\r\n");
		_server->sendTo(client, ":localhost 366 " + user.nickname + " " + channelName + " :End of /NAMES list\r\n");
	}
}

void CommandHandler::removeClient(int fd)
{
    _quitRequested.erase(fd);

    for (std::map<std::string, Channel *>::iterator it =
             _channels.begin(); it != _channels.end(); )
    {
        it->second->removeMember(fd);
        it->second->removeInvitation(fd);

        if (it->second->getMembers().empty())
        {
            delete it->second;
            _channels.erase(it++);
        }
        else
            ++it;
    }
    _users.erase(fd);
}

CommandHandler::~CommandHandler()
{
    for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); it++)
        delete it->second;
    _channels.clear();
}


void CommandHandler::_handlePart(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if(msg.parameters.empty())
    {
        _server->sendTo(client, ":localhost 461 " + user.nickname + " PART : Not enough parameters\r\n");
        return;
    }
    const std::string &channelName = msg.parameters[0];
    std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
    if (channelIt == _channels.end())
    {
        _server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " : No such channel\r\n");
        return;
    }
    Channel *channel = channelIt->second;
    if (!channel->hasMember(fd))
    {
        _server->sendTo(client, ":localhost 442 " + user.nickname + channelName + " : You are not in that channel\r\n");
        return;
    }
    std::string prefix = user.nickname + "!" + user.username + "@localhost";
    std::string partMessage = ":" + prefix + " PART " + channelName;
    if (msg.hasTrailing)
        partMessage += " :" + msg.trailing;
    partMessage += "\r\n";
    _broadcast(*channel, partMessage);
    channel->removeMember(fd);
    if (channel->getMembers().empty())
    {
        delete channel;
        _channels.erase(channelIt);
    }
}

void CommandHandler::_handlePrivmsg(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if(msg.parameters.empty())
    {
        _server->sendTo(client, ":localhost 411 " + user.nickname + " : No recipient given(PRIVMSG)\r\n");
        return;
    }
    if (!msg.hasTrailing || msg.trailing.empty())
    {
         _server->sendTo(client, ":localhost 412 " + user.nickname + " : No text to send\r\n");
        return;
    }
	std::vector<std::string> targets = split(msg.parameters[0], ',');
	if (targets.size() > 4)
	{
		_server->sendTo(client, ":localhost 407 " + user.nickname + " :Too many recipients\r\n");
		return;
	}
	for (std::vector<std::string>::iterator it = targets.begin(); it != targets.end(); it++)
	{
		if (it->size() > 512)
		{
			_server->sendTo(client, ":localhost 417 " + user.nickname + " :Imput line was too long\r\n");
			return;
		}
		if (it->empty())
			continue;
		const std::string &target = *it;
		std::string prefix = user.nickname + "!" + user.username + "@localhost";
		std::string output = ":" + prefix + " PRIVMSG " + target + " :" + msg.trailing + "\r\n";
		if (!target.empty() && (target[0] == '#' || target[0] == '&'))
		{
			std::map<std::string, Channel *>::iterator channelIt = _channels.find(target);
			if (channelIt == _channels.end())
			{
				_server->sendTo(client, ":localhost 403 " + user.nickname + " " + target +" : No such channel\r\n");
				continue;
			}
			Channel *channel = channelIt->second;
			if (!channel->hasMember(fd))
			{
				_server->sendTo(client, ":localhost 404 " + user.nickname + " " + target + " : Cannot send to channel\r\n");
				continue;
			}
			const std::map<int, bool> &members = channel->getMembers();
			for (std::map<int, bool>::const_iterator it = members.begin(); it != members.end(); it++)
			{
				if (it->first == fd)
					continue;
				std::map<int, Client *>::iterator clientIt = _server->_clients.find(it->first);
				if(clientIt != _server->_clients.end())
					_server->sendTo(*clientIt->second, output);
			}
		}
		else
		{
			int targetFd = -1;
			for (std::map<int, IrcUser>::const_iterator it = _users.begin(); it != _users.end(); ++it)
			{
				if (it->second.registered && toLower(it->second.nickname) == toLower(target))
				{
					targetFd = it->first;
					break;
				}
			}
			if (targetFd == -1)
			{
				_server->sendTo(client, ":localhost 401 " + user.nickname + " " + target + " :No such nick\r\n");
				continue;
			}
			std::map<int, Client *>::iterator targetIt = _server->_clients.find(targetFd);
			if (targetIt != _server->_clients.end())
				_server->sendTo(*targetIt->second, output);
		}
		continue;
	}
}

void CommandHandler::_handlePing(Client &client, const Message &msg)
{
    if (msg.parameters.empty() && !msg.hasTrailing)
    {
        _server->sendTo(client, ":localhost 409 : No origin specified\r\n");
        return;
    }
    std::string token;
    if (!msg.parameters.empty())
        token = msg.parameters[0];
    else
        token = msg.trailing;
    _server->sendTo(client, ":localhost PONG localhost :" + token + "\r\n");
}

void CommandHandler::_handlePong(Client &client, const Message &msg)
{
    (void)client;
    (void)msg;
}

void CommandHandler::_handleQuit(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if(userIt == _users.end())
    {
        _quitRequested.insert(fd);
        return;
    }
    IrcUser &user = userIt->second;
    std::string reason = "Client Quit";
    if (msg.hasTrailing && !msg.trailing.empty())
        reason = msg.trailing;
    std::string prefix = user.nickname + "!" + user.username + "@localhost";
    std::string quitMessage = ":" + prefix + " QUIT :" + reason + "\r\n";
    std::set<int> recipients;
    for(std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); it++)
    {
        Channel *channel = it->second;
        if( !channel->hasMember(fd))
            continue;
        const std::map<int, bool> &members = channel->getMembers();
        for(std::map<int, bool>::const_iterator member = members.begin(); member != members.end(); member++)
        {
            if (member->first != fd)
                recipients.insert(member->first);
        }
    }
    for (std::set<int>::const_iterator it = recipients.begin(); it != recipients.end(); it++)
    {
        std::map<int, Client *>::const_iterator clientIt = _server->_clients.find(*it);
        if (clientIt != _server->_clients.end())
            _server->sendTo(*clientIt->second, quitMessage);
    }
    removeClient(fd);
    _quitRequested.insert(fd);
}

bool CommandHandler::shouldDisconnect(int fd) const
{
    return _quitRequested.find(fd) != _quitRequested.end();
}

void CommandHandler::_handleKick(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if (msg.parameters.size() < 2)
    {
        _server->sendTo(client, ":localhost 461 " + user.nickname + " KICK : Not enough parameters\r\n");
        return;
    }
    const std::string &channelName = msg.parameters[0];
    const std::string &targetNick = msg.parameters[1];
    std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
    if (channelIt == _channels.end())
    {
        _server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " : No such channel\r\n");
        return;
    }
    Channel *channel = channelIt->second;
    if (!channel->hasMember(fd))
    {
        _server->sendTo(client, ":localhost 442 " + user.nickname + " " + channelName + " : You are not in that channel\r\n");
        return;
    }
    if (!channel->isOperator(fd))
    {
        _server->sendTo(client, ":localhost 482 " + user.nickname + " " + channelName + " : You are not channel operator\r\n");
        return;
    }
    int targetFd = -1;
    for (std::map<int, IrcUser>::const_iterator it = _users.begin(); it != _users.end(); it++)
    {
        if (it->second.registered && toLower(it->second.nickname) == toLower(targetNick)) 
        {
            targetFd = it->first;
            break;
        }
    }
    if (targetFd == -1)
    {
        _server->sendTo(client, ":localhost 401 " + user.nickname + " " + targetNick + " : No such nickName\r\n");
        return;
    }
    if (!channel->hasMember(targetFd))
    {
        _server->sendTo(client, ":localhost 441 " + user.nickname + " " + targetNick + " " + channelName + " :They are not on that channel\r\n");
        return;
    }
    std::string reason = msg.hasTrailing ? msg.trailing : user.nickname;
    std::string output = ":" + user.nickname + "!" + user.username + "@localhost KICK " + channelName + " " + targetNick + " :" + reason + "\r\n";
    _broadcast(*channel, output);
    channel->removeMember(targetFd);
    if (channel->getMembers().empty())
    {
        delete channel;
        _channels.erase(channelIt);
    }
}

void CommandHandler::_handleInvite(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if (msg.parameters.size() < 2)
    {
        _server->sendTo(client, ":localhost 461 " + user.nickname + " INVITE : Not enough parameters\r\n");
        return;
    }
	const std::string &targetNick = msg.parameters[0];
	const std::string &channelName = msg.parameters[1];
	int targetFd = -1;
    for (std::map<int, IrcUser>::const_iterator it = _users.begin(); it != _users.end(); it++)
    {
        if (it->second.registered && toLower(it->second.nickname) == toLower(targetNick))
        {
            targetFd = it->first;
            break;
        }
    }
    if (targetFd == -1)
    {
        _server->sendTo(client, ":localhost 401 " + user.nickname + " " + targetNick + " : No such nickName\r\n");
        return;
    }
	std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
	if (channelIt == _channels.end())
    {
        _server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " : No such channel\r\n");
        return;
    }
	Channel *channel = channelIt->second;
	if (channel->hasMember(targetFd))
	{
		_server->sendTo(client, ":localhost 443 " + user.nickname + " " + targetNick + " " + channelName + " : Is already on the channel\r\n");
		return ;
	}
	if (!channel->hasMember(fd))
	{
		_server->sendTo(client, ":localhost 442 " + user.nickname + " " + channelName + ": You are not on that channel\r\n");
		return;
	}
	if (channel->isInviteOnly() && !channel->isOperator(fd))
	{
		_server->sendTo(client, ":localhost 482 " + user.nickname + " " + channelName + " : You are not operator\r\n");
		return ;
	}
	channel->addInvitation(targetFd);
	_server->sendTo(client, ":localhost 341 " + user.nickname + " " + targetNick + " " + channelName + "\r\n");
	std::map<int, Client *>::iterator targetIt = _server->_clients.find(targetFd);
	if (targetIt != _server->_clients.end())
	{
		std::string prefix = user.nickname + "!" + user.username + "@localhost";
		_server->sendTo(*targetIt->second,  ":" + prefix + " INVITE " + targetNick + channelName + "\r\n");
	}
}

void CommandHandler::_handleTopic(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
    IrcUser &user = userIt->second;
    if (msg.parameters.empty())
    {
		_server->sendTo(client, ":localhost 461 * :Not enough parameters\r\n");
		return;
    }
	const std::string &channelName = msg.parameters[0];
	std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
	if(channelIt == _channels.end())
    {
        _server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " : No such channel\r\n");
        return;
    }
	Channel *channel = channelIt->second;
	if (!msg.hasTrailing)
	{
		if (!channel->hasTopic())
		{
			_server->sendTo(client, ":localhost 331 " + user.nickname +  " " + channelName + " : No topic set\r\n");
		}
		else
		{
			_server->sendTo(client, ":localhost 332 " + user.nickname +  " " + channelName + " :" + channel->getTopic() + "\r\n");
		}
		return;
	}
	if (!channel->hasMember(fd))
	{
		_server->sendTo(client, ":localhost 442 " + user.nickname + " "
            + channelName + " :You're not on that channel\r\n");
        return;
	}
    if (channel->isTopicRestricted() && !channel->isOperator(fd))
    {
        _server->sendTo(client, ":localhost 482 " + user.nickname + " " + channelName + " :You're not channel operator\r\n");
        return;
    }
	if (msg.trailing.empty())
		channel->clearTopic();
	else
		channel->setTopic(msg.trailing);
	std::string prefix = user.nickname + "!" + user.username + "@localhost";
    std::string output = ":" + prefix + " TOPIC " + channelName + " :" + msg.trailing + "\r\n";
    _broadcast(*channel, output);
}

void CommandHandler::_handleMode(Client &client, const Message &msg)
{
    int fd = client.getFd();
    std::map<int, IrcUser>::iterator userIt = _users.find(fd);
    if (userIt == _users.end() || !userIt->second.registered)
    {
        _server->sendTo(client, ":localhost 451 * : You have not registered\r\n");
        return;
    }
	IrcUser &user = userIt->second;
    if (msg.parameters.empty())
    {
        _server->sendTo(client, ":localhost 461 " + user.nickname + " MODE : Not enough parameters\r\n");
        return;
    }
	const std::string &channelName = msg.parameters[0];
	std::map<std::string, Channel *>::iterator channelIt = _channels.find(channelName);
	if(channelIt == _channels.end())
    {
        _server->sendTo(client, ":localhost 403 " + user.nickname + " " + channelName + " : No such channel\r\n");
        return;
    }
	Channel *channel = channelIt->second;
	if (msg.parameters.size() == 1 && !msg.hasTrailing)
	{
		std::string modes = "+";
		if (channel->isInviteOnly())
			modes += "i";
		if (channel->isTopicRestricted())
			modes += "t";
		if (channel->hasKey())
			modes += "k";
		if (channel->hasUserLimit())
			modes += "l";
		std::string response = ":localhost 324 " + user.nickname + " " + channelName + " " + modes;
		if (channel->hasKey())
		{
			response += " " + channel->getKey();
		}
		if (channel->hasUserLimit())
		{
			std::ostringstream limit;
            limit << channel->getUserLimit();
            response += " " + limit.str(); //itostring
			
		}
		response += "\r\n";
		_server->sendTo(client, response);
		return;
	}
	if (msg.parameters.size() < 2)
	{
        _server->sendTo(client, ":localhost 461 " + user.nickname + " MODE : Not enough parameters\r\n");
        return;
	}
	if (!channel->hasMember(fd) || !channel->isOperator(fd))
	{
        _server->sendTo(client, ":localhost 482 " + user.nickname + " " + channelName + " :You're not channel operator\r\n");
        return;
	}
	const std::string &modeString = msg.parameters[1];
	std::vector<std::string> args;
	for (std::size_t i = 2; i < msg.parameters.size(); i++)
		args.push_back(msg.parameters[i]);
	if (msg.hasTrailing)
		args.push_back(msg.trailing);
	std::size_t argIndex = 0;
	bool adding = true;
	for(std::size_t i = 0; i < modeString.size(); i++)
	{
		char mode = modeString[i];
		if (mode == '+')
		{
			adding = true;
			continue;
		}
		if (mode == '-')
		{
			adding = false;
			continue;
		}
		std::string sign = adding ? "+" : "-";
		std::string prefix = user.nickname + "!" + user.username + "@localhost";
		std::string output;
		std::string argument;
		if (mode == 'i')
		{
			channel->setInviteOnly(adding);
			output = ":" + prefix + " MODE " + channelName + " " + sign + "i\r\n";
		}
		else if (mode == 't')
		{
            channel->setTopicRestricted(adding);
            output = ":" + prefix + " MODE " + channelName + " " + sign + "t\r\n";
        }
		else if (mode == 'k')
		{
			if (adding)
			{
				if (argIndex >= args.size())
				{
					_server->sendTo(client, ":localhost 461 " + user.nickname + " MODE : Not enough parameters\r\n");
					continue;
				}
				argument = args[argIndex++];
				if (argument.empty())
			    {
			        _server->sendTo(client, ":localhost 525 " + user.nickname + " " + channelName + " :Key is empty\r\n");
        			continue;
    			}
				channel->setKey(argument);
				output = ":" + prefix + " MODE " + channelName + " +k " + argument + "\r\n";
			}
			else
			{
				if (argIndex >= args.size())
				{
					_server->sendTo(client, ":localhost 461 " + user.nickname + " MODE : Not enough parameters\r\n");
					continue;
				}
				argIndex++;
				channel->removeKey();
				output = ":" + prefix + " MODE " + channelName + " -k\r\n";
			}
		}
		else if (mode == 'l')
		{
			if (adding)
			{
				if (argIndex >= args.size())
                {
                    _server->sendTo(client, ":localhost 461 " + user.nickname + " MODE :Not enough parameters\r\n");
					continue;
                }
				argument = args[argIndex++];
				bool validNumber = !argument.empty();
				for(std::size_t j = 0; j < argument.size(); j++)
				{
					if (!std::isdigit(static_cast<unsigned char>(argument[j])))
					{
						validNumber = false;
						break;
					}
				}
				if (!validNumber)
				{
    				_server->sendTo(client, ":localhost 696 " + user.nickname + " " + channelName + " l :Invalid limit\r\n");
					continue;
				}
				errno = 0;
				char *end = NULL;
				unsigned long value = std::strtoul(argument.c_str(), &end, 10);
				if (errno == ERANGE || end == argument.c_str() || *end != '\0' || value == 0)
				{
    				_server->sendTo(client, ":localhost 696 " + user.nickname + " " + channelName + " l :Invalid limit\r\n");
					continue;
				}
				channel->setUserLimit(static_cast<std::size_t>(value));
				output = ":" + prefix + " MODE " + channelName + " +l " + argument + "\r\n";
			}
			else
			{
				channel->removeUserLimit();
				output = ":" + prefix + " MODE " + channelName + " -l\r\n";
			}
		}
		else if (mode == 'o')
		{
			if (argIndex >= args.size())
			{
				_server->sendTo(client, ":localhost 461 " + user.nickname + " MODE :Not enough parameters\r\n");
				continue;
			}
			argument = args[argIndex++];
			int targetFd =-1;
			for (std::map<int, IrcUser>::const_iterator it = _users.begin(); it != _users.end(); it++)
			{
				if (it->second.registered && toLower(it->second.nickname) == toLower(argument))
				{
					targetFd = it->first;//peut etre case sensitive
					break;
				}
			}
			if (targetFd == -1)
			{
				_server->sendTo(client, ":localhost 401 " + user.nickname + " " + argument + " :No such nick\r\n");
				continue;
			}
			if (!channel->hasMember(targetFd))
			{
				_server->sendTo(client, ":localhost 441 " + user.nickname + " " + argument + " " + channelName + " :They are not on that channel\r\n");
				continue;
			}
			if (adding)
				channel->addOperator(targetFd);
			else
				channel->removeOperator(targetFd);
			output = ":" + prefix + " MODE " + channelName + " " + sign + "o " + argument + "\r\n";
		}
		else
		{
			std::string unknown(1, mode);
			_server->sendTo(client, ":localhost 472 " + user.nickname + " " + unknown + " : is unknown mode char\r\n");
			continue;
		}
		if (!output.empty())
			_broadcast(*channel, output);
	}
}
