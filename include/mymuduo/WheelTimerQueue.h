#pragma once
#include "TimerQueueInterface.h"
#include "Channel.h"
#include <vector>
#include <list>
#include <unordered_map>
#include <memory>
#include <functional>

class EventLoop;
class Timer;
class TimerId;

class WheelTimerQueue : public TimerQueueInterface {
public:
    // 时钟返回当前毫秒 tick；注入时钟可稳定测试时间轮边界。
    using TickClock = std::function<int64_t()>;
    explicit WheelTimerQueue(EventLoop *loop, TickClock tickClock = {});
    ~WheelTimerQueue() override;

    TimerId addTimer(TimerCallback cb, Timestamp when, double interval) override;
    void cancel(TimerId timerId) override;

    void handleRead();

private:
    static const int kTickMs = 1;
    static const int kFirstLevelBits = 10;
    static const int kFirstLevelSize = 1 << kFirstLevelBits;
    static const int kSecondLevelSize = 60;
    static const int kThirdLevelSize = 60;

    struct TimerLocation {
        // 保存句柄序列号，避免旧 TimerId 命中地址复用后的新定时器。
        int64_t sequence;
        int level;
        int slot;
        std::list<Timer *>::iterator it;
    };

    EventLoop *loop_;
    std::vector<std::list<Timer *>> firstLevel_;
    std::vector<std::list<Timer *>> secondLevel_;
    std::vector<std::list<Timer *>> thirdLevel_;

    // tickClock_ 可注入测试时钟；currentTick_ 是下一次待处理的逻辑 tick。
    TickClock tickClock_;
    int64_t currentTick_;

    std::unordered_map<Timer *, TimerLocation> timerLocation_;
    // 暂存当前到期批次，供回调取消同批尚未执行的定时器。
    std::list<Timer *> expiredTimers_;
    // 标记正在执行的回调及其取消请求，回调返回后据此决定是否重排。
    Timer *callingTimer_{nullptr};
    bool callingTimerCancelled_{false};

    int timerfd_;
    std::unique_ptr<Channel> timerfdChannel_;

    int64_t getCurrentTick() const;
    void resetTimerfd();
    void addTimerInLoop(Timer *timer);
    void cascade(std::vector<std::list<Timer *>> &wheel, int slot, int unitTicks);
    void readTimerfd();
    struct timespec howMuchTimeFromNow(Timestamp when);
};
