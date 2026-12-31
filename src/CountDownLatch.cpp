#include "CountDownLatch.h"
#include <condition_variable>
#include <mutex>

CountDownLatch::CountDownLatch(int count) : mutex_(), condition_(), count_(count) {}

void CountDownLatch::wait() {
    std::unique_lock<std::mutex> lc(mutex_);
    condition_.wait(lc, [this]() { return count_ == 0; });
}

void CountDownLatch::countDown() {
    std::unique_lock<std::mutex> lc(mutex_);
    count_--;
    if (count_ == 0)
    {
        condition_.notify_all();
    }
}

int CountDownLatch::getCount() const {
    std::unique_lock<std::mutex> lc(mutex_);
    return count_;
}