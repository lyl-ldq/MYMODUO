#include "Timestamp.h"
#include <cstdint>
#include <ctime>
#include <time.h>
#include <sys/time.h>

Timestamp::Timestamp() : microSecondsSinceEpoch_(0) {};

Timestamp::Timestamp(int64_t microSecondsSinceEpoch) : microSecondsSinceEpoch_(microSecondsSinceEpoch) {}

Timestamp Timestamp::now() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    int64_t us = static_cast<int64_t>(ts.tv_sec * kMicroSecondsPerSecond + ts.tv_nsec / 1000);
    return Timestamp(us);
}

bool Timestamp::valid() {
    return microSecondsSinceEpoch_ > 0;
}

std::string Timestamp::tostring() const {
    char buf[128] = {0};
    time_t seconds = microSecondsSinceEpoch_ / kMicroSecondsPerSecond;
    tm tm_time_buf;
    tm *tm_time = localtime_r(&seconds, &tm_time_buf);
    snprintf(buf, 128, "%4d/%02d/%02d %02d:%02d:%02d", tm_time->tm_year + 1900, tm_time->tm_mon + 1, tm_time->tm_mday,
             tm_time->tm_hour, tm_time->tm_min, tm_time->tm_sec);
    return buf;
}

// int main()
// {
//     std::cout<<Timestamp::now().tostring()<<std::endl;
//     return 0;
// }