#pragma once
#include "Callbacks.h"
#include "noncopyable.h"
#include "EventLoop.h"
#include "Acceptor.h"
#include "Inetaddress.h"
#include "TcpConnection.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include "EventLoopThreadPoll.h"

class TcpServer : public noncopyable {
public:
    using ThreadInitCallback = std::function<void(EventLoop *)>;
    enum class Option
    {
        KNoReusePort,
        KReusePort,
    };

    TcpServer(EventLoop *loop, const InetAddress &listenAddr, const std::string &nameArg,
              Option option = Option::KNoReusePort);
    ~TcpServer();

    void setThreadNum(int numThread);
    void setThreadInitCallback(const ThreadInitCallback &cb) { threadInitCallback_ = cb; }

    void setConnectionCallbck(const ConnectionCallback &cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback &cb) { messageCallback_ = cb; }
    void setWriteCompleteCallback(const WriteCompleteCallback &cb) { writeCompleteCallback_ = cb; }

    void start();
    // Asynchronously stop accepting new connections. Keep the server alive
    // until the base EventLoop has processed the queued stop operation.
    void stop();

private:
    void newConnection(int sockfd, const InetAddress &peerAddr);
    void removeConnection(const TcpConnectionPtr &conn);
    void removeConnrctionInLoop(const TcpConnectionPtr &conn);

    using ConnectionMap = std::unordered_map<std::string, TcpConnectionPtr>;

    EventLoop *loop_;

    const std::string ipPort_;
    std::string name_;

    std::unique_ptr<Acceptor> acceptor_;

    std::shared_ptr<EventloopThreadPoll> threadPoll_;

    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    WriteCompleteCallback writeCompleteCallback_;
    ThreadInitCallback threadInitCallback_;

    std::atomic_int32_t started_;
    std::atomic_bool stopping_;

    int nextConnId_;

    ConnectionMap connections_;
};
