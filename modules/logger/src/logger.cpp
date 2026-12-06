#include "logger/logger.hpp"
#include <chrono>
#include <format>
#include <iostream>

static const char* strLogLevel(LogLevel level)
{
    switch(level)
    {
    using enum LogLevel;
    case None:
        return " None  ";
    case Verbose:
        return "Verbose";
    case Info:
        return " Info  ";
    case Warning:
        return "Warning ";
    case Error:
        return "  Error ";
    case Critical:
        return "Critical";
    }
    return "Unknown ";
}

void Logger::init()
{

}

void Logger::shutdown()
{

}

void Logger::log(LogLevel level, const std::string& log, std::source_location location)
{
    auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    std::string strTime = std::format("{:%H:%M:%S}", now);

    std::string msg = std::format("[{}] [{}] {}\n", strTime, strLogLevel(level), log);
    std::cout << msg;
}

void Logger::log(LogLevel level, std::string_view moduleName, std::string_view msg, std::source_location location)
{
    auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    std::string strTime = std::format("{:%H:%M:%S}", now);

    std::string msgOut = std::format("[{}] [{}] [{}] {}\n", strTime, strLogLevel(level), moduleName, msg);
    std::cout << msgOut;
}
