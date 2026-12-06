#pragma once
#include <string>
#include <source_location>

enum class LogLevel
{
    None,
    Verbose,
    Info,
    Warning,
    Error,
    Critical
};

/// @brief Simple logger, only prints on terminal
/// [Time] [Info/Err/Warn] [Module]  Info
class Logger
{
public:

    static void init();

    static void shutdown();

    static void log(LogLevel level, const std::string& log, std::source_location location = std::source_location::current());

    static void log(LogLevel level, std::string_view moduleName, std::string_view msg, std::source_location location = std::source_location::current());

private:
    static Logger logger;
};