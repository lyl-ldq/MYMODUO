#include "Acceptor.h"
#include "Inetaddress.h"
#include "Logger.h"
#include "SoketsOps.h"
#include <cerrno>
#include <errno.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <sys/socket.h>

Acceptor::Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport)
    : loop_((loop)),
      acceptSocket_(sockets::createNoblocking()),
      acceptchannel_(loop, acceptSocket_.fd()),
      listenning_(false) {
    acceptSocket_.setReuseAddr(true);
    if (reuseport)
    {
        acceptSocket_.setReusePort(true);
    }
    acceptSocket_.bindAddress(listenAddr);
    acceptchannel_.setReadCallback(std::bind(&Acceptor::handleRead, this));
}
Acceptor::~Acceptor() {
    acceptchannel_.disableAll();
    acceptchannel_.remove();
}

void Acceptor::listen() {
    listenning_ = true;
    acceptSocket_.listen();
    acceptchannel_.enableReading();
}

void Acceptor::handleRead() {
    InetAddress peerAddr;
    int connfd = acceptSocket_.accept(&peerAddr);
    if (connfd > 0)
    {
        if (newConnectionCallback_)
        {
            newConnectionCallback_(connfd, peerAddr);
        } else
        {
            ::close(connfd);
        }
    } else
    {
        LOG_ERROR("%s:%s:%d accept err:%d\n", __FILE__, __FUNCTION__, __LINE__, errno);
        if (errno == EMFILE)
        {
            LOG_ERROR("%s:%s:%d socket reached limit!  \n", __FILE__, __FUNCTION__, __LINE__);
        }
    }
}
