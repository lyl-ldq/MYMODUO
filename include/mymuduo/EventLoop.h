#pragma once

#include "Callbacks.h"
#include "CurrentThread.h"
#include "TimerQueueInterface.h"
#include "Timestamp.h"
#include "noncopyable.h"
#include "TimerId.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <unistd.h>
#include <vector>

class Channel;
class Poller;
class TimerQueueInterface;

class EventLoop : public noncopyable {
public:
    using functor = std::function<void()>;
    EventLoop();
    ~EventLoop();

    void loop();
    void quit();
    Timestamp pollRetunTime() { return pollerRturnTime_; }

    void runInLoop(functor cb);
    void queueInLoop(functor cb);

    // size_t queuesize() const;

    TimerId runAt(Timestamp time, TimerCallback cb);

    TimerId runAfter(double delay, TimerCallback cb);

    TimerId runEvery(double interval, TimerCallback cb);

    void cancle(TimerId timerId);

    void wakeup();

    void updateChannel(Channel *channel);
    void removeChannel(Channel *channel);
    bool hasChannel(Channel *channel);

    bool isInLoopThread() const { return threadId_ == CurrentThread::Tid(); }

private:
    void handelRead();
    void dopendingFunctors();

    using ChannelList = std::vector<Channel *>;

    std::atomic_bool looping_;
    std::atomic_bool quit_;

    const pid_t threadId_;

    Timestamp pollerRturnTime_;
    std::unique_ptr<Poller> poller_;
    std::unique_ptr<TimerQueueInterface> timerQueue_;

    int wakeupfd_;
    std::unique_ptr<Channel> wakeupChannel_;

    ChannelList activeChannels_;
    Channel *currentActiveChannel_;

    std::atomic_bool callingPendindFunctions_;
    std::vector<functor> pendingFunctors_;
    std::mutex mutex_;
};