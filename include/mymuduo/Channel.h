#pragma once
#include "EventLoop.h"
#include "Timestamp.h"
#include "noncopyable.h"
#include <functional>
#include <memory.h>
#include <memory>
class Channel : public noncopyable {
public:
    using EventCallback = std::function<void()>;
    using ReadEventCallback = std::function<void(Timestamp)>;
    Channel(EventLoop *Loop, int fd);
    ~Channel();

    void handleEvent(Timestamp receiveTime);

    void setReadCallback(ReadEventCallback cb) { readCallback_ = std::move(cb); }
    void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
    void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
    void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }

    void tie(const std::shared_ptr<void> &);

    int fd() const { return fd_; }
    int events() const { return events_; }
    void set_events(int revt) { revents_ = revt; }
    bool idNoneEvent() const { return events_ == KNoneEvent; }

    void remove();
    void update();

    void enableReading() {
        events_ |= KReadEvent;
        update();
    }
    void disenableReading() {
        events_ &= ~KReadEvent;
        update();
    }
    void enableWriting() {
        events_ |= KWriteEvent;
        update();
    }
    void disenableWriting() {
        events_ &= ~KWriteEvent;
        update();
    }
    void disableAll() { events_ = KNoneEvent; }

    bool isNoneEvent() const { return events_ == KNoneEvent; }
    bool isReading() const { return events_ & KReadEvent; }
    bool isWriting() const { return events_ & KWriteEvent; }

    int index() const { return index_; }
    void set_index(int idx) { index_ = idx; }

    EventLoop *ownerLoop() { return Loop_; }

private:
    void handleEventWithGuard(Timestamp receiveTime);

    static const int KNoneEvent;
    static const int KReadEvent;
    static const int KWriteEvent;
    EventLoop *Loop_;
    const int fd_;
    int events_;
    int revents_;
    int index_;

    std::weak_ptr<void> tie_;
    bool tied_;

    ReadEventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback closeCallback_;
    EventCallback errorCallback_;
};