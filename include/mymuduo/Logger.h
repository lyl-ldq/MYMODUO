#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>
#include "noncopyable.h"

#define LOG_INFO(logmsgformat, ...)                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        Logger &logger = Logger::getinstance();                                                                        \
        logger.setloglevel(Loglevel::INFO);                                                                            \
        char buf[1024] = {0};                                                                                          \
        snprintf(buf, 1024, logmsgformat, ##__VA_ARGS__);                                                              \
        logger.Log(buf);                                                                                               \
    } while (0)

#define LOG_ERROR(logmsgformat, ...)                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        Logger &logger = Logger::getinstance();                                                                        \
        logger.setloglevel(Loglevel::ERROR);                                                                           \
        char buf[1024] = {0};                                                                                          \
        snprintf(buf, 1024, logmsgformat, ##__VA_ARGS__);                                                              \
        logger.Log(buf);                                                                                               \
    } while (0)

#define LOG_FATAL(logmsgformat, ...)                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        Logger &logger = Logger::getinstance();                                                                        \
        logger.setloglevel(Loglevel::FATAL);                                                                           \
        char buf[1024] = {0};                                                                                          \
        snprintf(buf, 1024, logmsgformat, ##__VA_ARGS__);                                                              \
        logger.Log(buf);                                                                                               \
        exit(-1);                                                                                                      \
    } while (0)

#ifdef MUDEBUG
#define LOG_DEBUG(logmsgformat, ...)                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        Logger &logger = Logger::getinstance();                                                                        \
        logger.setloglevel(Loglevel::DEBUG);                                                                           \
        char buf[1024] = {0};                                                                                          \
        snprintf(buf, 1024, logmsgformat, ##__VA_ARGS__);                                                              \
        logger.Log(buf);                                                                                               \
    } while (0)
#else
#define LOG_DEBUG(logmsgformat, ...)
#endif

enum class Loglevel
{
    INFO,
    ERROR,
    FATAL,
    DEBUG,
};

class Logger : public noncopyable {
public:
    static Logger &getinstance();
    void setloglevel(Loglevel level);
    void Log(std::string msg);

private:
    Loglevel level_;
    Logger() {};
};

#define CHECK_NOTNULL(val) CheckNotNull(__func__, __FILE__, __LINE__, #val, val)

template <class T> T *CheckNotNull(const char *func, const char *file, int line, const char *expr, T *ptr) {
    if (ptr == nullptr)
    {
        LOG_FATAL("func = %s - file = %s - line = %d - ptr = %s", func, file, line, expr);
    }
    return ptr;
}