#include "app/app.hpp"
#include "app/app_config.hpp"
#include "logger/logger.hpp"

int main()
{
    Logger::init();
    int result = EXIT_SUCCESS;

    try
    {
        Logger::log(LogLevel::Info, "Starting app");
        App app(kWidth, kHeight, "Vulkan App");
        app.init();
        app.run();
    }
    catch(const std::exception& e)
    {
        Logger::log(LogLevel::Critical, e.what());
        result = EXIT_FAILURE;
    }
    
    Logger::log(LogLevel::Info, "Exiting app");
    Logger::shutdown();
    return result;
}