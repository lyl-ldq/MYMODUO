#pragma once
#include "Thread.h"
#include "noncopyable.h"
#include <condition_variable>
#include <functional>
#include <mutex>
#include "EventLoop.h"
#include <string>
class EventloopThread : public noncopyable {
public:
    using ThreadInitCallback = std::function<void(EventLoop *)>;
    EventloopThread(const ThreadInitCallback &cb = ThreadInitCallback(), const std::string name = std::string());
    ~EventloopThread();
    EventLoop *startloop();

private:
    void threadFunc();

    bool exiting_;
    EventLoop *loop_;
    Thread thread;
    std::condition_variable cond_;
    std::mutex mutex_;
    ThreadInitCallback callback_;
};