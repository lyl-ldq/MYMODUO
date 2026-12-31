#pragma once
#include "EventLoop.h"
#include "Socket.h"
#include "noncopyable.h"
#include <functional>
#include <utility>
#include "Channel.h"
class EventLoop;
class InetAddress;

class Acceptor : public noncopyable {
public:
    using NewConnectionCallback = std::function<void(int Socket, const InetAddress &)>;
    Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport);
    ~Acceptor();
    void setNewConnectionCallback(const NewConnectionCallback &cb) { newConnectionCallback_ = std::move(cb); }

    bool listenning() { return listenning_; }
    void listen();

private:
    void handleRead();

    EventLoop *loop_;

    Socket acceptSocket_;
    Channel acceptchannel_;
    NewConnectionCallback newConnectionCallback_;
    bool listenning_;
};