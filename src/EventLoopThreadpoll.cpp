#include "EventLoopThreadPoll.h"
#include "EventLoop.h"
#include "EventLoopThread.h"
#include <cstdio>
#include <memory>
#include <vector>
#include <memory.h>
EventloopThreadPoll::EventloopThreadPoll(EventLoop *baseLoop, const std::string &nameArg)
    : baseLoop_(baseLoop), name_(nameArg), started_(false), numThread_(0), next_(0) {}
EventloopThreadPoll::~EventloopThreadPoll() {}

void EventloopThreadPoll::start(const ThreadInitCallback &cb) {
    started_ = true;
    for (int i = 0; i < numThread_; i++)
    {
        std::vector<char> buf(name_.size() + 32);
        snprintf(buf.data(), buf.size(), "%s%d", name_.c_str(), i);
        EventloopThread *t = new EventloopThread(cb, buf.data());
        threads_.push_back(std::unique_ptr<EventloopThread>(t));
        loops_.push_back(t->startloop());
    }
    if (numThread_ == 0 && cb)
    {
        cb(baseLoop_);
    }
}

EventLoop *EventloopThreadPoll::getNextLoop() {
    EventLoop *loop = baseLoop_;

    if (!loops_.empty())
    {
        loop = loops_[next_];
        next_++;
        if (next_ >= loops_.size())
        {
            next_ = 0;
        }
    }
    return loop;
}

std::vector<EventLoop *> EventloopThreadPoll::getAllLoops() {
    if (loops_.empty())
    {
        return std::vector<EventLoop *>(1, baseLoop_);
    } else
    {
        return loops_;
    }
}