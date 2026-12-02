#include "Server.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>
#include <csignal>
#include <iostream>

static const size_t	MAX_RECV_BUFFER = 4096;			// ligne sans \n
static const size_t	MAX_SEND_BUFFER = 8 * 1024 * 1024;	// client qui ne lit jamais

static volatile sig_atomic_t g_stop = 0;

static void handleSignal(int)
{
	g_stop = 1;
}

Server::Server(int port, const std::string &password)
	: _handler(*this), _port(port), _password(password), _listenFd(-1)
{
	try
	{
		_setupListenSocket();
	}
	catch (...)
	{
		// pas de destructeur si throw
		_closeListenSocket();
		throw;
	}
}

Server::~Server()
{
	for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		close(it->first);
		delete it->second;
	}
	_clients.clear();
	_pollFds.clear();
	_closeListenSocket();
}

const std::string& Server::getPassword() const
{
	return _password;
}

void Server::_closeListenSocket()
{
	if (_listenFd >= 0)
	{
		close(_listenFd);
		_listenFd = -1;
	}
}

void Server::_setupListenSocket()
{
	_listenFd = socket(AF_INET, SOCK_STREAM, 0);
	if (_listenFd < 0)
		throw std::runtime_error("socket() failed");

	int opt = 1;
	if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
		throw std::runtime_error("setsockopt() failed");

	if (fcntl(_listenFd, F_SETFL, O_NONBLOCK) < 0)
		throw std::runtime_error("fcntl() failed");

	struct sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(_port);

	if (bind(_listenFd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
		throw std::runtime_error("bind() failed (port already in use?)");

	if (listen(_listenFd, SOMAXCONN) < 0)
		throw std::runtime_error("listen() failed");
}

void Server::run()
{
	signal(SIGINT, handleSignal);
	signal(SIGTERM, handleSignal);
	signal(SIGPIPE, SIG_IGN);

	struct pollfd listenPfd;
	listenPfd.fd = _listenFd;
	listenPfd.events = POLLIN;
	listenPfd.revents = 0;
	_pollFds.push_back(listenPfd);

	std::cout << "Server listening on port " << _port << std::endl;

	while (!g_stop)
	{
		// un seul poll pour accept recv send
		int ret = poll(&_pollFds[0], _pollFds.size(), -1);
		if (ret < 0)
		{
			if (g_stop)
				break;
			throw std::runtime_error("poll() failed");
		}

		// on marque, suppression apres la boucle
		for (size_t i = 0; i < _pollFds.size(); ++i)
		{
			short re = _pollFds[i].revents;
			if (re == 0)
				continue;
			if (_pollFds[i].fd == _listenFd)
			{
				if (re & POLLIN)
					_acceptNewClient();
				continue;
			}
			Client *client = _clients[_pollFds[i].fd];
			if (client->toRemove)
				continue;
			if (re & (POLLERR | POLLNVAL))
			{
				client->toRemove = true;
				continue;
			}
			if (re & POLLOUT)
				_writeToClient(i);
			if (client->toRemove)
				continue;
			if ((re & POLLIN) && !client->closing)
				_readFromClient(i);		// recv() == 0 -> POLLHUP
			else if (re & POLLHUP)
				client->toRemove = true;
		}
		_removeMarkedClients();
	}
	std::cout << "\nServer shutting down" << std::endl;
}

void Server::_acceptNewClient()
{
	struct sockaddr_in clientAddr;
	socklen_t len = sizeof(clientAddr);

	int clientFd = accept(_listenFd, (struct sockaddr *)&clientAddr, &len);
	if (clientFd < 0)
		return;
	if (fcntl(clientFd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(clientFd);
		return;
	}
	struct pollfd pfd;
	pfd.fd = clientFd;
	pfd.events = POLLIN;
	pfd.revents = 0;
	_pollFds.push_back(pfd);
	_clients[clientFd] = new Client(clientFd);
	std::cout << "New client connected, fd " << clientFd << std::endl;
}

void Server::_readFromClient(size_t index)
{
	int		fd = _pollFds[index].fd;
	Client	*client = _clients[fd];
	char	buf[512];

	ssize_t n = recv(fd, buf, sizeof(buf), 0);
	if (n <= 0)		// pas d'errno
	{
		client->toRemove = true;
		return;
	}
	client->recvBuffer.append(buf, n);

	// lignes complètes uniquement (nc + Ctrl+D)
	size_t pos;
	while (!client->toRemove && !client->closing
		&& (pos = client->recvBuffer.find('\n')) != std::string::npos)
	{
		std::string line = client->recvBuffer.substr(0, pos);
		client->recvBuffer.erase(0, pos + 1);
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (!line.empty())
			_processLine(*client, line);
	}
	if (client->recvBuffer.size() > MAX_RECV_BUFFER)
		client->toRemove = true;
}

void Server::_processLine(Client &client, const std::string &line)
{
	std::cout << "[fd " << client.getFd() << "] << " << line << std::endl;
	_handler.execute(client, line);
	if (_handler.shouldDisconnect(client.getFd()))
	{
		// QUIT flush puis suppression
		client.closing = true;
		size_t idx = _findPollIndex(client.getFd());
		if (idx < _pollFds.size())
			_updateEvents(idx);
	}
}

void Server::sendTo(Client &client, const std::string &message)
{
	if (client.toRemove || message.empty())
		return;
	client.sendBuffer += message;
	if (client.sendBuffer.size() > MAX_SEND_BUFFER)
	{
		client.toRemove = true;		// client qui ne lit pas
		return;
	}
	size_t idx = _findPollIndex(client.getFd());
	if (idx < _pollFds.size())
		_updateEvents(idx);		// POLLOUT
}

void Server::_writeToClient(size_t index)
{
	int		fd = _pollFds[index].fd;
	Client	*client = _clients[fd];

	if (client->sendBuffer.empty())
	{
		_updateEvents(index);
		return;
	}
	ssize_t n = send(fd, client->sendBuffer.data(), client->sendBuffer.size(), MSG_NOSIGNAL);
	if (n < 0)
	{
		client->toRemove = true;
		return;
	}
	// envoi partiel on garde le reste
	client->sendBuffer.erase(0, n);
	_updateEvents(index);
}

// POLLIN si pas closing, POLLOUT si buffer non vide
void Server::_updateEvents(size_t index)
{
	Client *client = _clients[_pollFds[index].fd];
	short events = 0;

	if (!client->closing)
		events |= POLLIN;
	if (!client->sendBuffer.empty())
		events |= POLLOUT;
	_pollFds[index].events = events;
}

void Server::_removeMarkedClients()
{
	// un QUIT peut marquer d'autres clients
	bool removed = true;
	while (removed)
	{
		removed = false;
		for (size_t i = _pollFds.size(); i-- > 0; )
		{
			if (i >= _pollFds.size() || _pollFds[i].fd == _listenFd)
				continue;
			Client *client = _clients[_pollFds[i].fd];
			if (client->toRemove || (client->closing && client->sendBuffer.empty()))
			{
				_removeClient(i);
				removed = true;
			}
		}
	}
}

void Server::_removeClient(size_t index)
{
	int fd = _pollFds[index].fd;

	std::cout << "Client disconnected, fd " << fd << std::endl;
	// nettoyage côté B avant delete
	_handler.removeClient(fd);
	close(fd);
	delete _clients[fd];
	_clients.erase(fd);
	_pollFds.erase(_pollFds.begin() + index);
}

size_t Server::_findPollIndex(int fd) const
{
	for (size_t i = 0; i < _pollFds.size(); ++i)
		if (_pollFds[i].fd == fd)
			return i;
	return _pollFds.size();
}
