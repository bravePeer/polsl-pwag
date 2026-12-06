#include "logger/logger_log_module.hpp"
#include "logger/logger.hpp"
#include <source_location>

void LogModule::verbose(std::string_view msg, std::source_location location) const
{
    Logger::log(LogLevel::Verbose, moduleName, msg, location);
}

void LogModule::info(std::string_view msg, std::source_location location) const
{
    Logger::log(LogLevel::Info, moduleName, msg, location);
}

void LogModule::warning(std::string_view msg, std::source_location location) const
{
    Logger::log(LogLevel::Warning, moduleName, msg, location);
}

void LogModule::error(std::string_view msg, std::source_location location) const
{
    Logger::log(LogLevel::Error, moduleName, msg, location);
}

void LogModule::critical(std::string_view msg, std::source_location location) const
{
    Logger::log(LogLevel::Critical, moduleName, msg, location);
}
