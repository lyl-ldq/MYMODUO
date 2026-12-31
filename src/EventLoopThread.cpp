#include "EventLoopThread.h"
#include "EventLoop.h"
#include "Thread.h"
#include <condition_variable>
#include <mutex>

EventloopThread::EventloopThread(const ThreadInitCallback &cb, const std::string name)
    : loop_(nullptr),
      exiting_(false),
      thread(std::bind(&EventloopThread::threadFunc, this), name),
      mutex_(),
      cond_(),
      callback_(cb) {}

EventloopThread::~EventloopThread() {
    exiting_ = true;
    if (loop_ != nullptr)
    {
        loop_->quit();
        thread.join();
    }
}
EventLoop *EventloopThread::startloop() {
    thread.start();
    EventLoop *loop = nullptr;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while (loop_ == nullptr)
        {
            cond_.wait(lock);
        }
        loop = loop_;
    }
    return loop;
}

void EventloopThread::threadFunc() {
    EventLoop loop;
    if (callback_)
    {
        callback_(&loop);
    }

    {
        std::unique_lock<std::mutex> lock(mutex_);
        loop_ = &loop;
        cond_.notify_one();
    }
    loop.loop();
    std::unique_lock<std::mutex> lock(mutex_);
    loop_ = nullptr;
}