#pragma once

#include "noncopyable.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

class Thread : public noncopyable {
public:
    using ThreadFunc = std::function<void()>;
    explicit Thread(ThreadFunc, const std::string &name = std::string());
    ~Thread();
    void start();
    void join();

    bool started() const { return started_; }
    pid_t tid() { return tid_; }

private:
    void setDefaultName();

    bool started_;
    bool joined_;
    std::shared_ptr<std::thread> thread_;
    pid_t tid_;
    ThreadFunc func_;
    std::string name_;
    static std::atomic_int32_t numCreated_;
};