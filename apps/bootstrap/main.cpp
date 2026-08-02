#include "im/logging/logger.h"

#include <iostream>

int main() {
    im::logging::LoggerConfig config;
    config.name = "bootstrap";
    config.level = im::logging::LogLevel::info;

    std::string error_message;
    if (!im::logging::Initialize(config, &error_message)) {
        std::cerr << "Failed to initialize logging: " << error_message << '\n';
        return 1;
    }

    IM_LOG_INFO("IM microservices project bootstrap is ready.");
    im::logging::Shutdown();
    return 0;
} // main：验证即时通讯系统项目骨架和公共日志组件能够被成功编译和运行
