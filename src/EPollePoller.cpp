#include "EPollePoller.h"
#include "Channel.h"
#include "Logger.h"
#include "Poller.h"
#include "Timestamp.h"
#include <bits/types/error_t.h>
#include <cerrno>
#include <cstring>
#include <sys/epoll.h>

const int KNew = -1;
const int KAdded = 1;
const int KDeleted = 2;

EPollPoller::EPollPoller(EventLoop *Loop)
    : Poller(Loop), epollfd_(epoll_create1(EPOLL_CLOEXEC)), events_(KInitEventListSize) {
    if (epollfd_ < 0)
    {
        LOG_FATAL("epoll creat error:%d\n", errno);
    }
}
EPollPoller::~EPollPoller() {
    close(epollfd_);
}

Timestamp EPollPoller::poll(int timeoutMs, ChannelList *activeChannels) {
    LOG_INFO("func=%s => fd tatol count:%lu\n", __FUNCTION__, Channels_.size());
    int num_events = epoll_wait(epollfd_, &*events_.begin(), events_.size(), static_cast<int>(timeoutMs));
    int saveErrot = errno;
    Timestamp now(Timestamp::now());
    if (num_events > 0)
    {
        LOG_INFO("%d events happened\n", num_events);
        fillActiveChannels(num_events, activeChannels);
        if (num_events == events_.size())
        {
            events_.resize(events_.size() * 2);
        }
    } else if (num_events == 0)
    {
        LOG_DEBUG("%s timeout\n", __FUNCTION__);

    } else
    {
        errno = saveErrot;
        LOG_ERROR("EPollPoller::poll() err!");
    }
    return now;
};
void EPollPoller::updateChannel(Channel *channel) {
    const int index = channel->index();
    LOG_INFO("func=%s =>fd=%d event=%d index=%d\n", __FUNCTION__, channel->fd(), channel->events(), channel->index());
    if (index == KNew || index == KDeleted)
    {
        if (index == KNew)
        {
            int fd = channel->fd();
            Channels_[fd] = channel;
        }
        channel->set_index(KAdded);
        update(EPOLL_CTL_ADD, channel);
    } else
    {
        if (channel->idNoneEvent())
        {
            update(EPOLL_CTL_DEL, channel);
            channel->set_index(KDeleted);
        } else
        {
            update(EPOLL_CTL_MOD, channel);
        }
    }
}
void EPollPoller::removeChannel(Channel *channel) {
    int fd = channel->fd();
    Channels_.erase(fd);

    LOG_INFO("func=%s =>fd=&%d\n", __FUNCTION__, channel->fd());

    int index = channel->index();
    if (index == KAdded)
    {
        update(EPOLL_CTL_DEL, channel);
    }
    channel->set_index(KNew);
}

void EPollPoller::fillActiveChannels(int numEvents, ChannelList *activeChannels) const {
    for (int i = 0; i < numEvents; i++)
    {
        Channel *channel = static_cast<Channel *>(events_[i].data.ptr);
        channel->set_events(events_[i].events);
        activeChannels->push_back(channel);
    }
}
void EPollPoller::update(int operation, Channel *channel) {
    epoll_event event;
    memset(&event, 0, sizeof(event));
    int fd = channel->fd();
    event.data.ptr = channel;
    // event.data.fd=fd;
    event.events = channel->events();
    if (epoll_ctl(epollfd_, operation, fd, &event) < 0)
    {
        if (operation == EPOLL_CTL_DEL)
        {
            LOG_ERROR("epoll_ctl del error:%d\n", errno);
        } else
        {
            LOG_FATAL("epoll_ctl add/mod error:%d\n", errno);
        }
    }
}