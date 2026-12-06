#pragma once
#include <string>
#include <source_location>

/// @brief Usage: inline constexpr LogModule logModuleA{"ModuleA"}; then use methods from LogModule
struct LogModule
{
    std::string_view moduleName;

    void verbose(std::string_view msg, std::source_location location = std::source_location::current()) const;

    void info(std::string_view msg, std::source_location location = std::source_location::current()) const;

    void warning(std::string_view msg, std::source_location location = std::source_location::current()) const;
    
    void error(std::string_view msg, std::source_location location = std::source_location::current()) const;
    
    void critical(std::string_view msg, std::source_location location = std::source_location::current()) const;
};