#include "echo.pb.h"

#include <gtest/gtest.h>

#include <string>

namespace {

TEST(ProtobufEchoTest, SerializesAndParsesRequest) {
    im::rpc::smoke::EchoRequest request;
    request.set_message("hello brpc");

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    im::rpc::smoke::EchoRequest parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.message(), request.message());
} // SerializesAndParsesRequest：验证 Echo 请求能够完成 Protobuf 序列化与反序列化

TEST(ProtobufEchoTest, RejectsTruncatedPayload) {
    const std::string truncated_payload{
        static_cast<char>(0x0A),
        static_cast<char>(0x05),
        'a',
        'b'};

    im::rpc::smoke::EchoRequest parsed;
    EXPECT_FALSE(parsed.ParseFromString(truncated_payload));
} // RejectsTruncatedPayload：验证长度不完整的 Protobuf 数据会被解析失败路径拒绝

TEST(ProtobufEchoTest, SupportsEmptyMessageBoundary) {
    im::rpc::smoke::EchoRequest request;

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));
    EXPECT_TRUE(payload.empty());

    im::rpc::smoke::EchoRequest parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_TRUE(parsed.message().empty());
} // SupportsEmptyMessageBoundary：验证空字符串字段可以作为合法边界值往返处理

TEST(ProtobufEchoTest, GeneratesGenericServiceDescriptor) {
    const google::protobuf::ServiceDescriptor* descriptor =
        im::rpc::smoke::EchoService::descriptor();

    ASSERT_NE(descriptor, nullptr);
    EXPECT_EQ(descriptor->name(), "EchoService");
    ASSERT_EQ(descriptor->method_count(), 1);
    EXPECT_EQ(descriptor->method(0)->name(), "Echo");
} // GeneratesGenericServiceDescriptor：验证生成代码包含后续 brpc 实现与调用所需的服务描述

} // namespace
