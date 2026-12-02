#include "Server.hpp"
#include <iostream>
#include <cstdlib>

// 1-65535, chiffres uniquement
static bool parsePort(const char *str, int &port)
{
	if (!str || !*str)
		return false;
	for (const char *p = str; *p; ++p)
		if (*p < '0' || *p > '9')
			return false;
	char *end;
	long val = std::strtol(str, &end, 10);
	if (*end != '\0' || val < 1 || val > 65535)
		return false;
	port = static_cast<int>(val);
	return true;
}

int main(int ac, char **av)
{
	int port;

	if (ac != 3)
	{
		std::cerr << "Usage: " << av[0] << " <port> <password>" << std::endl;
		return 1;
	}
	if (!parsePort(av[1], port))
	{
		std::cerr << "Error: invalid port (1-65535)" << std::endl;
		return 1;
	}
	if (av[2][0] == '\0')
	{
		std::cerr << "Error: password cannot be empty" << std::endl;
		return 1;
	}
	try
	{
		Server server(port, av[2]);
		server.run();
	}
	catch (const std::exception &e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return 1;
	}
	return 0;
}
