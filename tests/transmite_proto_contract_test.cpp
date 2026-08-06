#include "transmite.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.pb.h>

#include <array>
#include <cstdint>
#include <string>

namespace {

TEST(TransmiteProtoContractTest, PreservesPackageImportAndOnlyRpcMethodSignature) {
    const auto* file_descriptor = bite_im::NewMessageReq::descriptor()->file();
    const auto* service_descriptor = bite_im::MsgTransmitService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_TRUE(file_descriptor->options().cc_generic_services());
    ASSERT_EQ(file_descriptor->dependency_count(), 1);
    ASSERT_NE(file_descriptor->dependency(0), nullptr);
    EXPECT_EQ(file_descriptor->dependency(0)->name(), "base.proto");
    EXPECT_EQ(file_descriptor->message_type_count(), 3);
    EXPECT_EQ(file_descriptor->service_count(), 1);
    EXPECT_EQ(service_descriptor->full_name(), "bite_im.MsgTransmitService");
    ASSERT_EQ(service_descriptor->method_count(), 1);

    const auto* method_descriptor = service_descriptor->method(0);
    ASSERT_NE(method_descriptor, nullptr);
    EXPECT_EQ(method_descriptor->name(), "GetTransmitTarget");
    EXPECT_EQ(method_descriptor->input_type()->full_name(), "bite_im.NewMessageReq");
    EXPECT_EQ(method_descriptor->output_type()->full_name(), "bite_im.GetTransmitTargetRsp");
    EXPECT_NE(method_descriptor->output_type(), bite_im::NewMessageRsp::descriptor());
} // PreservesPackageImportAndOnlyRpcMethodSignature：验证课程包名、公共协议依赖以及唯一消息转发 RPC 的输入输出类型保持稳定

TEST(TransmiteProtoContractTest, PreservesThirteenFieldNumbersTypesAndShapes) {
    const auto* request_descriptor = bite_im::NewMessageReq::descriptor();
    const auto* gateway_response_descriptor = bite_im::NewMessageRsp::descriptor();
    const auto* internal_response_descriptor = bite_im::GetTransmitTargetRsp::descriptor();
    ASSERT_NE(request_descriptor, nullptr);
    ASSERT_NE(gateway_response_descriptor, nullptr);
    ASSERT_NE(internal_response_descriptor, nullptr);
    ASSERT_EQ(request_descriptor->field_count(), 5);
    ASSERT_EQ(gateway_response_descriptor->field_count(), 3);
    ASSERT_EQ(internal_response_descriptor->field_count(), 5);

    struct ExpectedField {
        const google::protobuf::Descriptor* message;
        const char* field_name;
        int field_number;
        google::protobuf::FieldDescriptor::Type field_type;
        bool repeated;
        bool proto3_optional;
        const char* message_type_name;
    };

    const std::array<ExpectedField, 13> expected_fields{{
        {request_descriptor, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {request_descriptor, "user_id", 2,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {request_descriptor, "session_id", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {request_descriptor, "chat_session_id", 4,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {request_descriptor, "message", 5,
         google::protobuf::FieldDescriptor::TYPE_MESSAGE, false, false,
         "bite_im.MessageContent"},
        {gateway_response_descriptor, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {gateway_response_descriptor, "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false, false, nullptr},
        {gateway_response_descriptor, "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {internal_response_descriptor, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {internal_response_descriptor, "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false, false, nullptr},
        {internal_response_descriptor, "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {internal_response_descriptor, "message", 4,
         google::protobuf::FieldDescriptor::TYPE_MESSAGE, false, false,
         "bite_im.MessageInfo"},
        {internal_response_descriptor, "target_id_list", 5,
         google::protobuf::FieldDescriptor::TYPE_STRING, true, false, nullptr},
    }};

    for (const auto& expected : expected_fields) {
        const auto* field = expected.message->FindFieldByName(expected.field_name);
        ASSERT_NE(field, nullptr) << expected.message->full_name() << '.' << expected.field_name;
        EXPECT_EQ(field->number(), expected.field_number);
        EXPECT_EQ(field->type(), expected.field_type);
        EXPECT_EQ(field->is_repeated(), expected.repeated);

        google::protobuf::FieldDescriptorProto field_proto;
        field->CopyTo(&field_proto);
        EXPECT_EQ(field_proto.proto3_optional(), expected.proto3_optional);

        if (expected.message_type_name != nullptr) {
            ASSERT_NE(field->message_type(), nullptr);
            EXPECT_EQ(field->message_type()->full_name(), expected.message_type_name);
        } else {
            EXPECT_EQ(field->message_type(), nullptr);
        }
    }

    const auto* target_list = internal_response_descriptor->FindFieldByName("target_id_list");
    ASSERT_NE(target_list, nullptr);
    EXPECT_TRUE(target_list->is_repeated());
    EXPECT_FALSE(target_list->is_map());
} // PreservesThirteenFieldNumbersTypesAndShapes：验证三个消息共十三个字段的编号、类型、optional、嵌套消息和 repeated 形状保持稳定

TEST(TransmiteProtoContractTest, DistinguishesOptionalIdentityPresence) {
    bite_im::NewMessageReq request;
    EXPECT_FALSE(request.has_user_id());
    EXPECT_FALSE(request.has_session_id());
    EXPECT_FALSE(request.has_message());
    EXPECT_TRUE(request.user_id().empty());
    EXPECT_TRUE(request.session_id().empty());

    request.set_user_id("");
    request.set_session_id("");
    request.mutable_message();
    EXPECT_TRUE(request.has_user_id());
    EXPECT_TRUE(request.has_session_id());
    EXPECT_TRUE(request.has_message());
    EXPECT_EQ(request.message().message_type(), bite_im::STRING);
    EXPECT_EQ(request.message().msg_content_case(),
              bite_im::MessageContent::MSG_CONTENT_NOT_SET);

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    bite_im::NewMessageReq parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_TRUE(parsed.has_user_id());
    EXPECT_TRUE(parsed.has_session_id());
    EXPECT_TRUE(parsed.has_message());
    EXPECT_TRUE(parsed.user_id().empty());
    EXPECT_TRUE(parsed.session_id().empty());

    parsed.set_user_id("user-1001");
    parsed.set_session_id("session-1001");
    EXPECT_EQ(parsed.user_id(), "user-1001");
    EXPECT_EQ(parsed.session_id(), "session-1001");

    bite_im::GetTransmitTargetRsp response;
    EXPECT_FALSE(response.has_message());
    response.mutable_message();
    EXPECT_TRUE(response.has_message());
} // DistinguishesOptionalIdentityPresence：验证身份字段与嵌套消息能区分未设置、显式空值和非空值

TEST(TransmiteProtoContractTest, RoundTripsNestedBinaryClientRequest) {
    const char file_bytes[]{
        static_cast<char>(0x41),
        static_cast<char>(0x00),
        static_cast<char>(0x42),
        static_cast<char>(0xFF)};
    const std::string file_content(file_bytes, sizeof(file_bytes));

    bite_im::NewMessageReq request;
    request.set_request_id("new-message-binary-1");
    request.set_session_id("login-session-1");
    request.set_chat_session_id("chat-session-1");
    request.mutable_message()->set_message_type(bite_im::FILE);
    auto* file_message = request.mutable_message()->mutable_file_message();
    file_message->set_file_size(static_cast<std::int64_t>(file_content.size()));
    file_message->set_file_name("sample.bin");
    file_message->set_file_contents(file_content);

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    bite_im::NewMessageReq parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.request_id(), "new-message-binary-1");
    EXPECT_FALSE(parsed.has_user_id());
    ASSERT_TRUE(parsed.has_session_id());
    EXPECT_EQ(parsed.session_id(), "login-session-1");
    EXPECT_EQ(parsed.chat_session_id(), "chat-session-1");
    ASSERT_TRUE(parsed.has_message());
    EXPECT_EQ(parsed.message().message_type(), bite_im::FILE);
    EXPECT_EQ(parsed.message().msg_content_case(), bite_im::MessageContent::kFileMessage);
    ASSERT_TRUE(parsed.message().file_message().has_file_size());
    ASSERT_TRUE(parsed.message().file_message().has_file_name());
    EXPECT_EQ(parsed.message().file_message().file_size(),
              static_cast<std::int64_t>(file_content.size()));
    EXPECT_EQ(parsed.message().file_message().file_name(), "sample.bin");
    EXPECT_EQ(parsed.message().file_message().file_contents(), file_content);
} // RoundTripsNestedBinaryClientRequest：验证客户端请求中的身份、会话和含零字节文件正文能够通过嵌套公共消息完整往返

TEST(TransmiteProtoContractTest, RoundTripsSuccessfulAndFailedGatewayAndInternalResponses) {
    bite_im::NewMessageRsp successful_gateway_response;
    successful_gateway_response.set_request_id("gateway-success-1");
    successful_gateway_response.set_success(true);

    std::string successful_gateway_payload;
    ASSERT_TRUE(successful_gateway_response.SerializeToString(&successful_gateway_payload));

    bite_im::NewMessageRsp parsed_successful_gateway_response;
    ASSERT_TRUE(parsed_successful_gateway_response.ParseFromString(successful_gateway_payload));
    EXPECT_EQ(parsed_successful_gateway_response.request_id(), "gateway-success-1");
    EXPECT_TRUE(parsed_successful_gateway_response.success());
    EXPECT_TRUE(parsed_successful_gateway_response.errmsg().empty());

    bite_im::NewMessageRsp gateway_response;
    gateway_response.set_request_id("gateway-failure-1");
    gateway_response.set_success(false);
    gateway_response.set_errmsg("invalid login session");

    std::string gateway_payload;
    ASSERT_TRUE(gateway_response.SerializeToString(&gateway_payload));

    bite_im::NewMessageRsp parsed_gateway_response;
    ASSERT_TRUE(parsed_gateway_response.ParseFromString(gateway_payload));
    EXPECT_EQ(parsed_gateway_response.request_id(), "gateway-failure-1");
    EXPECT_FALSE(parsed_gateway_response.success());
    EXPECT_EQ(parsed_gateway_response.errmsg(), "invalid login session");

    bite_im::GetTransmitTargetRsp internal_response;
    internal_response.set_request_id("internal-success-1");
    internal_response.set_success(true);
    auto* message = internal_response.mutable_message();
    message->set_message_id("message-1001");
    message->set_chat_session_id("chat-session-1");
    message->set_timestamp(1'700'000'000);
    message->mutable_sender()->set_user_id("user-1001");
    message->mutable_sender()->set_nickname("flame");
    message->mutable_message()->set_message_type(bite_im::STRING);
    message->mutable_message()->mutable_string_message()->set_content("hello");
    internal_response.add_target_id_list("user-1001");
    internal_response.add_target_id_list("user-1002");
    internal_response.add_target_id_list("user-1001");

    std::string internal_payload;
    ASSERT_TRUE(internal_response.SerializeToString(&internal_payload));

    bite_im::GetTransmitTargetRsp parsed_internal_response;
    ASSERT_TRUE(parsed_internal_response.ParseFromString(internal_payload));
    EXPECT_EQ(parsed_internal_response.request_id(), "internal-success-1");
    EXPECT_TRUE(parsed_internal_response.success());
    ASSERT_TRUE(parsed_internal_response.has_message());
    EXPECT_EQ(parsed_internal_response.message().message_id(), "message-1001");
    EXPECT_EQ(parsed_internal_response.message().chat_session_id(), "chat-session-1");
    EXPECT_EQ(parsed_internal_response.message().timestamp(), 1'700'000'000);
    EXPECT_EQ(parsed_internal_response.message().sender().user_id(), "user-1001");
    EXPECT_EQ(parsed_internal_response.message().sender().nickname(), "flame");
    EXPECT_EQ(parsed_internal_response.message().message().message_type(), bite_im::STRING);
    EXPECT_EQ(parsed_internal_response.message().message().msg_content_case(),
              bite_im::MessageContent::kStringMessage);
    EXPECT_EQ(parsed_internal_response.message().message().string_message().content(), "hello");
    ASSERT_EQ(parsed_internal_response.target_id_list_size(), 3);
    EXPECT_EQ(parsed_internal_response.target_id_list(0), "user-1001");
    EXPECT_EQ(parsed_internal_response.target_id_list(1), "user-1002");
    EXPECT_EQ(parsed_internal_response.target_id_list(2), "user-1001");

    bite_im::GetTransmitTargetRsp failed_internal_response;
    failed_internal_response.set_request_id("internal-failure-1");
    failed_internal_response.set_success(false);
    failed_internal_response.set_errmsg("user service unavailable");

    std::string failed_internal_payload;
    ASSERT_TRUE(failed_internal_response.SerializeToString(&failed_internal_payload));

    bite_im::GetTransmitTargetRsp parsed_failed_internal_response;
    ASSERT_TRUE(parsed_failed_internal_response.ParseFromString(failed_internal_payload));
    EXPECT_EQ(parsed_failed_internal_response.request_id(), "internal-failure-1");
    EXPECT_FALSE(parsed_failed_internal_response.success());
    EXPECT_EQ(parsed_failed_internal_response.errmsg(), "user service unavailable");
    EXPECT_FALSE(parsed_failed_internal_response.has_message());
    EXPECT_EQ(parsed_failed_internal_response.target_id_list_size(), 0);
} // RoundTripsSuccessfulAndFailedGatewayAndInternalResponses：验证网关与内部响应的正常成功、正常失败、完整消息和目标列表能够分别往返

TEST(TransmiteProtoContractTest, EncodesCombinationsThatRequireBusinessValidation) {
    bite_im::NewMessageReq contradictory_request;
    contradictory_request.set_user_id("");
    contradictory_request.set_session_id("");
    contradictory_request.mutable_message()->set_message_type(bite_im::IMAGE);
    contradictory_request.mutable_message()->mutable_string_message()->set_content("mismatch");

    std::string request_payload;
    ASSERT_TRUE(contradictory_request.SerializeToString(&request_payload));

    bite_im::NewMessageReq parsed_request;
    ASSERT_TRUE(parsed_request.ParseFromString(request_payload));
    EXPECT_TRUE(parsed_request.has_user_id());
    EXPECT_TRUE(parsed_request.has_session_id());
    EXPECT_TRUE(parsed_request.chat_session_id().empty());
    EXPECT_EQ(parsed_request.message().message_type(), bite_im::IMAGE);
    EXPECT_EQ(parsed_request.message().msg_content_case(),
              bite_im::MessageContent::kStringMessage);

    bite_im::GetTransmitTargetRsp contradictory_response;
    contradictory_response.set_request_id("internal-contradiction-1");
    contradictory_response.set_success(false);
    contradictory_response.mutable_message()->set_message_id("unexpected-message");
    contradictory_response.add_target_id_list("user-1001");

    std::string response_payload;
    ASSERT_TRUE(contradictory_response.SerializeToString(&response_payload));

    bite_im::GetTransmitTargetRsp parsed_response;
    ASSERT_TRUE(parsed_response.ParseFromString(response_payload));
    EXPECT_FALSE(parsed_response.success());
    EXPECT_TRUE(parsed_response.has_message());
    EXPECT_EQ(parsed_response.target_id_list_size(), 1);
} // EncodesCombinationsThatRequireBusinessValidation：验证身份并存、空会话、正文类型矛盾及失败响应携带结果仍可编码并须由业务层拒绝

TEST(TransmiteProtoContractTest, RejectsTruncatedNestedMessagePayload) {
    bite_im::NewMessageReq request;
    request.set_request_id("truncated-message-1");
    request.set_chat_session_id("chat-session-1");
    request.mutable_message()->set_message_type(bite_im::STRING);
    request.mutable_message()->mutable_string_message()->set_content("non-empty-payload");

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::NewMessageReq parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNestedMessagePayload：验证非空嵌套消息载荷被截断后进入 Protobuf 解析失败路径

} // namespace
