# 阶段二交接：网络层正确性测试

> 本文供新的 AI 会话接手使用。只记录当前已提供并验证的项目进展；“建议”不代表已实现或已验证。

## 1. 第一阶段已完成

### 目录与构建整理

- 库实现整理到 `src/`，公共头文件整理到 `include/mymuduo/`。
- 现有示例仍位于 `example/`。
- 新增 `bench/baseline.md` 记录构建及冒烟环境和结果；性能部分明确写为尚未测量。
- 新增 `.github/workflows/ci.yml`，配置 Ubuntu 24.04 runner、尝试安装 GCC 13，并构建库与 Echo 示例；本机环境为 Ubuntu 26.04 WSL2。
- 更新根目录 `CMakeLists.txt`：显式列出库源文件、要求 C++20、保留 `mymuduo` 共享库目标，并新增 `testserver` 和 `testclient` CMake 可执行目标。使用 `Threads::Threads`。
- 更新 `example/Makefile` 适配新头文件目录；更新 `autobuild.sh` 适配新结构，并避免清空已有构建目录。
- `Timestamp` 已移除 Boost operators 依赖；`Timer.h` 改用标准 `<atomic>`。
- 阶段一没有新增 GoogleTest/CTest 测试目标。

### 实际验证结果

- 本机工具信息：Ubuntu 26.04 LTS（WSL2），kernel `6.18.33.1-microsoft-standard-WSL2`；GCC 13.4.0；CMake 4.2.3。
- 使用独立构建目录 `build-stage-a-gcc13` 配置和构建成功：
  ```bash
  cmake -S . -B build-stage-a-gcc13 \
    -DCMAKE_CXX_COMPILER=g++-13 \
    -DCMAKE_BUILD_TYPE=Debug
  cmake --build build-stage-a-gcc13 --parallel 2
  ```
- 构建产物包含共享库 `mymuduo`、示例 `testserver` 和 `testclient`。生成 flags 确认含 `-std=c++20`，使用 `/usr/bin/g++-13`。
- 执行 `g++-13 -std=c++20 -Iinclude -H -fsyntax-only example/testserver.cpp`，确认 Echo 示例解析到仓库的 `include/mymuduo/` 头文件。
- `make -B -C example` 和 `bash -n autobuild.sh` 均成功。
- Echo 冒烟：客户端成功连接、收到 `收到响应: stage-a-echo-check`，输入 `quit` 后以退出码 0 结束；服务端日志记录连接建立和断开。
- 服务端本次由 SIGINT 停止；服务端优雅停机/正常退出尚未验证。
- 原有构建目录未被清空；GCC 13 验证使用独立目录。

## 2. 当前未完成或未验证（截至 2026-12-30）

- GitHub Actions workflow 尚未实际运行；本地没有配置 Git remote，也没有 GitHub Actions 运行凭据。
- 本机有 EventLoop、定时器和 TCP Echo 基础用例；并发生产者压力、EventLoop 退出期间投递、TCP 错误/服务关闭路径及 timer 临近到期取消仍未覆盖。
- 已执行单连接本机 TCP Echo 性能探测，但这不是并发/压力基准；CPU、内存、错误率和可比对基线未测。
- Echo 服务端没有公开的 stop 接口；SIGINT 冒烟不是优雅停机验证。
- 项目 Git 仓库已初始化，但尚无 commit。
- 协程行为未实现或验证。

## 3. 阶段二目标与建议顺序

阶段二目标：在增加 C++20 协程之前，为现有 Reactor/EventLoop、TCP 连接和定时器建立可重复的自动化正确性测试。不要把协程调度骨架作为第一项工作。

### 任务 1：接入 GoogleTest 与 CTest

- 先检查当前 `CMakeLists.txt` 和 CI workflow 的实际内容，再做最小修改。
- 仅在测试/构建阶段引入 GoogleTest；核心网络库继续不依赖第三方运行库。
- 新增测试目标和 `add_test` 注册；CI 增加 CTest 执行步骤。
- 不能在测试文件/目标尚未落地前宣称测试通过。

### 任务 2：测试 EventLoop

建议覆盖：同线程和跨线程任务投递、执行次数、执行线程归属，以及现有退出行为。对退出时任务如何处理，应先从当前实现确认语义，不要预设规则。

### 任务 3：测试 TCP 与 Echo

建议覆盖：本机连接、文本回显、对端断开和服务端关闭相关路径。优先使用仓库现有 Echo 示例和公开行为；不要假定现有代码已经提供优雅停机接口。

### 任务 4：测试定时器

建议覆盖：一次性触发、重复触发、取消和临近到期取消。如果 legacy timer 与 wheel timer 均保留，应先从实现确认它们的可观察语义，再分别验证；不要预设二者精度或并发语义相同。

### 任务 5：ASan + UBSan 与 CI

按用户已确认的方向，在可用的 GCC 13/Ubuntu 环境中为测试构建配置 ASan + UBSan；先在本机验证，再由 GitHub Actions 实际运行。报告应区分“workflow 文件已创建”和“远端 CI 已通过”。

完成上述基础测试、修复发现的问题后，才进入协程调度骨架阶段。

## 4. 后续建议

1. 给仓库配置远端并运行 GitHub Actions，确认 Ubuntu 24.04/GCC 13 安装、普通测试和 ASan+UBSan job 的真实结果。
2. 继续覆盖多生产者投递、退出期投递/关闭语义、TCP 错误和 timer 临近到期取消；先确认接口/实现语义，不预设行为。
3. 如需验证服务端优雅停机，先设计并实现显式 stop 生命周期（当前 `TcpServer` 没有公开 stop API），再写关闭路径测试。
4. 若要形成性能基线，增加并发负载、明确运行时长/连接数/错误率采集，并在可比构建与环境下重复测量；当前结果仅是单连接探索样本。

## 5. 项目约束与注意事项

- 本机目标环境为 Ubuntu 26.04 WSL2、GCC 13、C++20；CI 配置使用 Ubuntu 24.04 runner，尚未实测。
- 核心网络层不引入第三方运行时依赖；GoogleTest 仅用于测试/构建阶段。
- 先保证现有回调式路径和 Echo 示例继续可用，不重写整个网络库。
- 当前只有单连接探索性性能样本；不得据此宣称性能收益或设置绝对吞吐门槛。
- 所有测试结论需注明具体命令、环境和实际结果。未运行、未覆盖或因环境受阻的项目明确写为未验证。

## 6. 阶段二进展（2026-12-30）

### 已实现

- 根 `CMakeLists.txt` 接入 CTest；在 `BUILD_TESTING` 开启时查找 GoogleTest，构建 `event_loop_test` 并通过 `gtest_discover_tests` 注册，单测试超时 10 秒。
- 新增 `tests/EventLoopTest.cpp`：在专用线程创建并运行 EventLoop，从测试线程跨线程投递回调，验证回调运行于 loop 线程；回调内再调用 `runInLoop`，检查同步执行及总执行次数为 2。
- `.github/workflows/ci.yml` 增加 `libgtest-dev`、普通 CTest，以及独立 ASan+UBSan 配置/构建/CTest 步骤。
- 新增 `bench/tcp_echo_bench.py`：可配置消息数、payload 大小和 warmup，报告单连接 round-trip rate、回显流量和 P50/P99 延迟。
- 修复 `WheelTimerQueue` 一级轮容量初始化；修复当前执行中的重复 timer 被取消后仍重新入轮的问题。

### 本机验证

- 用 `/usr/src/googletest` 中的本机源码以 GCC 13 构建并安装 GoogleTest 1.17.0 到独立 build prefix，避开系统预编译 GoogleTest 与 GCC 13 的运行库不兼容；随后 GCC 13 Debug 与 ASan+UBSan 测试各 4/4 通过。另有系统 `g++` 15.2.0 下的测试记录。
- GCC 13 Release 构建全部 4 项测试通过；默认 legacy timer 和 `MUDUO_TIMER_TYPE=wheel` 两种后端均以 CTest `--repeat until-fail:5` 连续通过。
- ASan+UBSan 下，legacy 和 wheel 两种后端各运行 4 项测试，均 4/4 通过。
- 测试覆盖：跨线程投递/loop 线程归属/嵌套 runInLoop；同线程立即执行；一次性 timer、重复 timer 回调内取消、到期前取消；本机 TCP Echo 与对端断开。
- GCC 13 普通构建/测试命令（prefix 指向本机 GCC 13 构建的 GoogleTest）：
  ```bash
  cmake -S . -B build-stage2-gcc13-local -DCMAKE_CXX_COMPILER=g++-13 -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH="$PWD/build-gtest13-prefix"
  cmake --build build-stage2-gcc13-local --parallel 2
  ctest --test-dir build-stage2-gcc13-local --output-on-failure
  MUDUO_TIMER_TYPE=wheel ctest --test-dir build-stage2-gcc13-local --output-on-failure
  ```
- GCC 13 ASan+UBSan 命令：
  ```bash
  cmake -S . -B build-stage2-gcc13-sanitized -DCMAKE_CXX_COMPILER=g++-13 -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH="$PWD/build-gtest13-prefix" -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_SHARED_LINKER_FLAGS='-fsanitize=address,undefined' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
  cmake --build build-stage2-gcc13-sanitized --parallel 2
  ctest --test-dir build-stage2-gcc13-sanitized --output-on-failure
  MUDUO_TIMER_TYPE=wheel ctest --test-dir build-stage2-gcc13-sanitized --output-on-failure
  ```
- 关键发现：wheel timer 初测触发 ASan 越界（一级轮按 10 而非 1024 槽分配）；修复后取消回调内重复 timer 测试显示计数 5 而非 3，随后修复执行中 timer 取消标记。修复后上述两种 timer backend 的测试均通过。
- CI YAML 已用本机 PyYAML 成功解析；这不等同于 GitHub Actions 已运行。
- 性能探测：GCC 13 Release 构建、Ubuntu 26.04 WSL2 loopback；单连接、100 warmup、1000 条 1024-byte 消息、5 轮。round-trips/s 范围 24,604–27,756（中位数 26,576）；回显流量 MiB/s 范围 48.054–54.210；P50 范围 0.0328–0.0342 ms、P99 范围 0.0931–0.1155 ms。该结果仅为本机单连接探索样本，不是并发性能基线；没有 CPU/内存/错误率采样。
- `TcpServerTest.echoesPayloadAndHandlesPeerDisconnect` 验证同一测试进程在 loop 线程按对端断开触发 `EventLoop::quit()` 后退出；它不验证 `testserver` 的 SIGINT 或显式 server stop 优雅停机。`TcpServer` 当前没有公开 stop API。
- 工作区未配置 Git remote；当前无法触发真实 GitHub Actions。Ubuntu 24.04 CI 仍未验证。
- 已知 GCC 13/GTest 的本地链接问题已用本地 GoogleTest 源码以同一 GCC 13 编译解决，不再是当前阻塞。
- 本机性能探测用法：先启动 `testserver`（端口 8888），再运行：
  ```bash
  python3 bench/tcp_echo_bench.py --messages 1000 --size 1024 --warmup 100
  ```
- 当前测试不覆盖多生产者压力、退出期间队列语义、TCP 错误/关闭服务路径或协程。
- GitHub Actions workflow 尚未真实运行。不得宣称“CI 已验证通过”。
