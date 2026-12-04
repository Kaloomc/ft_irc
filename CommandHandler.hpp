/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CommandHandler.hpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jbastiat <marvin@d42.fr>                   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/12 15:36:08 by jbastiat          #+#    #+#             */
/*   Updated: 2026/12/04 10:59:03 by jbastiat         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef COMMANDHANDLER_HPP
#define COMMANDHANDLER_HPP
# include <map>
# include <set>
# include "parsing.hpp"
# include "IrcUser.hpp"
# include "Channel.hpp"
class Client;
class Server;
class Channel;

class CommandHandler
{
    private:
		Server *_server;
		std::map<int, IrcUser> _users;
		std::map<std::string, Channel *> _channels;

		void _handleJoin(Client &client, const Message &msg);
		void _broadcast(Channel &channel, const std::string &msg);
		void _handlePass(Client &client, const struct Message &msg);
		void _handleNick(Client &client, const struct Message &msg);
		void _handleUser(Client &client, const struct Message &msg);
		void _checkRegistration(Client &client);
		void _handlePart(Client &client, const Message &msg);
		void _handlePrivmsg(Client &client, const Message &msg);
		std::set<int> _quitRequested;
		void _handleQuit(Client &client, const Message &message);
		void _handlePing(Client &client, const Message &message);
		void _handlePong(Client &client, const Message &message);
		void _handleKick(Client &client, const Message &message);
		void _handleInvite(Client &client, const Message &message);
		void _handleTopic(Client &client, const Message &message);
		void _handleMode(Client &client, const Message &message);

    public:
        CommandHandler();
        CommandHandler(const CommandHandler& other);
        CommandHandler& operator=(const CommandHandler& other);
        ~CommandHandler();

		CommandHandler(Server &server);
		void execute(Client &client, const std::string &line);
		void removeClient(int fd);
		bool shouldDisconnect(int fd) const;

};

#endif
