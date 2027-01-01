#include "WheelTimerQueue.h"
#include "Callbacks.h"
#include "EventLoop.h"
#include "Timer.h"
#include "TimerId.h"
#include "Logger.h"
#include "Timestamp.h"
#include <cstddef>
#include <cstdint>
#include <sys/time.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <string.h>
#include <vector>

namespace {
int createTimerfd() {
    int timerfd = ::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timerfd < 0)
    {
        LOG_FATAL("Failed in timerfd_create");
    }
    return timerfd;
}
} // namespace

WheelTimerQueue::WheelTimerQueue(EventLoop *loop, TickClock tickClock)
    : loop_(loop),
      firstLevel_(kFirstLevelSize),
      secondLevel_(kSecondLevelSize),
      thirdLevel_(kThirdLevelSize),
      tickClock_(std::move(tickClock)),
      currentTick_(getCurrentTick()),
      timerfd_(createTimerfd()),
      timerfdChannel_(new Channel(loop, timerfd_)) {
    timerfdChannel_->setReadCallback(std::bind(&WheelTimerQueue::handleRead, this));
    timerfdChannel_->enableReading();
    resetTimerfd();
}

WheelTimerQueue::~WheelTimerQueue() {
    ::close(timerfd_);
    for (auto &bucket : firstLevel_)
        for (auto timer : bucket)
            delete timer;
    for (auto &bucket : secondLevel_)
        for (auto timer : bucket)
            delete timer;
    for (auto &bucket : thirdLevel_)
        for (auto timer : bucket)
            delete timer;
}

int64_t WheelTimerQueue::getCurrentTick() const {
    // 优先使用注入时钟；未注入时按系统时间换算为毫秒 tick。
    if (tickClock_)
    {
        return tickClock_();
    }
    return Timestamp::now().microSecondsSinceEpoch() / 1000;
}

struct timespec WheelTimerQueue::howMuchTimeFromNow(Timestamp when) {
    int64_t us = when.microSecondsSinceEpoch() - Timestamp::now().microSecondsSinceEpoch();
    if (us < 100) // 最小 100us，避免时间太短出问题
        us = 100;
    struct timespec ts;
    ts.tv_sec = static_cast<time_t>(us / Timestamp::kMicroSecondsPerSecond);
    ts.tv_nsec = static_cast<long>((us % Timestamp::kMicroSecondsPerSecond) * 1000);
    return ts;
}

void WheelTimerQueue::resetTimerfd() {
    Timestamp next = addTime(Timestamp::now(), kTickMs / 1000.0);
    struct itimerspec newVal;
    newVal.it_value = howMuchTimeFromNow(next);
    newVal.it_interval = {0, 0};
    if (::timerfd_settime(timerfd_, 0, &newVal, NULL) < 0)
    {
        LOG_ERROR("timerfd_settime");
    }
}

void WheelTimerQueue::readTimerfd() {
    uint64_t howmany;
    ssize_t n = ::read(timerfd_, &howmany, sizeof(howmany));
    if (n != sizeof(howmany))
    {
        LOG_ERROR("readTimerfd reads %ld bytes instead of 8", n);
    }
}

TimerId WheelTimerQueue::addTimer(TimerCallback cb, Timestamp when, double interval) {
    Timer *timer = new Timer(std::move(cb), when, interval);
    loop_->runInLoop(std::bind(&WheelTimerQueue::addTimerInLoop, this, timer));
    return TimerId(timer, timer->sequence());
}

void WheelTimerQueue::addTimerInLoop(Timer *timer) {
    int64_t expirTicks = timer->expiration().microSecondsSinceEpoch() / 1000;
    // 按时间轮逻辑游标计算槽位；若改用外部时间计算延迟，追赶过程可能提前取走仍未到期定时器所在的槽位。
    int64_t delay = expirTicks - currentTick_;
    if (delay < 0)
    {
        delay = 0;
    }
    if (delay < kFirstLevelSize)
    {
        int solt = static_cast<int>((currentTick_ + delay) % kFirstLevelSize);
        firstLevel_[solt].push_back(timer);
        timerLocation_[timer] = {timer->sequence(), 1, solt, --firstLevel_[solt].end()};
    } else if (delay < kSecondLevelSize * kFirstLevelSize)
    {
        int64_t sec = delay / kFirstLevelSize;
        int solt = static_cast<int>((currentTick_ / kFirstLevelSize + sec) % kSecondLevelSize);
        secondLevel_[solt].push_back(timer);
        timerLocation_[timer] = {timer->sequence(), 2, solt, --secondLevel_[solt].end()};
    } else if (delay < kThirdLevelSize * kSecondLevelSize * kFirstLevelSize)
    {
        int64_t min = delay / (kFirstLevelSize * kSecondLevelSize);
        int slot = static_cast<int>((currentTick_ / (kFirstLevelSize * kSecondLevelSize) + min) % kThirdLevelSize);
        thirdLevel_[slot].push_back(timer);
        timerLocation_[timer] = {timer->sequence(), 3, slot, --thirdLevel_[slot].end()};

    } else
    {
        int slot = static_cast<int>((currentTick_ / (kFirstLevelSize * kSecondLevelSize) + kThirdLevelSize - 1) %
                                    kThirdLevelSize);
        thirdLevel_[slot].push_back(timer);
        timerLocation_[timer] = {timer->sequence(), 3, slot, --thirdLevel_[slot].end()};
    }
    resetTimerfd();
}

void WheelTimerQueue::cancel(TimerId timerId) {
    loop_->runInLoop([this, timerId] {
        Timer *timer = timerId.timer_;
        auto it = timerLocation_.find(timer);
        // 指针映射存在且序列号一致时才可操作，防止旧句柄影响复用同一地址的新定时器。
        if (it != timerLocation_.end() && it->second.sequence == timerId.sequence_)
        {
            const auto &loc = it->second;
            // 根据层级 + 槽位 + 迭代器，直接删除节点 O(1)
            switch (loc.level)
            {
            case 0:
                // level 0 表示定时器已从时间轮移入当前到期批次。
                expiredTimers_.erase(loc.it);
                break;
            case 1:
                firstLevel_[loc.slot].erase(loc.it);
                break;
            case 2:
                secondLevel_[loc.slot].erase(loc.it);
                break;
            case 3:
                thirdLevel_[loc.slot].erase(loc.it);
                break;
            }
            timerLocation_.erase(it); // 从哈希表删除映射
            delete timer;             // 释放定时器对象
        } else if (timer == callingTimer_ && callingTimer_ != nullptr &&
                   callingTimer_->sequence() == timerId.sequence_) {
            // 当前回调不能中断；记录取消请求，回调返回后不再重排。
            callingTimerCancelled_ = true;
        }
    });
}

void WheelTimerQueue::handleRead() {
    readTimerfd();

    int64_t nowTicks = getCurrentTick();

    while (currentTick_ < nowTicks)
    {
        // 在消费当前一级槽位前先级联上层槽位，确保边界 tick 上新下移的定时器能及时处理。
        if (currentTick_ % (kFirstLevelSize * kSecondLevelSize) == 0)
        {
            int thirdSlot = static_cast<int>((currentTick_ / (kFirstLevelSize * kSecondLevelSize)) % kThirdLevelSize);
            cascade(thirdLevel_, thirdSlot, kFirstLevelSize * kSecondLevelSize);
        }
        if (currentTick_ % kFirstLevelSize == 0)
        {
            int secondSlot = static_cast<int>((currentTick_ / kFirstLevelSize) % kSecondLevelSize);
            cascade(secondLevel_, secondSlot, kFirstLevelSize);
        }

        int slot = static_cast<int>(currentTick_ % kFirstLevelSize);
        auto &bucket = firstLevel_[slot];

        // 先分离到期批次，回调中取消同批后续项时可通过保存的迭代器直接删除。
        while (!bucket.empty() || !expiredTimers_.empty())
        {
            if (expiredTimers_.empty())
            {
                expiredTimers_.splice(expiredTimers_.end(), bucket);
                for (auto it = expiredTimers_.begin(); it != expiredTimers_.end(); ++it)
                {
                    timerLocation_[*it] = {(*it)->sequence(), 0, 0, it};
                }
            }

            auto it = expiredTimers_.begin();
            Timer *timer = *it;
            expiredTimers_.erase(it);
            timerLocation_.erase(timer);
            callingTimer_ = timer;
            callingTimerCancelled_ = false;
            timer->run();
            const bool cancelled = callingTimerCancelled_;
            callingTimer_ = nullptr;

            if (timer->repeat() && !cancelled)
            {
                timer->restart(Timestamp::now());
                addTimerInLoop(timer);
            } else
            {
                delete timer;
            }
        }

        // 时间前进 1ms
        ++currentTick_;
    }
    resetTimerfd();
}

void WheelTimerQueue::cascade(std::vector<std::list<Timer *>> &whell, int slot, int uniTicks) {
    auto &bucket = whell[slot];
    for (Timer *timer : bucket)
    {
        int64_t expireTicks = timer->expiration().microSecondsSinceEpoch() / 1000;
        int64_t remain = expireTicks - currentTick_;
        if (remain < 0)
        {
            addTimerInLoop(timer);
        } else if (remain < kFirstLevelSize)
        {
            int newSlot = static_cast<int>((currentTick_ + remain) % kFirstLevelSize);
            firstLevel_[newSlot].push_back(timer);
            timerLocation_[timer] = {timer->sequence(), 1, newSlot, --firstLevel_[newSlot].end()};
        } else if (remain < kFirstLevelSize * kSecondLevelSize)
        {
            int64_t sec = remain / kFirstLevelSize;
            int newSlot = static_cast<int>((currentTick_ / kFirstLevelSize + sec) % kSecondLevelSize);
            secondLevel_[newSlot].push_back(timer);
            timerLocation_[timer] = {timer->sequence(), 2, newSlot, --secondLevel_[newSlot].end()};
        } else
        {
            int64_t min = remain / (kFirstLevelSize * kSecondLevelSize);
            int newSlot =
                static_cast<int>((currentTick_ / (kFirstLevelSize * kSecondLevelSize) + min) % kThirdLevelSize);
            thirdLevel_[newSlot].push_back(timer);
            timerLocation_[timer] = {timer->sequence(), 3, newSlot, --thirdLevel_[newSlot].end()};
        }
    }
    bucket.clear();
}
