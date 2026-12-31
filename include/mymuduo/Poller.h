#pragma once

#include "Timestamp.h"
#include "noncopyable.h"
#include <unordered_map>
#include <vector>

class Channel;
class EventLoop;
class Poller : public noncopyable {
public:
    using ChannelList = std::vector<Channel *>;
    Poller(EventLoop *Loop);
    virtual ~Poller() = default;
    virtual Timestamp poll(int timeoutMs, ChannelList *activeChannels) = 0;
    virtual void updateChannel(Channel *channel) = 0;
    virtual void removeChannel(Channel *channel) = 0;
    virtual bool hasChannel(Channel *channel) const;
    static Poller *newDefaultPoller(EventLoop *Loop);

protected:
    using ChannelMap = std::unordered_map<int, Channel *>;
    ChannelMap Channels_;

private:
    EventLoop *ownerLoop_;
};