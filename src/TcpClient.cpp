#include "TcpClient.h"
#include "Connector.h"
#include "EventLoop.h"
#include "Logger.h"
#include "SoketsOps.h"

namespace detail {
void removeConnection(EventLoop *loop, const TcpConnectionPtr &conn) {
    loop->queueInLoop(std::bind(&TcpConnection::connectDestroryed, conn));
}

void removeConnector(const ConnectorPtr &connector) {}
} // namespace detail

TcpClient::TcpClient(EventLoop *loop, const InetAddress &serverAddr, const std::string &name)
    : loop_(CHECK_NOTNULL(loop)),
      connector_(new Connector(loop, serverAddr)),
      name_(name),
      connectionCallback_(),
      messageCallback_(),
      retry_(false),
      connect_(false),
      nextConnId(1) {

    connector_->setNewConnectionCallback(std::bind(&TcpClient::newConnection, this, std::placeholders::_1));
    LOG_INFO("TcpClient::TcpClient[ %s ] - connector %p ", name_.c_str(), connector_.get());
}

TcpClient::~TcpClient() {
    LOG_INFO("TcpClient::~TcpClient[ %s ] - connector %p ", name_.c_str(), connector_.get());
    TcpConnectionPtr conn;
    bool unique = false;
    {
        std::unique_lock<std::mutex> lc(mutex_);
        unique = connection_.unique();
        conn = connection_;
    }
    if (conn)
    {
        CloseCallback cb = std::bind(&detail::removeConnection, loop_, std::placeholders::_1);
        loop_->runInLoop(std::bind(&TcpConnection::setCloseCallback, conn, cb));
        if (unique)
        {
            conn->forceClose();
        }
    } else
    {
        connector_->stop();
        loop_->runAfter(1, std::bind(&detail::removeConnector, connector_));
    }
}

void TcpClient::connect() {

    LOG_INFO("TcpClient::connect[ %s ] - connecting to %s", name_.c_str(),
             connector_->serverAddress().toIpPort().c_str());
    connect_ = true;
    connector_->start();
}

void TcpClient::disconnect() {
    connect_ = false;
    {
        std::unique_lock<std::mutex> lc(mutex_);
        if (connection_)
        {
            connection_->shutdown();
        }
    }
}

void TcpClient::stop() {
    connect_ = false;
    connector_->stop();
}

void TcpClient::newConnection(int sockfd) {
    InetAddress peeraddr(sockets::getPeerAddr(sockfd));
    char buf[32];
    snprintf(buf, sizeof(buf), ":%s#%d", peeraddr.toIpPort().c_str(), nextConnId);
    ++nextConnId;
    std::string connName = name_ + buf;

    InetAddress localAddr(sockets::getLocalAddr(sockfd));

    TcpConnectionPtr conn(new TcpConnection(loop_, connName, sockfd, localAddr, peeraddr));

    conn->setConnectionCallback(connectionCallback_);
    conn->setMassageCallback(messageCallback_);
    conn->setWriteCompleteCallback(writeCompleteCallback_);
    conn->setCloseCallback(std::bind(&TcpClient::removeConnection, this, std::placeholders::_1));
    {
        std::unique_lock<std::mutex> lc(mutex_);
        connection_ = conn;
    }
    conn->connectEstablished();
}

void TcpClient::removeConnection(const TcpConnectionPtr &conn) {
    {
        std::unique_lock<std::mutex> lc(mutex_);
        connection_.reset();
    }

    loop_->queueInLoop(std::bind(&TcpConnection::connectDestroryed, conn));
    if (retry_ && connect_)
    {
        LOG_INFO("TcpClient::connect[ %s ] - Reconnecting to  %s", name_.c_str(),
                 connector_->serverAddress().toIpPort().c_str());
        connector_->restart();
    }
}
