#include "im/logging/logger.h"

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <exception>
#include <filesystem>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

namespace im::logging {
namespace {

std::mutex& LoggerMutex() {
    static std::mutex mutex;
    return mutex;
} // LoggerMutex：返回保护全局日志器指针的互斥锁

std::shared_ptr<spdlog::logger>& LoggerStorage() {
    static std::shared_ptr<spdlog::logger> logger = spdlog::default_logger();
    return logger;
} // LoggerStorage：保存当前项目使用的日志器并提供安全的默认日志器

void SetErrorMessage(std::string* error_message, std::string_view message) {
    if (error_message != nullptr) {
        error_message->assign(message.data(), message.size());
    }
} // SetErrorMessage：在调用方提供缓冲区时写入日志初始化结果说明

bool ValidateConfig(const LoggerConfig& config, std::string* error_message) {
    if (config.name.empty()) {
        SetErrorMessage(error_message, "logger name must not be empty");
        return false;
    }
    if (!config.console_enabled && !config.file_enabled) {
        SetErrorMessage(error_message, "at least one log output must be enabled");
        return false;
    }
    if (config.file_enabled && config.file_path.empty()) {
        SetErrorMessage(error_message, "log file path must not be empty");
        return false;
    }
    if (config.file_enabled && config.max_file_size == 0U) {
        SetErrorMessage(error_message, "maximum log file size must be greater than zero");
        return false;
    }
    if (config.file_enabled && config.max_files == 0U) {
        SetErrorMessage(error_message, "maximum log file count must be greater than zero");
        return false;
    }
    return true;
} // ValidateConfig：检查日志名称、输出目标和滚动文件边界配置是否合法

spdlog::level::level_enum ToSpdlogLevel(LogLevel level) {
    switch (level) {
        case LogLevel::trace:
            return spdlog::level::trace;
        case LogLevel::debug:
            return spdlog::level::debug;
        case LogLevel::info:
            return spdlog::level::info;
        case LogLevel::warn:
            return spdlog::level::warn;
        case LogLevel::error:
            return spdlog::level::err;
        case LogLevel::critical:
            return spdlog::level::critical;
        case LogLevel::off:
            return spdlog::level::off;
    }
    return spdlog::level::info;
} // ToSpdlogLevel：把项目日志等级转换为 Spdlog 使用的日志等级

std::vector<spdlog::sink_ptr> BuildSinks(const LoggerConfig& config) {
    std::vector<spdlog::sink_ptr> sinks;

    if (config.console_enabled) {
        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
    }

    if (config.file_enabled) {
        const std::filesystem::path file_path(config.file_path);
        const auto parent_path = file_path.parent_path();
        if (!parent_path.empty()) {
            std::filesystem::create_directories(parent_path);
        }
        sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            config.file_path,
            config.max_file_size,
            config.max_files));
    }

    return sinks;
} // BuildSinks：根据配置创建线程安全的控制台和滚动文件输出目标

} // namespace

bool Initialize(const LoggerConfig& config, std::string* error_message) {
    SetErrorMessage(error_message, "");
    if (!ValidateConfig(config, error_message)) {
        return false;
    }

    try {
        auto sinks = BuildSinks(config);
        auto logger = std::make_shared<spdlog::logger>(
            config.name,
            sinks.begin(),
            sinks.end());
        logger->set_level(ToSpdlogLevel(config.level));
        logger->set_pattern(
            "%Y-%m-%d %H:%M:%S.%e [%P:%t] [%n] [%^%-8l%$] [%s:%#] %v");
        logger->flush_on(spdlog::level::err);

        std::shared_ptr<spdlog::logger> previous_logger;
        {
            std::lock_guard<std::mutex> lock(LoggerMutex());
            previous_logger = std::move(LoggerStorage());
            LoggerStorage() = std::move(logger);
        }
        if (previous_logger != nullptr) {
            previous_logger->flush();
        }
        return true;
    } catch (const std::exception& exception) {
        SetErrorMessage(error_message, exception.what());
        return false;
    }
} // Initialize：验证配置并创建项目统一使用的同步多线程日志器

std::shared_ptr<spdlog::logger> GetLogger() {
    std::lock_guard<std::mutex> lock(LoggerMutex());
    if (LoggerStorage() == nullptr) {
        LoggerStorage() = spdlog::default_logger();
    }
    return LoggerStorage();
} // GetLogger：线程安全地取得当前日志器并保证返回值不为空

void Shutdown() {
    std::shared_ptr<spdlog::logger> previous_logger;
    {
        std::lock_guard<std::mutex> lock(LoggerMutex());
        previous_logger = std::move(LoggerStorage());
        LoggerStorage() = spdlog::default_logger();
    }
    if (previous_logger != nullptr) {
        previous_logger->flush();
    }
} // Shutdown：刷新当前日志器并恢复 Spdlog 默认日志器

} // namespace im::logging
