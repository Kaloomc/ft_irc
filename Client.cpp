#include "Client.hpp"

Client::Client(int fd) : toRemove(false), closing(false), _fd(fd)
{
}

Client::~Client()
{
	// close() fait par Server
}

int Client::getFd() const
{
	return _fd;
}
