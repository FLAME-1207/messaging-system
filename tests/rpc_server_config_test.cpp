#include "im/config/rpc_server_config.h"

#include <gtest/gtest.h>

#include <string>

namespace {

TEST(RpcServerConfigTest, ParsesValidCommandLineFlags) {
    char program_name[] = "rpc-config-test";
    char listen_address[] = "--im_rpc_listen_address=127.0.0.1";
    char listen_port[] = "--im_rpc_listen_port=9100";
    char idle_timeout[] = "--im_rpc_idle_timeout_s=30";
    char thread_count[] = "--im_rpc_thread_count=4";
    char* arguments[] = {
        program_name,
        listen_address,
        listen_port,
        idle_timeout,
        thread_count,
        nullptr};
    int argument_count = 5;
    char** argument_values = arguments;

    im::config::RpcServerConfig config;
    std::string error_message;
    ASSERT_TRUE(im::config::ParseRpcServerConfigFlags(
        &argument_count,
        &argument_values,
        &config,
        &error_message));

    EXPECT_TRUE(error_message.empty());
    EXPECT_EQ(argument_count, 1);
    EXPECT_EQ(config.listen_address, "127.0.0.1");
    EXPECT_EQ(config.listen_port, 9100);
    EXPECT_EQ(config.idle_timeout_seconds, 30);
    EXPECT_EQ(config.thread_count, 4);
} // ParsesValidCommandLineFlags：验证合法 gflags 参数能够生成 RPC 服务配置并从 argv 中移除

TEST(RpcServerConfigTest, AcceptsLowerBoundaryValues) {
    im::config::RpcServerConfig config;
    config.listen_address = "127.0.0.1";
    config.listen_port = im::config::kMinimumRpcPort;
    config.idle_timeout_seconds = im::config::kDisabledIdleTimeoutSeconds;
    config.thread_count = im::config::kMinimumRpcServerThreads;

    std::string error_message;
    EXPECT_TRUE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_TRUE(error_message.empty());
} // AcceptsLowerBoundaryValues：验证最小端口、禁用空闲超时和最小线程数边界合法

TEST(RpcServerConfigTest, AcceptsUpperBoundaryValues) {
    im::config::RpcServerConfig config;
    config.listen_address = "127.0.0.1";
    config.listen_port = im::config::kMaximumRpcPort;
    config.thread_count = im::config::kMaximumRpcServerThreads;

    std::string error_message;
    EXPECT_TRUE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_TRUE(error_message.empty());
} // AcceptsUpperBoundaryValues：验证最大端口和最大线程数边界合法

TEST(RpcServerConfigTest, RejectsEmptyListenAddress) {
    im::config::RpcServerConfig config;
    config.listen_address.clear();

    std::string error_message;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsEmptyListenAddress：验证空监听地址会被配置校验拒绝

TEST(RpcServerConfigTest, RejectsPortOutsideValidRange) {
    im::config::RpcServerConfig config;
    std::string error_message;

    config.listen_port = im::config::kMinimumRpcPort - 1;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());

    config.listen_port = im::config::kMaximumRpcPort + 1;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsPortOutsideValidRange：验证低于和高于合法范围的端口都会被拒绝

TEST(RpcServerConfigTest, RejectsIdleTimeoutBelowDisabledBoundary) {
    im::config::RpcServerConfig config;
    config.idle_timeout_seconds = im::config::kDisabledIdleTimeoutSeconds - 1;

    std::string error_message;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsIdleTimeoutBelowDisabledBoundary：验证小于负一的空闲超时配置会被拒绝

TEST(RpcServerConfigTest, RejectsThreadCountOutsideValidRange) {
    im::config::RpcServerConfig config;
    std::string error_message;

    config.thread_count = im::config::kMinimumRpcServerThreads - 1;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());

    config.thread_count = im::config::kMaximumRpcServerThreads + 1;
    EXPECT_FALSE(im::config::ValidateRpcServerConfig(config, &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsThreadCountOutsideValidRange：验证零线程和超过上限的线程数都会被拒绝

TEST(RpcServerConfigTest, RejectsNullParserArguments) {
    im::config::RpcServerConfig config;
    std::string error_message;

    EXPECT_FALSE(im::config::ParseRpcServerConfigFlags(
        nullptr,
        nullptr,
        &config,
        &error_message));
    EXPECT_FALSE(error_message.empty());
} // RejectsNullParserArguments：验证缺少 argc 和 argv 时解析接口安全返回失败

} // namespace
