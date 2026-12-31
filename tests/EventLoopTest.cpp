#include "mymuduo/EventLoop.h"

#include <gtest/gtest.h>

#include <future>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <tuple>
#include <utility>
#include <cstring>

#include "mymuduo/Buffer.h"
#include "mymuduo/Inetaddress.h"
#include "mymuduo/TcpServer.h"

TEST(EventLoopTest, queuedCallbacksRunOnceOnLoopThread) {
    std::promise<EventLoop *> loopPromise;
    auto loopReady = loopPromise.get_future();
    std::promise<std::pair<bool, int>> resultPromise;
    auto result = resultPromise.get_future();

    std::thread loopThread([&] {
        EventLoop loop;
        loopPromise.set_value(&loop);
        loop.loop();
    });

    EventLoop *loop = loopReady.get();
    loop->queueInLoop([&] {
        int callbackCount = 1;
        const bool queuedCallbackOnLoopThread = loop->isInLoopThread();

        loop->runInLoop([&] { ++callbackCount; });
        resultPromise.set_value({queuedCallbackOnLoopThread, callbackCount});
        loop->quit();
    });

    const auto [ranOnLoopThread, callbackCount] = result.get();
    loopThread.join();

    EXPECT_TRUE(ranOnLoopThread);
    EXPECT_EQ(callbackCount, 2);
}

TEST(EventLoopTest, runInLoopExecutesImmediatelyOnOwnerThread) {
    EventLoop loop;
    bool callbackRan = false;

    loop.runInLoop([&] { callbackRan = true; });

    EXPECT_TRUE(callbackRan);
}

TEST(EventLoopTest, timersFireAndRepeatingTimerCanBeCancelled) {
    std::promise<std::tuple<int, int, int>> resultPromise;
    auto result = resultPromise.get_future();

    std::thread loopThread([&] {
        EventLoop loop;
        int oneShotCount = 0;
        int repeatingCount = 0;
        int cancelledCount = 0;

        loop.runAfter(0.01, [&] { ++oneShotCount; });
        const TimerId cancelledTimer = loop.runAfter(0.02, [&] { ++cancelledCount; });
        loop.cancle(cancelledTimer);
        TimerId repeatingTimer;
        repeatingTimer = loop.runEvery(0.01, [&] {
            ++repeatingCount;
            if (repeatingCount == 3) {
                loop.cancle(repeatingTimer);
                loop.runAfter(0.03, [&] {
                    resultPromise.set_value({oneShotCount, repeatingCount, cancelledCount});
                    loop.quit();
                });
            }
        });

        loop.loop();
    });

    const auto [oneShotCount, repeatingCount, cancelledCount] = result.get();
    loopThread.join();

    EXPECT_EQ(oneShotCount, 1);
    EXPECT_EQ(repeatingCount, 3);
    EXPECT_EQ(cancelledCount, 0);
}

TEST(TcpServerTest, echoesPayloadAndHandlesPeerDisconnect) {
    const int probe = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    ASSERT_GE(probe, 0);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    ASSERT_EQ(::bind(probe, reinterpret_cast<sockaddr *>(&address), sizeof(address)), 0);
    socklen_t addressLength = sizeof(address);
    ASSERT_EQ(::getsockname(probe, reinterpret_cast<sockaddr *>(&address), &addressLength), 0);
    const auto port = ntohs(address.sin_port);
    ::close(probe);

    std::promise<EventLoop *> loopPromise;
    auto loopReady = loopPromise.get_future();
    std::promise<void> peerDisconnectedPromise;
    auto peerDisconnected = peerDisconnectedPromise.get_future();

    std::thread serverThread([&] {
        EventLoop loop;
        TcpServer server(&loop, InetAddress(port), "EventLoopTestEcho");
        server.setThreadNum(0);
        server.setConnectionCallbck([&](const TcpConnectionPtr &connection) {
            if (!connection->connected()) {
                peerDisconnectedPromise.set_value();
                loop.quit();
            }
        });
        server.setMessageCallback([](const TcpConnectionPtr &connection, Buffer *buffer, Timestamp) {
            connection->send(buffer->retrieveAllAsString());
        });
        server.start();
        loopPromise.set_value(&loop);
        loop.loop();
    });

    EventLoop *loop = loopReady.get();
    const int client = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    ASSERT_GE(client, 0);
    timeval timeout{2, 0};
    ASSERT_EQ(::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    serverAddress.sin_port = htons(port);
    const bool connected = ::connect(client, reinterpret_cast<sockaddr *>(&serverAddress), sizeof(serverAddress)) == 0;
    const std::string payload = "event-loop-echo";
    const ssize_t sent = connected ? ::send(client, payload.data(), payload.size(), 0) : -1;

    std::string echoed;
    char bytes[64];
    while (sent == static_cast<ssize_t>(payload.size()) && echoed.size() < payload.size()) {
        const ssize_t received = ::recv(client, bytes, sizeof(bytes), 0);
        if (received <= 0) break;
        echoed.append(bytes, static_cast<size_t>(received));
    }

    ::shutdown(client, SHUT_WR);
    ::close(client);
    if (!connected || sent != static_cast<ssize_t>(payload.size())) loop->quit();

    const bool observedDisconnect = peerDisconnected.wait_for(std::chrono::seconds(3)) == std::future_status::ready;
    serverThread.join();

    EXPECT_TRUE(connected);
    EXPECT_EQ(sent, static_cast<ssize_t>(payload.size()));
    EXPECT_EQ(echoed, payload);
    EXPECT_TRUE(observedDisconnect);
}
