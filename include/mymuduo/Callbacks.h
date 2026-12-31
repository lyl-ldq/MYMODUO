#pragma once

#include <cstddef>
#include <functional>
#include <memory>

class Buffer;
class TcpConnection;
class Timestamp;

using TimerCallback = std::function<void()>;
using TcpConnectionPtr = std::shared_ptr<TcpConnection>;
using ConnectionCallback = std::function<void(const TcpConnectionPtr &)>;
using CloseCallback = std::function<void(const TcpConnectionPtr &)>;
using WriteCompleteCallback = std::function<void(const TcpConnectionPtr &)>;

using MessageCallback = std::function<void(const TcpConnectionPtr &, Buffer *, Timestamp)>;

using HightWaterMarkCallback = std::function<void(const TcpConnectionPtr &, std::size_t)>;