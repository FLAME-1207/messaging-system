#pragma once

#include <spdlog/spdlog.h>

#include <cstddef>
#include <memory>
#include <string>

namespace im::logging {

enum class LogLevel {
    trace,
    debug,
    info,
    warn,
    error,
    critical,
    off,
};

struct LoggerConfig {
    std::string name{"micro-im"};
    std::string file_path;
    LogLevel level{LogLevel::info};
    std::size_t max_file_size{5U * 1024U * 1024U};
    std::size_t max_files{3U};
    bool console_enabled{true};
    bool file_enabled{false};
};

bool Initialize(const LoggerConfig& config, std::string* error_message = nullptr);

std::shared_ptr<spdlog::logger> GetLogger();

void Shutdown();

} // namespace im::logging

#define IM_LOG_TRACE(...) SPDLOG_LOGGER_TRACE(::im::logging::GetLogger(), __VA_ARGS__)
#define IM_LOG_DEBUG(...) SPDLOG_LOGGER_DEBUG(::im::logging::GetLogger(), __VA_ARGS__)
#define IM_LOG_INFO(...) SPDLOG_LOGGER_INFO(::im::logging::GetLogger(), __VA_ARGS__)
#define IM_LOG_WARN(...) SPDLOG_LOGGER_WARN(::im::logging::GetLogger(), __VA_ARGS__)
#define IM_LOG_ERROR(...) SPDLOG_LOGGER_ERROR(::im::logging::GetLogger(), __VA_ARGS__)
#define IM_LOG_CRITICAL(...) SPDLOG_LOGGER_CRITICAL(::im::logging::GetLogger(), __VA_ARGS__)
