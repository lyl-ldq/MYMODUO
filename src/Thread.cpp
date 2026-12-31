#include "Thread.h"
#include "CurrentThread.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>
#include <future>
#include <string>
std::atomic_int32_t Thread::numCreated_(0);

Thread::Thread(ThreadFunc func, const std::string &name)
    : started_(false), joined_(false), tid_(0), func_(std::move(func)), name_(name) {
    setDefaultName();
}
Thread::~Thread() {
    if (started_ && !joined_)
    {
        thread_->detach();
    }
}
void Thread::start() {
    started_ = true;
    auto ready = std::make_shared<std::promise<void>>();
    auto f = ready->get_future();
    thread_ = std::make_shared<std::thread>([this, ready]() {
        tid_ = CurrentThread::Tid();
        ready->set_value();
        func_();
    });
    f.wait(); // 异常安全，无生命周期问题
}
void Thread::join() {
    joined_ = true;
    thread_->join();
}

void Thread::setDefaultName() {
    int num = numCreated_.fetch_add(1);
    if (name_.empty())
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "Thread%d", num);
        name_ = buf;
    }
}
