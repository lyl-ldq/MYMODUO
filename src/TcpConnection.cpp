#include "TcpConnection.h"
#include "Logger.h"
#include "WeakCallback.h"
#include "Channel.h"
#include "EventLoop.h"
#include "Socket.h"

TcpConnection::TcpConnection(EventLoop *loop, const std::string &nameArg, int sockfd, const InetAddress &localAddr,
                             const InetAddress &peerAddr)
    : loop_(CHECK_NOTNULL(loop)),
      name_(nameArg),
      state_(StateE::KConnecting),
      reading_(true),
      socket_(new Socket(sockfd)),
      channel_(new Channel(loop, sockfd)),
      localAddr_(localAddr),
      peerAddr_(peerAddr),
      highWaterMark_(64 * 1024 * 1024) {
    channel_->setReadCallback(std::bind(&TcpConnection::handleRead, this, std::placeholders::_1));
    channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
    channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
    channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
    LOG_INFO("TcpConnection::ctor[%s] at fd=%d\n", nameArg.c_str(), sockfd);
    socket_->setKeepAlive(true);
}
TcpConnection::~TcpConnection() {
    LOG_INFO("TcpConnection::dtor[%s] at fd=%d state=%d\n", name_.c_str(), channel_->fd(), (int)state_.load());
}

void TcpConnection::send(const std::string &buf) {
    if (state_ == StateE::KConnected)
    {
        if (loop_->isInLoopThread())
        {
            sendInLoop(buf.c_str(), buf.size());

        } else
        {
            std::string copy(buf);
            auto self = shared_from_this();
            loop_->runInLoop([self, copy]() { self->sendInLoop(copy.data(), copy.size()); });
        }
    }
}
void TcpConnection::sendInLoop(const void *data, size_t len) {
    ssize_t nwrote = 0;
    size_t remaining = 0;
    bool faultError = false;
    if (state_ == StateE::KDisconnected)
    {
        LOG_ERROR("disconnected,give up writing!");
        return;
    }
    if (!channel_->isWriting() && outputbuffer_.readableBytes() == 0)
    {
        nwrote = ::write(channel_->fd(), data, len);
        if (nwrote > 0)
        {
            remaining = len - nwrote;
            if (remaining == 0 && writeCompleteCallback_)
            {
                loop_->queueInLoop(std::bind(writeCompleteCallback_, shared_from_this()));
            }
        } else
        {
            nwrote = 0;
            remaining = len;
            if (errno != EWOULDBLOCK)
            {
                LOG_ERROR("TcpConnection::sendInLoop");
                if (errno == EPIPE || errno == ECONNRESET)
                {
                    faultError = true;
                }
            }
        }
    }
    if (!faultError && remaining > 0)
    {
        int oldlen = outputbuffer_.readableBytes();
        if (oldlen + remaining > highWaterMark_ && oldlen < highWaterMark_ && hightWaterMarkCallback_)
        {
            loop_->queueInLoop(std::bind(hightWaterMarkCallback_, shared_from_this(), oldlen + remaining));
        }
        outputbuffer_.append((char *)data + nwrote, remaining);
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
    }
}
void TcpConnection::handleRead(Timestamp rvceiveTime) {
    int saveErrno = 0;
    ssize_t n = inputbuffer_.readFd(channel_->fd(), &saveErrno);
    if (n > 0)
    {
        messageCallback_(shared_from_this(), &inputbuffer_, rvceiveTime);
    } else if (n == 0)
    {
        handleClose();
    } else
    {
        errno = saveErrno;
        LOG_ERROR("TcpConnection::handleRead!");
        handleError();
    }
}
void TcpConnection::handleWrite() {
    if (channel_->isWriting())
    {
        int saveErrno = 0;
        ssize_t n = outputbuffer_.writeFd(channel_->fd(), &saveErrno);
        if (n > 0)
        {
            outputbuffer_.retrieve(n);
            if (outputbuffer_.readableBytes() == 0)
            {
                channel_->disenableWriting();
                if (writeCompleteCallback_)
                {
                    loop_->queueInLoop(std::bind(writeCompleteCallback_, shared_from_this()));
                }
                if (state_ == StateE::KDisconnecting)
                {
                    shutdownInLoop();
                }
            }
        } else
        {
            LOG_ERROR("TcpConnection::handleWrite!");
        }
    } else
    {
        LOG_ERROR("TcpConnection fd=%d is down ,no more writing\n", channel_->fd());
    }
}
void TcpConnection::handleClose() {
    LOG_INFO("TcpConnection::handleClose fd=%d state=%d\n", channel_->fd(), static_cast<int>(state_.load()));
    setState(StateE::KDisconnected);
    channel_->disableAll();
    TcpConnectionPtr connPtr(shared_from_this());
    connectionCallback_(connPtr);
    closeCallback_(connPtr);
}
void TcpConnection::handleError() {
    int optval = 0;
    socklen_t optlen = static_cast<socklen_t>(sizeof(optval));
    int err = 0;
    if (::getsockopt(channel_->fd(), SOL_SOCKET, SO_ERROR, &optval, &optlen) < 0)
    {
        err = errno;

    } else
    {
        err = optval;
    }

    LOG_ERROR("TcpConnection::handelError name%s -SO_ERROR%d \n", name_.c_str(), err);
}

void TcpConnection::shutdown() {
    if (state_ == StateE::KConnected)
    {
        setState(StateE::KDisconnecting);
        loop_->runInLoop(std::bind(&TcpConnection::shutdownInLoop, this));
    }
}
void TcpConnection::shutdownInLoop() {
    if (!channel_->isWriting())
    {
        socket_->shutdownWrite();
    }
}

void TcpConnection::forceClose() {
    if (state_ == StateE::KConnected || state_ == StateE::KDisconnecting)
    {
        setState(StateE::KDisconnecting);
        loop_->queueInLoop(std::bind(&TcpConnection::forceCloseInLoop, shared_from_this()));
    }
}

void TcpConnection::forceCloseWithDelay(double seconds) {
    if (state_ == StateE::KConnected || state_ == StateE::KDisconnecting)
    {
        setState(StateE::KDisconnecting);
        loop_->runAfter(seconds, makeWeakCallback(shared_from_this(), &TcpConnection::forceClose));
    }
}
void TcpConnection::forceCloseInLoop() {
    if (state_ == StateE::KConnected || state_ == StateE::KDisconnecting)
    {
        handleClose();
    }
}

void TcpConnection::connectEstablished() {
    setState(StateE::KConnected);
    channel_->tie(shared_from_this());
    channel_->enableReading();
    connectionCallback_(shared_from_this());
}
void TcpConnection::connectDestroryed() {
    if (state_ == StateE::KConnected)
    {
        setState(StateE::KDisconnected);
        channel_->disableAll();
        connectionCallback_(shared_from_this());
    }
    channel_->remove();
}