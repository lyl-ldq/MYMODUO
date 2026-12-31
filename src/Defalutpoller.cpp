#include "EPollePoller.h"
#include "Poller.h"
#include <cstdlib>

Poller *Poller::newDefaultPoller(EventLoop *Loop) {
    if (getenv("MUDUO_USE_POLL"))
    {
        return nullptr;
    } else
    {
        return new EPollPoller(Loop);
    }
}