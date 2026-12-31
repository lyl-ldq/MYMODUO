#pragma once

#include "Channel.h"
#include "EventLoop.h"
#include "Poller.h"
#include <sys/epoll.h>
#include <vector>

class EPollPoller : public Poller {
public:
    EPollPoller(EventLoop *Loop);
    ~EPollPoller() override;

    Timestamp poll(int timeoutMs, ChannelList *activeChannels) override;
    void updateChannel(Channel *channel) override;
    void removeChannel(Channel *channel) override;

private:
    using EVentList = std::vector<epoll_event>;
    static const int KInitEventListSize = 16;
    void fillActiveChannels(int numEvents, ChannelList *activeChannels) const;
    void update(int operation, Channel *channel);
    int epollfd_;
    EVentList events_;
};