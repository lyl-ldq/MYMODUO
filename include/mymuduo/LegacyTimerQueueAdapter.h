#include "TimerQueueInterface.h"
#include <memory>

class TimerQueue;

class LegacyTimerQueueAdapter : public TimerQueueInterface {
public:
    explicit LegacyTimerQueueAdapter(EventLoop *loop);
    ~LegacyTimerQueueAdapter() override;

    TimerId addTimer(TimerCallback cb, Timestamp when, double interval) override;
    void cancel(TimerId timerId) override;

private:
    std::unique_ptr<TimerQueue> timerQueue_;
};