#ifndef SERVER_HPP
#define SERVER_HPP

#include <string>
#include <vector>
#include <poll.h>
#include <map>
#include "Client.hpp"
#include "CommandHandler.hpp"

class Server
{
public:
	Server(int port, const std::string &password);
	~Server();

	void				run();

	// buffer + POLLOUT, send() dans poll()
	void				sendTo(Client &client, const std::string &message);

	const std::string&	getPassword() const;

	// public pour les broadcast de B
	std::map<int, Client*>	_clients;

private:
	Server();
	Server(const Server &other);
	Server&				operator=(const Server &other);

	CommandHandler				_handler;
	int							_port;
	std::string					_password;
	int							_listenFd;
	std::vector<struct pollfd>	_pollFds;

	void				_setupListenSocket();
	void				_closeListenSocket();
	void				_acceptNewClient();
	void				_readFromClient(size_t index);
	void				_writeToClient(size_t index);
	void				_processLine(Client &client, const std::string &line);
	void				_updateEvents(size_t index);
	void				_removeMarkedClients();
	void				_removeClient(size_t index);
	size_t				_findPollIndex(int fd) const;
};

#endif
