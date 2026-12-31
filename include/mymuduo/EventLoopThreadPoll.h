#pragma once
#include "EventLoopThread.h"
#include "noncopyable.h"
#include <functional>
#include <memory>
#include <vector>
#include "EventLoop.h"
class EventloopThreadPoll : public noncopyable {
public:
    using ThreadInitCallback = std::function<void(EventLoop *)>;
    EventloopThreadPoll(EventLoop *baseLoop, const std::string &nameArg);
    ~EventloopThreadPoll();

    void setThreadNum(int numThreads) { numThread_ = numThreads; }
    void start(const ThreadInitCallback &cb = ThreadInitCallback());

    EventLoop *getNextLoop();

    std::vector<EventLoop *> getAllLoops();

    bool started() const { return started_; }
    const std::string name() { return name_; }

private:
    EventLoop *baseLoop_;
    std::string name_;
    bool started_;
    int numThread_;
    int next_;
    std::vector<std::unique_ptr<EventloopThread>> threads_;
    std::vector<EventLoop *> loops_;
};