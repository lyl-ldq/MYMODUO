#include "mymuduo/TcpServer.h"
#include "mymuduo/EventLoop.h"
#include "mymuduo/TcpConnection.h"
#include "mymuduo/Buffer.h"
#include "mymuduo/Logger.h"
#include <functional>
#include <string>

class EchoServer {
public:
    EchoServer(EventLoop *loop, const InetAddress &listenAddr, const std::string &name)
        : server_(loop, listenAddr, name) {
        server_.setConnectionCallbck(std::bind(&EchoServer::onConnection, this, std::placeholders::_1));
        server_.setMessageCallback(std::bind(&EchoServer::onMessage, this, std::placeholders::_1, std::placeholders::_2,
                                             std::placeholders::_3));
        server_.setThreadNum(2);
    }

    void start() { server_.start(); }

private:
    void onConnection(const TcpConnectionPtr &conn) {
        if (conn->connected())
            LOG_INFO("Connection UP: %s", conn->peerAddr().toIpPort().c_str());
        else
            LOG_INFO("Connection DOWN: %s", conn->peerAddr().toIpPort().c_str());
    }

    void onMessage(const TcpConnectionPtr &conn, Buffer *buf, Timestamp) {
        std::string msg = buf->retrieveAllAsString();
        conn->send(msg);
    }

    TcpServer server_;
};

int main() {
    EventLoop loop;
    InetAddress listenAddr(8888);
    EchoServer server(&loop, listenAddr, "EchoServer");
    server.start();
    loop.loop();
    return 0;
}