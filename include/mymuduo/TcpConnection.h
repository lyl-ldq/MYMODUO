#pragma once
#include "Buffer.h"
#include "Timestamp.h"
#include "noncopyable.h"
#include <atomic>
#include <memory>
#include <string>
#include "Inetaddress.h"
#include "Callbacks.h"

class EventLoop;
class Channel;
class Socket;

class TcpConnection : public noncopyable, public std::enable_shared_from_this<TcpConnection> {
public:
    TcpConnection(EventLoop *loop, const std::string &name, int scokfd, const InetAddress &localAddr,
                  const InetAddress &peerAddr);
    ~TcpConnection();

    EventLoop *getLoop() const { return loop_; }
    const std::string &name() const { return name_; }
    const InetAddress &localAddr() const { return localAddr_; }
    const InetAddress &peerAddr() const { return peerAddr_; }

    void shutdown();

    void forceClose();
    void forceCloseWithDelay(double seconds);

    bool connected() { return state_ == StateE::KConnected; }

    void setConnectionCallback(const ConnectionCallback &cb) { connectionCallback_ = cb; }
    void setMassageCallback(const MessageCallback &cb) { messageCallback_ = cb; }
    void setWriteCompleteCallback(const WriteCompleteCallback &cb) { writeCompleteCallback_ = cb; }
    void setHightWaterMarkCallback(const HightWaterMarkCallback &cb) { hightWaterMarkCallback_ = cb; }
    void setCloseCallback(const CloseCallback &cb) { closeCallback_ = cb; }

    void connectEstablished();
    void connectDestroryed();
    void send(const std::string &buf);

private:
    enum class StateE
    {
        KDisconnected,
        KConnecting,
        KConnected,
        KDisconnecting
    };

    void forceCloseInLoop();

    void setState(StateE state) { state_ = state; }

    void handleRead(Timestamp receiveTime);
    void handleWrite();
    void handleClose();
    void handleError();

    void sendInLoop(const void *massage, size_t len);

    void shutdownInLoop();

    EventLoop *loop_;
    const std::string name_;
    std::atomic<StateE> state_;
    bool reading_;

    std::unique_ptr<Socket> socket_;
    std::unique_ptr<Channel> channel_;
    const InetAddress localAddr_;
    const InetAddress peerAddr_;

    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    WriteCompleteCallback writeCompleteCallback_;
    HightWaterMarkCallback hightWaterMarkCallback_;
    CloseCallback closeCallback_;

    size_t highWaterMark_;

    Buffer inputbuffer_;
    Buffer outputbuffer_;
};