#pragma once
#include "copyable.h"
#include <cstdint>

class Timer;
class WheelTimerQueue;

class TimerId : public copyable {
public:
    TimerId() : timer_(nullptr), sequence_(0) {}

    TimerId(Timer *timer, int64_t seq) : timer_(timer), sequence_(seq) {}

    // default copy-ctor, dtor and assignment are okay

    friend class TimerQueue;
    friend class WheelTimerQueue;

private:
    Timer *timer_;
    int64_t sequence_;
};