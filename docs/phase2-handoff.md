# 阶段二交接：网络层正确性测试

> 本文供新的 AI 会话接手使用。只记录当前已提供并验证的项目进展；“建议”不代表已实现或已验证。

## 1. 第一阶段已完成

### 目录与构建整理

- 库实现整理到 `src/`，公共头文件整理到 `include/mymuduo/`。
- 现有示例仍位于 `example/`。
- 新增 `bench/baseline.md` 记录构建及冒烟环境和结果；性能部分明确写为尚未测量。
- 新增 `.github/workflows/ci.yml`，配置 Ubuntu 26.04 runner、安装 GCC 13，并构建库与 Echo 示例；本机环境为 Ubuntu 26.04 WSL2。workflow 已补充默认/wheel 与 Sanitizer 双后端测试步骤；远端尚未运行。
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

## 2. 当前未完成或未验证（截至 2026-12-31）

- GitHub Actions workflow 尚未实际运行；仅有本机等价构建与测试结果。
- 并发生产者压力、EventLoop 退出期间投递、TCP 错误处理、连接排空/关闭语义和多线程服务端关闭尚未覆盖。
- 本机 TCP Echo 仅做单连接短时探索性采样；CPU、内存、独立错误率和可比对性能基线未测。
- `TcpServer::stop()` 是异步最小 stop：停止 accept 新连接，不排空或关闭已建立连接；服务对象需要活到 base loop 处理排队的 stop 回调。
- Git 当前在 `main`，本地基线 commit 为 `3908dd6`；`origin` 已配置，但未 push。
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

覆盖本机连接、文本回显、对端断开和服务端关闭相关路径。当前已有跨线程可调用的最小 `TcpServer::stop()` 测试；它只停止 accept，不排空或关闭已有连接。

### 任务 4：测试定时器

建议覆盖：一次性触发、重复触发、取消和临近到期取消。如果 legacy timer 与 wheel timer 均保留，应先从实现确认它们的可观察语义，再分别验证；不要预设二者精度或并发语义相同。

### 任务 5：ASan + UBSan 与 CI

按用户已确认的方向，在可用的 GCC 13/Ubuntu 环境中为测试构建配置 ASan + UBSan；先在本机验证，再由 GitHub Actions 实际运行。报告应区分“workflow 文件已创建”和“远端 CI 已通过”。

完成上述基础测试、修复发现的问题后，才进入协程调度骨架阶段。

## 4. 后续建议

1. 用户手动 push 后，检查 GitHub Actions Ubuntu 26.04/GCC 13 工作流的真实运行结果；本机等价测试不能代替远端 CI。
2. 继续覆盖多生产者投递、退出期投递/关闭语义、TCP 错误及多线程服务端连接生命周期。
3. 当前 `TcpServer::stop()` 仅停 accept 且保留现有连接；如要完整优雅停机，需要另行明确连接排空/关闭语义并设计测试。
4. 若要形成性能基线，增加并发负载、明确运行时长/连接数/错误率采集，并在可比构建与环境下重复测量；当前结果仅是单连接探索样本。

## 5. 项目约束与注意事项

- 本机目标环境为 Ubuntu 26.04 WSL2、GCC 13、C++20；CI workflow 配置使用 Ubuntu 26.04 runner，尚未由 GitHub Actions 实测。
- 核心网络层不引入第三方运行时依赖；GoogleTest 仅用于测试/构建阶段。
- 先保证现有回调式路径和 Echo 示例继续可用，不重写整个网络库。
- 当前只有单连接探索性性能样本；不得据此宣称性能收益或设置绝对吞吐门槛。
- 所有测试结论需注明具体命令、环境和实际结果。未运行、未覆盖或因环境受阻的项目明确写为未验证。

## 6. 阶段二进展（截至 2026-12-31）

### 已实现

- 根 `CMakeLists.txt` 接入 CTest；在 `BUILD_TESTING` 开启时查找 GoogleTest，构建 `event_loop_test` 并通过 `gtest_discover_tests` 注册，单测试超时 10 秒。
- 新增 `tests/EventLoopTest.cpp`：在专用线程创建并运行 EventLoop，从测试线程跨线程投递回调，验证回调运行于 loop 线程；回调内再调用 `runInLoop`，检查同步执行及总执行次数为 2。
- `.github/workflows/ci.yml` 使用 `ubuntu-26.04`，从系统 GoogleTest 源码以 GCC 13 重建并安装，分别执行默认/wheel timer 的普通与 ASan+UBSan 测试。
- 新增 `bench/tcp_echo_bench.py`：可配置消息数、payload 大小和 warmup，报告单连接 round-trip rate、回显流量和 P50/P99 延迟。
- 修复 `WheelTimerQueue` 一级轮容量初始化；修复当前执行中的重复 timer 被取消后仍重新入轮的问题。
- 增加可注入 tick clock 的 wheel timer 构造入口，用于确定性覆盖轮级联和延迟场景；级联在处理目标 first-level 槽之前执行，timer 放置以逻辑 `currentTick_` 为准。
- Wheel 把当前待执行的过期 timer 暂存到独立列表，使前一个 callback 能安全取消尚未开始的同批 timer；legacy backend 也会跳过同一过期批次内被前序 callback 取消的 timer。
- Wheel 的 timer location 增加 sequence 校验，避免 allocator 重用地址后旧 `TimerId` 误取消新 timer。
- 新增异步 `TcpServer::stop()`；支持跨线程调用，幂等地排队销毁 acceptor、停止接收新连接，不做完整连接排空或主动关闭已有连接。`start()` 在 stop 后不再启用服务。

### 本机验证

- 以 `/usr/src/googletest` 本机源码和 GCC 13 构建 GoogleTest，再按 CI 工作流独立构建 Debug 和 ASan+UBSan；默认 timer 与 `MUDUO_TIMER_TYPE=wheel` 四套均 10/10 通过。
- GCC 13 Release 下默认与 wheel 两种后端各 10 项测试，以 `ctest --repeat until-fail:5` 连续通过。
- 测试覆盖：跨线程投递/loop 线程归属/嵌套 `runInLoop`；同线程立即执行；一次性/重复 timer；同批到期 callback 取消尚未开始的 timer；callback 已进入后取消仍允许它结束；wheel 一级回绕与二/三级级联、同槽取消、loop 延迟时新增 timer、stale `TimerId`；跨线程 `TcpServer::stop()`、listener 关闭、已有连接继续 echo、stop 后不再接收新连接。
- 完整 CI 等价命令见 `bench/baseline.md`；本机四套结果均为 10/10，Release 各后端重复五轮通过。workflow YAML 已本机解析检查，但 GitHub Actions 尚未实际运行。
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
- 关键发现：wheel 初测复现第三层级联 timer 未触发、同槽 callback 取消触发段错误、loop 延迟后新增 timer 提前触发，以及 allocator 地址复用使 stale `TimerId` 误取消 replacement；均已通过针对性测试复现并修复。另确认 legacy 同一批过期 timer 可由前序 callback 取消，wheel 现安全支持同样行为。已进入的 callback 不会被取消中断；重复 timer 不再重排。
- CI YAML 已用本机 PyYAML 成功解析；这不等同于 GitHub Actions 已运行。
- 性能探测分别对默认/wheel timer 做 5 轮：默认 round-trips/s 23,654–24,559（中位数 24,390），wheel 23,567–25,669（中位数 24,914）；完整观察范围见 `bench/baseline.md`。仅为单连接探索性样本，不作性能比较或收益结论；没有 CPU/内存/独立错误率采样。
- `TcpServerTest.stopFromAnotherThreadClosesListenerButKeepsExistingConnection` 验证跨线程 stop 后 listener 关闭，已有连接继续 echo，且 stop 后的新连接未被接受。该 stop 不排空/关闭现有连接；测试在客户端关闭后再退出 loop。
- 本地 Git 有 `main` 分支与 `origin` remote，基线 commit `3908dd6`；用户要求不 push，当前实现改动留在工作树未提交。
- 已知 GCC 13/GTest 的本地链接问题已用本地 GoogleTest 源码以同一 GCC 13 编译解决，不再是当前阻塞。
- 本机性能采样用法：先启动 Release `testserver`（端口 8888），再运行：
  ```bash
  python3 bench/tcp_echo_bench.py --messages 1000 --size 1024 --warmup 100
  ```
- 当前测试不覆盖多生产者压力、退出期间队列语义、TCP 错误处理、完整连接排空或协程。`TcpServer::stop()` 必须在 base `EventLoop` 正常运行时调用；它异步排队，且调用者必须保证 `TcpServer` 活到排队的 stop callback 执行完。
- GitHub Actions workflow 尚未真实运行。不得宣称“CI 已验证通过”。
