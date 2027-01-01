#include "mymuduo/EventLoop.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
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
#include "mymuduo/Timestamp.h"
#include "mymuduo/WheelTimerQueue.h"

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

// 验证同一到期批次中，先执行的回调能取消尚未开始的后续定时器。
TEST(EventLoopTest, callbackCanCancelAnotherExpiredTimerBeforeItStarts) {
    std::promise<std::pair<int, int>> resultPromise;
    auto result = resultPromise.get_future();

    std::thread loopThread([&] {
        EventLoop loop;
        int firstCount = 0;
        int cancelledCount = 0;
        const Timestamp firstExpiration = addTime(Timestamp::now(), 0.02);
        const Timestamp secondExpiration = addTime(firstExpiration, 0.01);
        TimerId secondTimer;

        loop.runAt(firstExpiration, [&] {
            ++firstCount;
            loop.cancle(secondTimer);
        });
        secondTimer = loop.runAt(secondExpiration, [&] { ++cancelledCount; });
        loop.runAt(addTime(secondExpiration, 0.01), [&] {
            resultPromise.set_value({firstCount, cancelledCount});
            loop.quit();
        });

        // 让两个定时器都到期后再启动事件循环，以便它们进入同一到期批次。
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        loop.loop();
    });

    const auto [firstCount, cancelledCount] = result.get();
    loopThread.join();

    EXPECT_EQ(firstCount, 1);
    EXPECT_EQ(cancelledCount, 0);
}

// 验证重复回调开始后收到取消请求时，本次回调完成但不会再次调度。
TEST(EventLoopTest, cancellationAfterRepeatingCallbackStartsAllowsItToFinish) {
    std::promise<std::pair<EventLoop *, TimerId>> readyPromise;
    auto ready = readyPromise.get_future();
    std::promise<void> callbackEnteredPromise;
    auto callbackEntered = callbackEnteredPromise.get_future();
    std::promise<void> releaseCallbackPromise;
    auto releaseCallback = releaseCallbackPromise.get_future().share();
    std::promise<int> finishedPromise;
    auto finished = finishedPromise.get_future();
    std::atomic<int> callbackCount{0};

    std::thread loopThread([&] {
        EventLoop loop;
        TimerId timer = loop.runEvery(0.01, [&] {
            const int count = callbackCount.fetch_add(1) + 1;
            if (count == 1) {
                callbackEnteredPromise.set_value();
                releaseCallback.wait();
            }
        });
        readyPromise.set_value({&loop, timer});
        loop.loop();
    });

    const auto [loop, timer] = ready.get();
    const bool entered = callbackEntered.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    if (entered) {
        loop->cancle(timer);
        loop->queueInLoop([&] {
            // 此任务在取消生效且已进入的回调返回后运行。
            finishedPromise.set_value(callbackCount.load());
            loop->quit();
        });
    } else {
        loop->queueInLoop([loop] { loop->quit(); });
    }
    releaseCallbackPromise.set_value();

    const bool finishedInTime = finished.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    loopThread.join();

    EXPECT_TRUE(entered);
    EXPECT_TRUE(finishedInTime);
    if (finishedInTime) EXPECT_EQ(finished.get(), 1);
}

// 验证跨越一级、二级和三级时间轮边界时，级联后的定时器均按期触发。
TEST(WheelTimerQueueTest, cascadesAcrossFirstSecondAndThirdLevelBoundaries) {
    constexpr int64_t firstLevelSize = 1 << 10;
    constexpr int64_t thirdLevelSpan = firstLevelSize * 60;

    int64_t fakeNow = Timestamp::now().microSecondsSinceEpoch() / 1000;
    fakeNow = (fakeNow / thirdLevelSpan) * thirdLevelSpan + thirdLevelSpan - 2;
    EventLoop loop;
    WheelTimerQueue wheel(&loop, [&fakeNow] { return fakeNow; });

    int firstLevelCount = 0;
    int secondLevelCount = 0;
    int thirdLevelCount = 0;
    const int64_t start = fakeNow;

    wheel.addTimer([&] { ++firstLevelCount; }, Timestamp((start + 4) * 1000), 0.0);
    wheel.addTimer([&] { ++secondLevelCount; }, Timestamp((start + firstLevelSize + 1) * 1000), 0.0);
    wheel.addTimer([&] { ++thirdLevelCount; }, Timestamp((start + thirdLevelSpan + 1) * 1000), 0.0);

    fakeNow = start + thirdLevelSpan + 2;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();

    EXPECT_EQ(firstLevelCount, 1);
    EXPECT_EQ(secondLevelCount, 1);
    EXPECT_EQ(thirdLevelCount, 1);
}

// 验证同一到期槽位中的回调可取消紧随其后的定时器。
TEST(WheelTimerQueueTest, callbackCanCancelNextTimerInSameBucket) {
    int64_t fakeNow = Timestamp::now().microSecondsSinceEpoch() / 1000;
    EventLoop loop;
    WheelTimerQueue wheel(&loop, [&fakeNow] { return fakeNow; });
    int firstCount = 0;
    int cancelledCount = 0;
    TimerId cancelledTimer;
    const Timestamp expiration((fakeNow + 1) * 1000);

    wheel.addTimer([&] {
        ++firstCount;
        wheel.cancel(cancelledTimer);
    }, expiration, 0.0);
    cancelledTimer = wheel.addTimer([&] { ++cancelledCount; }, expiration, 0.0);

    fakeNow += 2;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();

    EXPECT_EQ(firstCount, 1);
    EXPECT_EQ(cancelledCount, 0);
}

// 验证事件循环滞后时，新加入的未来定时器不会因追赶 tick 而提前触发。
TEST(WheelTimerQueueTest, addingTimerAfterLoopDelayDoesNotFireEarly) {
    int64_t fakeNow = Timestamp::now().microSecondsSinceEpoch() / 1000;
    EventLoop loop;
    WheelTimerQueue wheel(&loop, [&fakeNow] { return fakeNow; });
    int callbackCount = 0;

    fakeNow += 100; // 模拟外部时间已前进、时间轮逻辑游标尚未追上的情况。
    wheel.addTimer([&] { ++callbackCount; }, Timestamp((fakeNow + 10) * 1000), 0.0);

    fakeNow += 5;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();
    EXPECT_EQ(callbackCount, 0);

    fakeNow += 6;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();
    EXPECT_EQ(callbackCount, 1);
}

// 验证已过期的旧 TimerId 不会取消后续定时器。
TEST(WheelTimerQueueTest, staleTimerIdDoesNotCancelLaterTimer) {
    int64_t fakeNow = Timestamp::now().microSecondsSinceEpoch() / 1000;
    EventLoop loop;
    WheelTimerQueue wheel(&loop, [&fakeNow] { return fakeNow; });
    int oldCallbackCount = 0;
    int replacementCallbackCount = 0;

    TimerId oldTimer = wheel.addTimer([&] { ++oldCallbackCount; }, Timestamp((fakeNow + 1) * 1000), 0.0);
    fakeNow += 2;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();
    ASSERT_EQ(oldCallbackCount, 1);

    wheel.addTimer([&] { ++replacementCallbackCount; }, Timestamp((fakeNow + 10) * 1000), 0.0);
    wheel.cancel(oldTimer);
    fakeNow += 11;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
    wheel.handleRead();

    EXPECT_EQ(replacementCallbackCount, 1);
}

// 验证跨线程停止会关闭监听入口，但保留已建立连接直到对端断开。
TEST(TcpServerTest, stopFromAnotherThreadClosesListenerButKeepsExistingConnection) {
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
    std::promise<TcpServer *> serverPromise;
    auto serverReady = serverPromise.get_future();
    std::promise<void> peerDisconnectedPromise;
    auto peerDisconnected = peerDisconnectedPromise.get_future();

    std::thread serverThread([&] {
        EventLoop loop;
        TcpServer server(&loop, InetAddress(port), "EventLoopTestEcho");
        server.setThreadNum(0);
        std::string firstConnectionName;
        server.setConnectionCallbck([&](const TcpConnectionPtr &connection) {
            if (connection->connected()) {
                if (firstConnectionName.empty()) firstConnectionName = connection->name();
            } else if (connection->name() == firstConnectionName) {
                peerDisconnectedPromise.set_value();
            }
        });
        server.setMessageCallback([](const TcpConnectionPtr &connection, Buffer *buffer, Timestamp) {
            connection->send(buffer->retrieveAllAsString());
        });
        server.start();
        loopPromise.set_value(&loop);
        serverPromise.set_value(&server);
        loop.loop();
    });

    EventLoop *loop = loopReady.get();
    TcpServer *server = serverReady.get();
    const int client = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    bool connected = false;
    bool echoedBeforeStop = false;
    bool echoedAfterStop = false;
    bool stoppedInTime = false;
    bool acceptedAfterStop = false;

    timeval timeout{2, 0};
    if (client >= 0) {
        (void)::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    }

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    serverAddress.sin_port = htons(port);
    if (client >= 0) {
        connected = ::connect(client, reinterpret_cast<sockaddr *>(&serverAddress), sizeof(serverAddress)) == 0;
    }

    // 向 fd 发送 payload 并完整读取回显；仅当内容一致时返回 true。
    auto roundTrip = [](int fd, const std::string &payload) {
        if (fd < 0 || ::send(fd, payload.data(), payload.size(), 0) != static_cast<ssize_t>(payload.size())) {
            return false;
        }
        std::string echoed;
        char bytes[64];
        while (echoed.size() < payload.size()) {
            const ssize_t received = ::recv(fd, bytes, sizeof(bytes), 0);
            if (received <= 0) return false;
            echoed.append(bytes, static_cast<size_t>(received));
        }
        return echoed == payload;
    };
    if (connected) echoedBeforeStop = roundTrip(client, "before-stop");

    server->stop();
    std::promise<void> stopAppliedPromise;
    auto stopApplied = stopAppliedPromise.get_future();
    loop->queueInLoop([&] { stopAppliedPromise.set_value(); });
    stoppedInTime = stopApplied.wait_for(std::chrono::seconds(2)) == std::future_status::ready;

    int secondClient = -1;
    if (stoppedInTime) {
        secondClient = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (secondClient >= 0) {
            acceptedAfterStop = ::connect(secondClient, reinterpret_cast<sockaddr *>(&serverAddress), sizeof(serverAddress)) == 0;
        }
    }
    if (connected && stoppedInTime) echoedAfterStop = roundTrip(client, "after-stop");

    if (secondClient >= 0) ::close(secondClient);
    if (client >= 0) {
        (void)::shutdown(client, SHUT_WR);
        ::close(client);
    }

    const bool observedDisconnect = connected && peerDisconnected.wait_for(std::chrono::seconds(3)) ==
                                                   std::future_status::ready;
    loop->quit();
    serverThread.join();

    EXPECT_GE(client, 0);
    EXPECT_TRUE(connected);
    EXPECT_TRUE(echoedBeforeStop);
    EXPECT_TRUE(stoppedInTime);
    EXPECT_FALSE(acceptedAfterStop);
    EXPECT_TRUE(echoedAfterStop);
    EXPECT_TRUE(observedDisconnect);
}
