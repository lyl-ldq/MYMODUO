# 阶段 A 基线记录

## 环境

- 日期：2026-12-30（Asia/Shanghai）
- 本机操作系统：Ubuntu 26.04 LTS，运行于 WSL2；当时的 GitHub Actions 配置使用 Ubuntu 24.04，尚未实测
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

## 阶段 B 本机回归与探索性采样（2026-12-31）

- 环境：Ubuntu 26.04 LTS / WSL2，GCC 13.4.0，C++20；GitHub Actions workflow 配置 `ubuntu-26.04`。最近一次远端 run `52951665571` 对应 commit `21a9b140d38398722e4bb5d5675a0838048caa92`，结论 `success`；详见 `docs/phase2-handoff.md`。原始 job 日志未能读取（API HTTP 403），故不补逐条 CTest 计数。
- CI 等价构建先以 GCC 13 从 `/usr/src/googletest` 构建并安装 GoogleTest 到 `build-ci-gtest-prefix`，随后用该 prefix 配置项目，避免系统预编译 GoogleTest 与 GCC 13 运行库不兼容。
- GCC 13 Debug 普通测试和 ASan+UBSan 测试，默认 timer 与 `MUDUO_TIMER_TYPE=wheel` 各 10/10 通过。实际命令：
  ```bash
  cmake -S /usr/src/googletest -B build-ci-googletest \
    -DCMAKE_CXX_COMPILER=g++-13 -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PWD/build-ci-gtest-prefix"
  cmake --build build-ci-googletest --parallel 2
  cmake --install build-ci-googletest
  cmake -S . -B build-ci -DCMAKE_CXX_COMPILER=g++-13 \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$PWD/build-ci-gtest-prefix"
  cmake --build build-ci --parallel 2
  ctest --test-dir build-ci --output-on-failure
  MUDUO_TIMER_TYPE=wheel ctest --test-dir build-ci --output-on-failure
  cmake -S . -B build-ci-sanitized -DCMAKE_CXX_COMPILER=g++-13 \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$PWD/build-ci-gtest-prefix" \
    -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
    -DCMAKE_SHARED_LINKER_FLAGS='-fsanitize=address,undefined' \
    -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
  cmake --build build-ci-sanitized --parallel 2
  ctest --test-dir build-ci-sanitized --output-on-failure
  MUDUO_TIMER_TYPE=wheel ctest --test-dir build-ci-sanitized --output-on-failure
  ```
- GCC 13 Release 双后端的全部 10 项测试均用 `ctest --repeat until-fail:5` 连续通过；构建前使用 `cmake --build build-stage2-gcc13-release --clean-first --parallel 2`，避免不同配置共用 `lib/libmymuduo.so` 时误载另一个配置的库。
- 探索样本命令：先分别用默认环境和 `MUDUO_TIMER_TYPE=wheel` 启动 Release `testserver`（监听 8888；每次只运行一个 server），再从另一个终端对每种后端运行 5 轮：
  ```bash
  # 默认 timer server：
  ./build-stage2-gcc13-release/testserver
  # 另一个终端连续执行 5 次：
  python3 bench/tcp_echo_bench.py --messages 1000 --size 1024 --warmup 100

  # 停止后，用 wheel timer 重启 server：
  MUDUO_TIMER_TYPE=wheel ./build-stage2-gcc13-release/testserver
  # 另一个终端再连续执行 5 次同一 benchmark 命令：
  python3 bench/tcp_echo_bench.py --messages 1000 --size 1024 --warmup 100
  ```
  | 后端 | Round-trips/s 范围（中位数） | Echo MiB/s 范围（中位数） | P50 ms 范围（中位数） | P99 ms 范围（中位数） |
  |---|---:|---:|---:|---:|
  | 默认 timer | 23,654–24,559（24,390） | 46.199–47.966（47.636） | 0.0355–0.0373（0.0362） | 0.0929–0.1193（0.1053） |
  | wheel timer | 23,567–25,669（24,914） | 46.030–50.134（48.661） | 0.0335–0.0369（0.0345） | 0.0915–0.1135（0.0988） |
- 限制：本机单连接短时 loopback Python client 样本，只记录观察值；未控制系统噪声，也未采 CPU、内存或独立错误率。不得据此比较/宣称 timer 后端性能提升、作压力基准或设通用门槛。
