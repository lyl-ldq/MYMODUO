#include "TimerQueueInterface.h"
#include "LegacyTimerQueueAdapter.h"
#include "WheelTimerQueue.h"
#include <cstdlib>
#include <cstring>

TimerQueueInterface *TimerQueueInterface::create(EventLoop *loop) {
    const char *type = ::getenv("MUDUO_TIMER_TYPE");
    if (type && ::strcmp(type, "wheel") == 0)
    {
        return new WheelTimerQueue(loop);
    } else
    {
        return new LegacyTimerQueueAdapter(loop);
    }
}