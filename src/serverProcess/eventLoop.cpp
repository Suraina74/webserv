#include "../../inc/main.hpp"
#include "../../inc/ServerInfo.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include "../../inc/main.hpp"
#include "../../inc/ServerInfo.hpp"

void acceptClient(ServerInfo &eloop)
{
	struct sockaddr_in clientAddr;
	socklen_t addrLen = sizeof(clientAddr);
	//accept() creates/returns a new file descriptor for the newly connected client,
	//and that descriptor is separate from the listening socket.
	//listen fds are the first getListenCount() entries of _pfds
	for (size_t i = 0; i < eloop.getListenCount(); i++)
	{
		if (eloop.getPfds()[i].revents & POLLIN)
		{
			int listenFd = eloop.getPfds()[i].fd;
			int clientFd = accept(listenFd, reinterpret_cast<struct sockaddr*>(&clientAddr), &addrLen);
			if (clientFd == -1)
			{
				//one failed accept should not take the whole server down
				::perror("accept");
				continue;
			}
			int fdFlag = fcntl(clientFd, F_GETFL);
			if (fdFlag == -1 || fcntl(clientFd, F_SETFL,fdFlag | O_NONBLOCK) == -1)
			{
				close(clientFd);
				continue;
			}
			char ip[INET_ADDRSTRLEN];
			if (inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip)) != NULL)
			{
			    string remoteAddr = ip; // e.g. "127.0.0.1"
				eloop.addClient(clientFd, eloop.getListenServer(listenFd), remoteAddr);
			}
			//the client is served by the server block of the listen fd it connected to
		}
	}
}

int eventLoop(ServerInfo &eloop)
{
	while (1)
	{
		//getPfds().data() returns &pfds[0], one array with listen and client fds
		int ready = poll(eloop.getPfds().data(), eloop.getPfds().size(), POLL_TIMEOUT);

		if (ready == -1)
		{
			::perror("poll");
			eloop.closeAllFds();
			return (1);
		}
		acceptClient(eloop);//add client fds
		for (size_t i = eloop.getListenCount(); i < eloop.getPfds().size(); i++)
		{
			//re-read getPfds()[i] after every push_back/erase, never keep a reference
			int fd = eloop.getPfds()[i].fd;
			int revents = eloop.getPfds()[i].revents;
			int clientFd = eloop.findCgiOwner(fd);
			
			if (clientFd != -1)
			{
			    CGI& curCgi = eloop.getClientCgi(clientFd);
			
			    if (fd == curCgi.getInFd())
			    {
			        Client &client = eloop.getClient(clientFd);
			        client.setTimeout();
			        int result = 1;
			        if (revents & (POLLERR | POLLHUP | POLLNVAL))
			            result = -1;
			        else if (revents & POLLOUT)
			            result = curCgi.writeInput();
				
			        if (result != 1)
			        {
			            eloop.unregisterCgiPipe(i);
			            curCgi.closeIn();
			            --i;
			        }
			    }
			    else if (fd == curCgi.getOutFd())
			    {
					Client &client = eloop.getClient(clientFd);	
			        client.setTimeout();
			        int result = 1;
			        if (revents & (POLLERR | POLLNVAL))
			            result = -1;
			        else if (revents & (POLLIN | POLLHUP))
			            result = curCgi.readOutput();
				
			        if (result == 1)
			            continue;
				
			        eloop.unregisterCgiPipe(i);
			        curCgi.closeOut();
			        --i;

					if (result == -1)
					{
						client.setCgiResponse(
					    "HTTP/1.1 502 Bad Gateway\r\n"
					    "Content-Length: 0\r\n"
					    "Connection: close\r\n"
					    "\r\n"
						);
					}

					if (result == 0)
					{
						client.setCgiResponse(curCgi.buildHttpResponse());
						client.getRequest().setParserState(COMPLETE);
					}
						
					for (pollfd& pfd: eloop.getPfds())
					{
						if (pfd.fd == clientFd)
						{
							pfd.events = POLLOUT;
							break;
						}
					}
			    }
			    continue;
			}

			Client &client = eloop.getClient(fd);

			if ((revents == 0) &&
			    client.getRequest().getParserState() != WAITING_CGI &&
			    client.timer(chrono::steady_clock::now(), client.getTimeout()))
			{
				eloop.removeClient(i);
				i--;
				continue;
			}
			if (revents & POLLIN)//A client has connected
			{
				//receiveRequest() parses the body, routes and composes the response itself
				client.receiveRequest(eloop);
				int receivStatus = client.getRequest().getParserState();
				if (receivStatus == ERROR)
				{
					eloop.removeClient(i);
					i--;
					continue;
				}
				else if (receivStatus == REQUESTLINE || receivStatus == HEADERS || receivStatus == BODY)
				{
					eloop.getPfds()[i].events = POLLIN;
					continue;
				}
				else if (receivStatus == WAITING_CGI)
    				eloop.getPfds()[i].events = 0;
				else if (receivStatus == COMPLETE)
					eloop.getPfds()[i].events = POLLOUT;
			}
			else if (revents & POLLOUT)
			{
				int sendStatus = client.sendResponse();
				if (sendStatus == 0 || sendStatus == -1  || sendStatus == 2)
				{
					eloop.removeClient(i);
					i--;
					continue;
				}
				else if (sendStatus == 2)
					eloop.getPfds()[i].events = POLLIN;
			}
			else if (revents & (POLLERR | POLLNVAL))
			{
				eloop.removeClient(i);
				i--;
				continue;
			}
			else if (revents & POLLHUP)
			{
				eloop.removeClient(i);
				i--;
				continue;
			}
		}
	}
	return (0);
}

//FIX: moved struct addrinfo *result; from ServerInfo class to local variable inside createSockAddr()
//because it is just a assisting variable not needed elsewhere.
void createSockAddr(const vector<ServerConfig> &server, ServerInfo &eloop)
{
	//suggestion:change para name server to serverList for clarity
	struct addrinfo *result;
	//Outter for loop scans through serverList
	for (size_t i = 0; i < server.size(); ++i)
	{
		struct addrinfo info;
		struct addrinfo *ptr;

		result = nullptr;
		memset(&info, 0, sizeof(info));
		info.ai_family = AF_INET;
		info.ai_socktype = SOCK_STREAM;
		string port = to_string(server[i].getPort());
		if (getaddrinfo(server[i].getHost().c_str(), port.c_str(), &info, &result) != 0)
		{
			::perror("getaddrinfo");
			break;
		}
		//getaddrinfo fills result with a list of potential fitting addr
		//Inner for loop scans the result of addr list until it finds
		//a fitting fd for the current server
		for (ptr = result; ptr != NULL; ptr = ptr->ai_next)
		{
			pollfd listenFd;
			//FIX:use ptr instead of result to update scanning
			listenFd.fd = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
			if (listenFd.fd == -1)
			{
				::perror("socket");
				continue;
			}
			if (fcntl(listenFd.fd, F_SETFL, O_NONBLOCK) == -1)
			{
				::perror("fcntl");
				close(listenFd.fd);//FIX: added close() to prevent fd leak
				continue;
			}
			int on = true;
			if ((setsockopt(listenFd.fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on))) == -1)
			{
				::perror("setsockopt");
				close(listenFd.fd);
				continue;
			}
			if (::bind(listenFd.fd, ptr->ai_addr, ptr->ai_addrlen) == -1)
			{
				::perror("bind");
				close(listenFd.fd);
				continue;
			}
			//remember which server block this listen fd belongs to
			eloop.addListenFd(listenFd.fd, &server[i]);
			break;
		}
		//FIX:free occupying space from result as it is no longer needed
		freeaddrinfo(result);
	}
}

int server(const vector<ServerConfig> &servers)
{
	ServerInfo eloop;

	//the listen fds go first in eloop's pfds, one per server block in the config.
	//They never receive request data and never send responses.
	//Their only job is to tell you that a new client is trying to connect.
	createSockAddr(servers, eloop);
	if (eloop.getListenCount() == 0)
	{
		cerr << "Error: no listening sockets could be created" << endl;
		return (1);
	}
	for (size_t i = 0; i < eloop.getListenCount(); i++)
	{
		if (listen(eloop.getPfds()[i].fd, 10) != 0)
		{
			::perror("listen");
			//FIX: closes all listen fds when listen() fails
			eloop.closeAllFds();
			return (1);
		}
	}
	return (eventLoop(eloop));
}
