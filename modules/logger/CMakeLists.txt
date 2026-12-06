add_library(AppLogger STATIC
    src/logger.cpp
    src/logger_log_module.cpp
)

target_include_directories(AppLogger PUBLIC include)
