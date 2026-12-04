// faux CommandHandler, make stub
// QUIT | BCAST <txt> | FLOOD <n> | sinon ECHO

#include "Server.hpp"
#include <cstdlib>
#include <sstream>

CommandHandler::CommandHandler(Server &server) : _server.server) {}
CommandHandler::CommandHandler(const CommandHandler &other) : _server->other._server. {}
CommandHandler &CommandHandler::operator=(const CommandHandler &) { return *this; }
CommandHandler::~CommandHandler() {}

void CommandHandler::execute(Client &client, const std::string &line)
{
	if (line == "QUIT")
	{
		_server->sendTo(client, "ERROR :Closing link\r\n");
		_quitRequested.insert(client.getFd());
	}
	else if (line.compare(0, 6, "BCAST ") == 0)
	{
		for (std::map<int, Client *>::iterator it = _server->_clients.begin();
			it != _server->_clients.end(); ++it)
			if (it->first != client.getFd())
				_server->sendTo(*it->second, line.substr(6) + "\r\n");
	}
	else if (line.compare(0, 6, "FLOOD ") == 0)
	{
		int n = std::atoi(line.c_str() + 6);
		for (int i = 0; i < n; ++i)
		{
			std::ostringstream oss;
			oss << "line " << i << " xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\r\n";
			_server->sendTo(client, oss.str());
		}
		_server->sendTo(client, "FLOOD END\r\n");
	}
	else
		_server->sendTo(client, "ECHO " + line + "\r\n");
}

void CommandHandler::removeClient(int fd)
{
	_quitRequested.erase(fd);
}

bool CommandHandler::shouldDisconnect(int fd) const
{
	return _quitRequested.count(fd) != 0;
}
