#include "im/logging/logger.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace {

std::filesystem::path TestLogPath() {
    return std::filesystem::temp_directory_path() / "micro_im_logging_test.log";
} // TestLogPath：返回日志落盘测试使用的临时文件路径

void RemoveTestLog() {
    std::error_code error;
    std::filesystem::remove(TestLogPath(), error);
    std::filesystem::remove(TestLogPath().string() + ".1", error);
} // RemoveTestLog：清理日志落盘测试产生的临时文件且忽略不存在错误

class LoggingTest : public testing::Test {
protected:
    void TearDown() override {
        im::logging::Shutdown();
        RemoveTestLog();
    } // TearDown：在每个日志测试结束后刷新日志器并清理临时文件
};

TEST_F(LoggingTest, ProvidesDefaultLoggerBeforeInitialization) {
    EXPECT_NE(im::logging::GetLogger(), nullptr);
} // ProvidesDefaultLoggerBeforeInitialization：验证初始化前仍可获得安全的默认日志器

TEST_F(LoggingTest, InitializesConsoleLogger) {
    im::logging::LoggerConfig config;
    config.name = "console-test";

    std::string error_message;
    EXPECT_TRUE(im::logging::Initialize(config, &error_message));
    EXPECT_TRUE(error_message.empty());
    EXPECT_EQ(im::logging::GetLogger()->name(), config.name);
} // InitializesConsoleLogger：验证仅启用控制台输出时可以成功初始化日志器

TEST_F(LoggingTest, RejectsEmptyLoggerName) {
    im::logging::LoggerConfig config;
    config.name.clear();

    std::string error_message;
    EXPECT_FALSE(im::logging::Initialize(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsEmptyLoggerName：验证空日志器名称会被配置校验拒绝

TEST_F(LoggingTest, RejectsConfigurationWithoutOutput) {
    im::logging::LoggerConfig config;
    config.console_enabled = false;
    config.file_enabled = false;

    std::string error_message;
    EXPECT_FALSE(im::logging::Initialize(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsConfigurationWithoutOutput：验证没有任何输出目标的配置会被拒绝

TEST_F(LoggingTest, RejectsEmptyFilePath) {
    im::logging::LoggerConfig config;
    config.console_enabled = false;
    config.file_enabled = true;

    std::string error_message;
    EXPECT_FALSE(im::logging::Initialize(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsEmptyFilePath：验证启用文件输出却未提供路径时初始化失败

TEST_F(LoggingTest, RejectsZeroFileSizeBoundary) {
    im::logging::LoggerConfig config;
    config.console_enabled = false;
    config.file_enabled = true;
    config.file_path = TestLogPath().string();
    config.max_file_size = 0U;

    std::string error_message;
    EXPECT_FALSE(im::logging::Initialize(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsZeroFileSizeBoundary：验证滚动文件大小为零的边界配置会被拒绝

TEST_F(LoggingTest, RejectsZeroFileCountBoundary) {
    im::logging::LoggerConfig config;
    config.console_enabled = false;
    config.file_enabled = true;
    config.file_path = TestLogPath().string();
    config.max_files = 0U;

    std::string error_message;
    EXPECT_FALSE(im::logging::Initialize(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsZeroFileCountBoundary：验证滚动文件保留数量为零的边界配置会被拒绝

TEST_F(LoggingTest, WritesMessageToFile) {
    RemoveTestLog();

    im::logging::LoggerConfig config;
    config.name = "file-test";
    config.console_enabled = false;
    config.file_enabled = true;
    config.file_path = TestLogPath().string();
    config.level = im::logging::LogLevel::trace;
    config.max_file_size = 1024U * 1024U;
    config.max_files = 1U;

    std::string error_message;
    ASSERT_TRUE(im::logging::Initialize(config, &error_message)) << error_message;
    IM_LOG_INFO("file logger marker {}", 42);
    im::logging::GetLogger()->flush();

    std::ifstream input(TestLogPath(), std::ios::binary);
    ASSERT_TRUE(input.is_open());
    const std::string contents{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()};
    EXPECT_NE(contents.find("file logger marker 42"), std::string::npos);
    EXPECT_NE(contents.find("[logging_test.cpp:"), std::string::npos);
} // WritesMessageToFile：验证格式化后的日志消息能够写入指定文件

} // namespace
