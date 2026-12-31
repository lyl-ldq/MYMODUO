#pragma once
#include "Timestamp.h"
#include "Callbacks.h"

class EventLoop;
class TimerId;

class TimerQueueInterface {
public:
    virtual ~TimerQueueInterface() = default;

    virtual TimerId addTimer(TimerCallback cb, Timestamp when, double interval) = 0;
    virtual void cancel(TimerId timerId) = 0;

    static TimerQueueInterface *create(EventLoop *loop);
};
