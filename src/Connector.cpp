#include "Connector.h"
#include "Logger.h"
#include "EventLoop.h"
#include "Socket.h"
#include "Channel.h"
#include "sys/socket.h"
#include "SoketsOps.h"
#include <unistd.h>

const int Connector::KMAXRetryDelayMs = 30 * 1000;
const int Connector::KInitRetryDelayMs = 500;

Connector::Connector(EventLoop *loop, const InetAddress &serverAddr)
    : loop_(loop),
      serverAddr_(serverAddr),
      connect_(false),
      state_(States::Kdisconnected),
      retryDelayMs_(KInitRetryDelayMs) {
    LOG_INFO("ctor[%p]", this);
}

Connector::~Connector() {
    LOG_INFO("dtor[%p]", this);
}

void Connector::start() {
    connect_ = true;
    loop_->runInLoop(std::bind(&Connector::startInLoop, shared_from_this()));
}

void Connector::startInLoop() {
    if (connect_)
    {
        connect();
    } else
    {
        LOG_INFO("do not connect");
    }
}

void Connector::stop() {
    connect_ = false;
    loop_->queueInLoop(std::bind(&Connector::stopInLoop, shared_from_this()));
}

void Connector::stopInLoop() {
    if (state_ == States::Kconnecting)
    {
        setState(States::Kdisconnected);
        int socket = removeAndResetChannel();
        retry(socket);
    }
}

void Connector::connect() {
    int sockfd = sockets::createNoblocking();
    int ret = ::connect(sockfd, reinterpret_cast<const sockaddr *>(serverAddr_.getsockaddr()), sizeof(sockaddr_in));
    int savedErrno = (ret == 0) ? 0 : errno;
    switch (savedErrno)
    {
    case 0:
    case EINPROGRESS:
    case EINTR:
    case EISCONN:
        connecting(sockfd);
        break;

    case EAGAIN:
    case EADDRINUSE:
    case EADDRNOTAVAIL:
    case ECONNREFUSED:
    case ENETUNREACH:
        retry(sockfd);
        break;

    case EACCES:
    case EPERM:
    case EAFNOSUPPORT:
    case EALREADY:
    case EBADF:
    case EFAULT:
    case ENOTSOCK:
        LOG_ERROR("connect error in Connector::startInLoop %d", savedErrno);
        ::close(sockfd);
        break;

    default:
        LOG_ERROR("Unexpected error in Connector::startInLoop %d", savedErrno);
        ::close(sockfd);
        // connectErrorCallback_();
        break;
    }
}

void Connector::restart() {
    setState(States::Kdisconnected);
    retryDelayMs_ = KInitRetryDelayMs;
    connect_ = true;
    loop_->queueInLoop(std::bind(&Connector::startInLoop, shared_from_this()));
}

void Connector::connecting(int socket) {
    setState(States::Kconnecting);
    channel_.reset(new Channel(loop_, socket));
    channel_->setWriteCallback(std::bind(&Connector::handleWrite, shared_from_this()));
    channel_->setErrorCallback(std::bind(&Connector::handleError, shared_from_this()));
    channel_->enableWriting();
}

int Connector::removeAndResetChannel() {
    channel_->disableAll();
    channel_->remove();
    int sockfd = channel_->fd();
    loop_->queueInLoop(std::bind(&Connector::resetChannel, shared_from_this()));
    return sockfd;
}

void Connector::resetChannel() {
    channel_.reset();
}

void Connector::handleWrite() {
    LOG_INFO("Connector::handleWrite %d", static_cast<int>(state_.load()));
    if (state_ == States::Kconnecting)
    {
        int sockfd = removeAndResetChannel();
        int err = sockets::getSocketError(sockfd);
        if (err)
        {
            LOG_ERROR("Connector::handleWrite - SO_ERROR = %d", err);
            retry(sockfd);
        } else if (sockets::isSelfConnect(sockfd))
        {
            LOG_ERROR("Connector::handleWrite - Self connect");
            retry(sockfd);
        } else
        {
            setState(States::Kconnected);
            if (connect_)
            {
                newConnectionCallback_(sockfd);
            } else
            {
                ::close(sockfd);
            }
        }
    }
}

void Connector::handleError() {
    LOG_ERROR("Connector::handleError state= %d", static_cast<int>(state_.load()));
    if (state_ == States::Kconnecting)
    {
        int sockfd = removeAndResetChannel();
        int err = sockets::getSocketError(sockfd);
        LOG_ERROR("SO_ERROR = %d", err);
        retry(sockfd);
    }
}

void Connector::retry(int sockfd) {
    ::close(sockfd);
    setState(States::Kdisconnected);
    if (connect_)
    {
        LOG_INFO("Connector::retry - Retry connecting to %s in  %d  milliseconds.", serverAddr_.toIpPort().c_str(),
                 static_cast<int>(retryDelayMs_));
        loop_->runAfter(retryDelayMs_ / 1000.0, std::bind(&Connector::startInLoop, shared_from_this()));
        retryDelayMs_ = std::min(retryDelayMs_ * 2, KMAXRetryDelayMs);
    } else
    {
        LOG_INFO("do not connect");
    }
}