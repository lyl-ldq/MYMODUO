#include "EventLoop.h"
#include "Callbacks.h"
#include "Channel.h"
#include "CurrentThread.h"
#include "Logger.h"
#include "Poller.h"
#include "TimerQueueInterface.h"
#include "Timestamp.h"
#include <cstdint>
#include <memory>
#include <mutex>
#include <sys/eventfd.h>
#include <memory.h>
#include <unistd.h>
#include <utility>
#include <vector>

// c++11 thread_local;
__thread EventLoop *t_loopInThisThread = nullptr;

const int kPollerTimes = 10000l;

int createEventfd() {
    int evtfd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (evtfd < 0)
    {
        LOG_FATAL("eventfd error:%d\n", errno);
    }
    return evtfd;
}

EventLoop::EventLoop()
    : looping_(false),
      quit_(false),
      callingPendindFunctions_(false),
      threadId_(CurrentThread::Tid()),
      poller_(Poller::newDefaultPoller(this)),
      timerQueue_(TimerQueueInterface::create(this)),
      wakeupfd_(createEventfd()),
      wakeupChannel_(new Channel(this, wakeupfd_)),
      currentActiveChannel_(nullptr) {
    LOG_DEBUG("EventLoop created %p in thread %d \n", this, threadId_);
    if (t_loopInThisThread)
    {
        LOG_FATAL("Anther EventLoop %p exists in this thread %d\n", t_loopInThisThread, threadId_);
    } else
    {
        t_loopInThisThread = this;
    }

    wakeupChannel_->setReadCallback(std::bind(&EventLoop::handelRead, this));

    wakeupChannel_->enableReading();
}
EventLoop::~EventLoop() {
    wakeupChannel_->disableAll();
    wakeupChannel_->remove();
    close(wakeupfd_);
    t_loopInThisThread = nullptr;
}

void EventLoop::handelRead() {
    uint64_t one = 1;
    ssize_t n = read(wakeupfd_, &one, sizeof(one));
    if (n != sizeof(one))
    {
        LOG_ERROR("EventLoop::handleread() reads %lu bytes instead of 8", n);
    }
}

void EventLoop::loop() {
    quit_ = false;
    looping_ = true;
    LOG_INFO("EventLoop %p start looping\n", this);
    while (!quit_)
    {
        activeChannels_.clear();
        pollerRturnTime_ = poller_->poll(kPollerTimes, &activeChannels_);
        for (Channel *channel : activeChannels_)
        {
            channel->handleEvent(pollerRturnTime_);
        }
        dopendingFunctors();
    }
    LOG_INFO("EventLoop %p stop looping\n", this);
    looping_ = false;
}

void EventLoop::quit() {
    quit_ = true;
    if (!isInLoopThread())
    {
        wakeup();
    }
}

void EventLoop::runInLoop(functor cb) {
    if (isInLoopThread())
    {
        cb();
    } else
    {
        queueInLoop(cb);
    }
}

void EventLoop::queueInLoop(functor cb) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pendingFunctors_.push_back(cb);
    }
    if (!isInLoopThread() || callingPendindFunctions_)
    {
        wakeup();
    }
}

TimerId EventLoop::runAt(Timestamp time, TimerCallback cb) {
    return timerQueue_->addTimer(cb, time, 0.0);
}

TimerId EventLoop::runAfter(double delay, TimerCallback cb) {
    Timestamp time(addTime(Timestamp::now(), delay));
    return runAt(time, std::move(cb));
}

TimerId EventLoop::runEvery(double interval, TimerCallback cb) {
    Timestamp time(addTime(Timestamp::now(), interval));
    return timerQueue_->addTimer(std::move(cb), time, interval);
}

void EventLoop::cancle(TimerId timerId) {
    return timerQueue_->cancel(timerId);
}

void EventLoop::wakeup() {
    uint64_t one = 1;
    ssize_t n = write(wakeupfd_, &one, sizeof(one));
    if (n != sizeof(one))
    {
        LOG_ERROR("EvevntLoop::wakeup() writes %lu bytes insted of 8\n", n);
    }
}
void EventLoop::updateChannel(Channel *channel) {
    poller_->updateChannel(channel);
}
void EventLoop::removeChannel(Channel *channel) {
    poller_->removeChannel(channel);
}
bool EventLoop::hasChannel(Channel *channel) {
    return poller_->hasChannel(channel);
}

void EventLoop::dopendingFunctors() {
    std::vector<functor> functors;
    callingPendindFunctions_ = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }
    for (const functor &func : functors)
    {
        func();
    }
    callingPendindFunctions_ = false;
}