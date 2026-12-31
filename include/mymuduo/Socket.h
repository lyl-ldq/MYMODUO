#pragma once
#include "noncopyable.h"
class InetAddress;

class Socket : public noncopyable {
public:
    explicit Socket(int sockdf) : sockfd_(sockdf) {}
    ~Socket();

    int fd() const { return sockfd_; }
    void bindAddress(const InetAddress &localaddr);
    void listen();
    int accept(InetAddress *peeraddr);
    int connect(int Socket, const InetAddress &serveraddr);

    void shutdownWrite();

    void setTcpNoDelay(bool on);
    void setReuseAddr(bool on);
    void setReusePort(bool on);
    void setKeepAlive(bool on);

private:
    const int sockfd_;
};