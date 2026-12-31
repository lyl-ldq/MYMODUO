# 阶段 A 基线记录

## 环境

- 日期：2026-12-30（Asia/Shanghai）
- 本机操作系统：Ubuntu 26.04 LTS，运行于 WSL2；GitHub Actions 配置使用 Ubuntu 24.04，尚未实测
- 内核：`6.18.33.1-microsoft-standard-WSL2`
- CPU：Intel(R) Core(TM) i7-14650HX
- 编译器：`g++-13 (Ubuntu 13.4.0-10ubuntu1.1) 13.4.0`
- CMake：`cmake version 4.2.3`
- 构建类型：Debug
- Git 仓库：已初始化；尚无 commit

## 构建命令与结果

```bash
cmake -S . -B build-stage-a-gcc13 \
  -DCMAKE_CXX_COMPILER=g++-13 \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build-stage-a-gcc13 --parallel 2
```

结果：成功构建共享库 `mymuduo` 和可执行目标 `testserver`、`testclient`。CMake 生成的目标编译 flags 包含 `-std=c++20`；编译器为 `/usr/bin/g++-13`。

## Echo 冒烟

服务端：

```bash
./build-stage-a-gcc13/testserver
```

客户端（另一个终端）：

```bash
./build-stage-a-gcc13/testclient
```

输入 `stage-a-echo-check`，确认客户端收到 `收到响应: stage-a-echo-check`，再输入 `quit`。实际自动化冒烟中，客户端以退出码 0 结束，服务端记录了连接建立与断开。由于服务端示例没有已验证的优雅退出接口，本次通过 SIGINT 停止服务端；**服务端正常退出/优雅停机未验证**。

## TCP Echo 探索性性能采样

- 日期：2026-12-30（Asia/Shanghai）；Ubuntu 26.04 WSL2 loopback，GCC 13.4.0，Release 构建。
- 工具：`bench/tcp_echo_bench.py`；单连接顺序 request/response，100 条 warmup，1000 条 1024-byte 消息，每条都校验 echo 内容，重复 5 轮。
- 命令（先启动 `build-stage2-gcc13-release/testserver`，服务端监听 8888）：
  ```bash
  python3 bench/tcp_echo_bench.py --messages 1000 --size 1024 --warmup 100
  ```
- 5 轮观察结果：round-trips/s `24603.83`–`27755.62`（中位数 `26575.92`）；echoed MiB/s `48.054`–`54.210`；P50 `0.0328`–`0.0342 ms`；P99 `0.0931`–`0.1155 ms`。
- 限制：这是本机单连接、短时 loopback 探索样本，不是并发/压力基准，也不能与未在同条件下采集的数据比较。未采 CPU、内存、错误率；不得据此声称性能提升或建立通用吞吐门槛。`wrk` 不直接适用于当前 TCP Echo。
