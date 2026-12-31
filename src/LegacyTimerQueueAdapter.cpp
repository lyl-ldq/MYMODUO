#include "LegacyTimerQueueAdapter.h"
#include "TimerQueue.h"
#include "EventLoop.h"

LegacyTimerQueueAdapter::LegacyTimerQueueAdapter(EventLoop *loop) : timerQueue_(new TimerQueue(loop)) {}

LegacyTimerQueueAdapter::~LegacyTimerQueueAdapter() = default;

TimerId LegacyTimerQueueAdapter::addTimer(TimerCallback cb, Timestamp when, double interval) {
    return timerQueue_->addTimer(std::move(cb), when, interval);
}

void LegacyTimerQueueAdapter::cancel(TimerId timerId) {
    timerQueue_->cancel(timerId);
}