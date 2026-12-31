#include "mymuduo/Inetaddress.h"
#include "mymuduo/TcpClient.h"
#include "mymuduo/EventLoop.h"
#include "mymuduo/EventLoopThread.h"
#include "mymuduo/TcpConnection.h"
#include "mymuduo/Buffer.h"
#include "mymuduo/CountDownLatch.h"
#include <functional>
#include <iostream>
#include <string>

class TestClient {
public:
    TestClient(const std::string &ip, int port)
        : latch_(1),
          loop_thread_(),
          base_loop_(loop_thread_.startloop()),
          client_(base_loop_, InetAddress(static_cast<uint16_t>(port), ip), "TestClient") {
        client_.setConnectionCallback(std::bind(&TestClient::onConnection, this, std::placeholders::_1));
        client_.setMessageCallback(std::bind(&TestClient::onMessage, this, std::placeholders::_1, std::placeholders::_2,
                                             std::placeholders::_3));
        client_.enableRetry(); // 断线后自动重连
        client_.connect();
        latch_.wait(); // 等第一次连上
    }

    bool send(const std::string &msg) {
        TcpConnectionPtr conn = client_.connection();
        if (!conn || !conn->connected())
        {
            std::cerr << "当前未连接，发送失败\n";
            return false;
        }
        conn->send(msg);
        return true;
    }

private:
    void onConnection(const TcpConnectionPtr &conn) {
        if (conn->connected())
        {
            std::cout << "连接建立\n";
            if (!connectedOnce_)
            {
                connectedOnce_ = true;
                latch_.countDown();
            }
        } else
        {
            std::cout << "连接断开，等待自动重连...\n";
        }
    }

    void onMessage(const TcpConnectionPtr &conn, Buffer *buf, Timestamp) {
        std::string response = buf->retrieveAllAsString();
        std::cout << "收到响应: " << response << std::endl;
    }

    CountDownLatch latch_;
    bool connectedOnce_ = false;
    EventloopThread loop_thread_;
    EventLoop *base_loop_;
    TcpClient client_;
};

int main() {
    TestClient client("127.0.0.1", 8888);
    std::string line;
    while (std::getline(std::cin, line)) // 主线程不退出，连接就一直保持
    {
        if (line == "quit")
            break;
        client.send(line); // 同一条连接上反复发
    }
    return 0;
}