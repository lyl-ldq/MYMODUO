#pragma once
#include <atomic>
#include <set>
#include <vector>
#include "Callbacks.h"
#include "Timestamp.h"
#include "Channel.h"

class EventLoop;
class Timer;
class TimerId;

class TimerQueue : noncopyable {
public:
    explicit TimerQueue(EventLoop *loop);
    ~TimerQueue();

    TimerId addTimer(TimerCallback cb, Timestamp when, double interval);
    void cancel(TimerId timerid);

private:
    using Entry = std::pair<Timestamp, Timer *>;
    using TimerList = std::set<Entry>;
    using ActiveTimer = std::pair<Timer *, int64_t>;
    using ActiveTimerSet = std::set<ActiveTimer>;

    void addTimerInLoop(Timer *timer);
    void cancelInLoop(TimerId timerId);

    void handleRead();

    std::vector<Entry> getExpired(Timestamp now);
    void reset(const std::vector<Entry> &expired, Timestamp now);

    bool insert(Timer *timer);

    EventLoop *loop_;
    const int timerfd_;
    Channel timerfdChannel_;

    TimerList timers_;

    ActiveTimerSet activeTimers_;
    std::atomic_bool callinExpiredTimers_;
    ActiveTimerSet cancelingTimers_;
};