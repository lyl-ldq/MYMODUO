cmake_minimum_required(VERSION 3.16)
project(mymuduo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

set(MYMODUO_LIBRARY_SOURCES
    src/Acceptor.cpp
    src/Buffer.cpp
    src/Channel.cpp
    src/Connector.cpp
    src/CountDownLatch.cpp
    src/CurrentThread.cpp
    src/Defalutpoller.cpp
    src/EPollePoller.cpp
    src/EventLoop.cpp
    src/EventLoopThread.cpp
    src/EventLoopThreadpoll.cpp
    src/Inetaddress.cpp
    src/LegacyTimerQueueAdapter.cpp
    src/Logger.cpp
    src/Poller.cpp
    src/SoketsOps.cpp
    src/Socket.cpp
    src/TcpClient.cpp
    src/TcpConnection.cpp
    src/TcpServer.cpp
    src/Thread.cpp
    src/Timer.cpp
    src/TimerQueue.cpp
    src/TimerQueueInterface.cpp
    src/Timestamp.cpp
    src/WheelTimerQueue.cpp
)

add_library(mymuduo SHARED ${MYMODUO_LIBRARY_SOURCES})
set_target_properties(mymuduo PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/lib"
)
target_include_directories(mymuduo
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        "${PROJECT_SOURCE_DIR}/include/mymuduo"
)
target_link_libraries(mymuduo PUBLIC Threads::Threads)

add_executable(testserver example/testserver.cpp)
target_link_libraries(testserver PRIVATE mymuduo)

add_executable(testclient example/testclient.cpp)
target_link_libraries(testclient PRIVATE mymuduo)

include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(event_loop_test tests/EventLoopTest.cpp)
    target_link_libraries(event_loop_test PRIVATE mymuduo GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(event_loop_test PROPERTIES TIMEOUT 10)
endif()
