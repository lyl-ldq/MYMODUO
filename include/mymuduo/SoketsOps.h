#pragma once
#include <arpa/inet.h>

namespace sockets {
int createNoblocking();
bool isSelfConnect(int sockfd);
int getSocketError(int sockfd);
struct sockaddr_in getLocalAddr(int sockfd);
struct sockaddr_in getPeerAddr(int sockfd);
} // namespace sockets