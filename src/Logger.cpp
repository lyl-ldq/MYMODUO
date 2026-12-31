#include "Logger.h"
#include <iostream>
#include "Timestamp.h"

Logger &Logger::getinstance() {
    static Logger Log;
    return Log;
}

void Logger::setloglevel(Loglevel level) {
    level_ = level;
}

void Logger::Log(std::string msg) {
    switch (level_)
    {
    case Loglevel::INFO:
        std::cout << "[INFO]";
        break;
    case Loglevel::ERROR:
        std::cout << "[ERROR]";
        break;
    case Loglevel::FATAL:
        std::cout << "[FATAL]";
        break;
    case Loglevel::DEBUG:
        std::cout << "[DEBUG]";
        break;
    default:
        break;
    }
    std::cout << Timestamp::now().tostring() << " : " << msg << std::endl;
}