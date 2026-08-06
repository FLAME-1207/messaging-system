#include "message.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.pb.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

namespace {

TEST(MessageProtoContractTest, PreservesPackageImportAndThreeRpcMethodSignatures) {
    const auto* file_descriptor = bite_im::GetHistoryMsgReq::descriptor()->file();
    const auto* service_descriptor = bite_im::MsgStorageService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_TRUE(file_descriptor->options().cc_generic_services());
    ASSERT_EQ(file_descriptor->dependency_count(), 1);
    ASSERT_NE(file_descriptor->dependency(0), nullptr);
    EXPECT_EQ(file_descriptor->dependency(0)->name(), "base.proto");
    EXPECT_EQ(file_descriptor->message_type_count(), 6);
    EXPECT_EQ(file_descriptor->service_count(), 1);
    EXPECT_EQ(service_descriptor->full_name(), "bite_im.MsgStorageService");
    ASSERT_EQ(service_descriptor->method_count(), 3);

    struct ExpectedMethod {
        const char* method_name;
        const char* input_type_name;
        const char* output_type_name;
    };

    const std::array<ExpectedMethod, 3> expected_methods{{
        {"GetHistoryMsg", "bite_im.GetHistoryMsgReq", "bite_im.GetHistoryMsgRsp"},
        {"GetRecentMsg", "bite_im.GetRecentMsgReq", "bite_im.GetRecentMsgRsp"},
        {"MsgSearch", "bite_im.MsgSearchReq", "bite_im.MsgSearchRsp"},
    }};

    for (int index = 0; index < service_descriptor->method_count(); ++index) {
        const auto* method_descriptor = service_descriptor->method(index);
        const auto& expected = expected_methods[static_cast<std::size_t>(index)];
        ASSERT_NE(method_descriptor, nullptr);
        EXPECT_EQ(method_descriptor->name(), expected.method_name);
        EXPECT_EQ(method_descriptor->input_type()->full_name(), expected.input_type_name);
        EXPECT_EQ(method_descriptor->output_type()->full_name(), expected.output_type_name);
    }
} // PreservesPackageImportAndThreeRpcMethodSignatures：验证课程包名、公共协议依赖以及三个消息查询 RPC 的顺序和输入输出类型保持稳定

TEST(MessageProtoContractTest, PreservesTwentyNineFieldNumbersTypesAndShapes) {
    const auto* history_request = bite_im::GetHistoryMsgReq::descriptor();
    const auto* history_response = bite_im::GetHistoryMsgRsp::descriptor();
    const auto* recent_request = bite_im::GetRecentMsgReq::descriptor();
    const auto* recent_response = bite_im::GetRecentMsgRsp::descriptor();
    const auto* search_request = bite_im::MsgSearchReq::descriptor();
    const auto* search_response = bite_im::MsgSearchRsp::descriptor();

    ASSERT_NE(history_request, nullptr);
    ASSERT_NE(history_response, nullptr);
    ASSERT_NE(recent_request, nullptr);
    ASSERT_NE(recent_response, nullptr);
    ASSERT_NE(search_request, nullptr);
    ASSERT_NE(search_response, nullptr);
    ASSERT_EQ(history_request->field_count(), 6);
    ASSERT_EQ(history_response->field_count(), 4);
    ASSERT_EQ(recent_request->field_count(), 6);
    ASSERT_EQ(recent_response->field_count(), 4);
    ASSERT_EQ(search_request->field_count(), 5);
    ASSERT_EQ(search_response->field_count(), 4);

    struct ExpectedField {
        const google::protobuf::Descriptor* message;
        const char* field_name;
        int field_number;
        google::protobuf::FieldDescriptor::Type field_type;
        bool repeated;
        bool proto3_optional;
        const char* message_type_name;
    };

    const std::array<ExpectedField, 29> expected_fields{{
        {history_request, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {history_request, "chat_session_id", 2,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {history_request, "start_time", 3,
         google::protobuf::FieldDescriptor::TYPE_INT64, false, false, nullptr},
        {history_request, "over_time", 4,
         google::protobuf::FieldDescriptor::TYPE_INT64, false, false, nullptr},
        {history_request, "user_id", 5,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {history_request, "session_id", 6,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {history_response, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {history_response, "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false, false, nullptr},
        {history_response, "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {history_response, "msg_list", 4,
         google::protobuf::FieldDescriptor::TYPE_MESSAGE, true, false,
         "bite_im.MessageInfo"},
        {recent_request, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {recent_request, "chat_session_id", 2,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {recent_request, "msg_count", 3,
         google::protobuf::FieldDescriptor::TYPE_INT64, false, false, nullptr},
        {recent_request, "cur_time", 4,
         google::protobuf::FieldDescriptor::TYPE_INT64, false, true, nullptr},
        {recent_request, "user_id", 5,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {recent_request, "session_id", 6,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {recent_response, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {recent_response, "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false, false, nullptr},
        {recent_response, "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {recent_response, "msg_list", 4,
         google::protobuf::FieldDescriptor::TYPE_MESSAGE, true, false,
         "bite_im.MessageInfo"},
        {search_request, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {search_request, "user_id", 2,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {search_request, "session_id", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, true, nullptr},
        {search_request, "chat_session_id", 4,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {search_request, "search_key", 5,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {search_response, "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {search_response, "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false, false, nullptr},
        {search_response, "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, false, false, nullptr},
        {search_response, "msg_list", 4,
         google::protobuf::FieldDescriptor::TYPE_MESSAGE, true, false,
         "bite_im.MessageInfo"},
    }};

    int optional_count = 0;
    int repeated_count = 0;
    for (const auto& expected : expected_fields) {
        const auto* field = expected.message->FindFieldByName(expected.field_name);
        ASSERT_NE(field, nullptr) << expected.message->full_name() << '.' << expected.field_name;
        EXPECT_EQ(field->number(), expected.field_number);
        EXPECT_EQ(field->type(), expected.field_type);
        EXPECT_EQ(field->is_repeated(), expected.repeated);
        EXPECT_FALSE(field->is_map());

        google::protobuf::FieldDescriptorProto field_proto;
        field->CopyTo(&field_proto);
        EXPECT_EQ(field_proto.proto3_optional(), expected.proto3_optional);

        if (expected.message_type_name != nullptr) {
            ASSERT_NE(field->message_type(), nullptr);
            EXPECT_EQ(field->message_type()->full_name(), expected.message_type_name);
        } else {
            EXPECT_EQ(field->message_type(), nullptr);
        }

        optional_count += field_proto.proto3_optional() ? 1 : 0;
        repeated_count += field->is_repeated() ? 1 : 0;
    }

    EXPECT_EQ(optional_count, 7);
    EXPECT_EQ(repeated_count, 3);
} // PreservesTwentyNineFieldNumbersTypesAndShapes：验证六个消息共二十九个字段的编号、类型、optional、repeated 和公共消息类型保持稳定

TEST(MessageProtoContractTest, DistinguishesSevenOptionalFieldsFromExplicitDefaults) {
    bite_im::GetHistoryMsgReq history_request;
    EXPECT_FALSE(history_request.has_user_id());
    EXPECT_FALSE(history_request.has_session_id());
    history_request.set_user_id("");
    history_request.set_session_id("");
    EXPECT_TRUE(history_request.has_user_id());
    EXPECT_TRUE(history_request.has_session_id());

    std::string history_payload;
    ASSERT_TRUE(history_request.SerializeToString(&history_payload));
    bite_im::GetHistoryMsgReq parsed_history_request;
    ASSERT_TRUE(parsed_history_request.ParseFromString(history_payload));
    EXPECT_TRUE(parsed_history_request.has_user_id());
    EXPECT_TRUE(parsed_history_request.has_session_id());
    EXPECT_TRUE(parsed_history_request.user_id().empty());
    EXPECT_TRUE(parsed_history_request.session_id().empty());

    bite_im::GetRecentMsgReq recent_request;
    EXPECT_FALSE(recent_request.has_cur_time());
    EXPECT_FALSE(recent_request.has_user_id());
    EXPECT_FALSE(recent_request.has_session_id());
    recent_request.set_cur_time(0);
    recent_request.set_user_id("");
    recent_request.set_session_id("");
    EXPECT_TRUE(recent_request.has_cur_time());
    EXPECT_TRUE(recent_request.has_user_id());
    EXPECT_TRUE(recent_request.has_session_id());

    std::string recent_payload;
    ASSERT_TRUE(recent_request.SerializeToString(&recent_payload));
    bite_im::GetRecentMsgReq parsed_recent_request;
    ASSERT_TRUE(parsed_recent_request.ParseFromString(recent_payload));
    EXPECT_TRUE(parsed_recent_request.has_cur_time());
    EXPECT_TRUE(parsed_recent_request.has_user_id());
    EXPECT_TRUE(parsed_recent_request.has_session_id());
    EXPECT_EQ(parsed_recent_request.cur_time(), 0);
    EXPECT_TRUE(parsed_recent_request.user_id().empty());
    EXPECT_TRUE(parsed_recent_request.session_id().empty());

    bite_im::MsgSearchReq search_request;
    EXPECT_FALSE(search_request.has_user_id());
    EXPECT_FALSE(search_request.has_session_id());
    search_request.set_user_id("");
    search_request.set_session_id("");

    std::string search_payload;
    ASSERT_TRUE(search_request.SerializeToString(&search_payload));
    bite_im::MsgSearchReq parsed_search_request;
    ASSERT_TRUE(parsed_search_request.ParseFromString(search_payload));
    EXPECT_TRUE(parsed_search_request.has_user_id());
    EXPECT_TRUE(parsed_search_request.has_session_id());
    EXPECT_TRUE(parsed_search_request.user_id().empty());
    EXPECT_TRUE(parsed_search_request.session_id().empty());
} // DistinguishesSevenOptionalFieldsFromExplicitDefaults：验证七个 optional 身份与游标字段都能区分未设置和显式默认值

TEST(MessageProtoContractTest, RoundTripsHistoryRecentAndSearchRequests) {
    bite_im::GetHistoryMsgReq history_request;
    history_request.set_request_id("history-request-1");
    history_request.set_chat_session_id("chat-session-1");
    history_request.set_start_time(1'700'000'000);
    history_request.set_over_time(1'700'000'600);
    history_request.set_session_id("login-session-1");

    std::string history_payload;
    ASSERT_TRUE(history_request.SerializeToString(&history_payload));
    bite_im::GetHistoryMsgReq parsed_history_request;
    ASSERT_TRUE(parsed_history_request.ParseFromString(history_payload));
    EXPECT_EQ(parsed_history_request.request_id(), "history-request-1");
    EXPECT_EQ(parsed_history_request.chat_session_id(), "chat-session-1");
    EXPECT_EQ(parsed_history_request.start_time(), 1'700'000'000);
    EXPECT_EQ(parsed_history_request.over_time(), 1'700'000'600);
    EXPECT_FALSE(parsed_history_request.has_user_id());
    ASSERT_TRUE(parsed_history_request.has_session_id());
    EXPECT_EQ(parsed_history_request.session_id(), "login-session-1");

    bite_im::GetRecentMsgReq recent_request;
    recent_request.set_request_id("recent-request-1");
    recent_request.set_chat_session_id("chat-session-1");
    recent_request.set_msg_count(50);
    recent_request.set_cur_time(1'700'000'600);
    recent_request.set_user_id("user-1001");

    std::string recent_payload;
    ASSERT_TRUE(recent_request.SerializeToString(&recent_payload));
    bite_im::GetRecentMsgReq parsed_recent_request;
    ASSERT_TRUE(parsed_recent_request.ParseFromString(recent_payload));
    EXPECT_EQ(parsed_recent_request.request_id(), "recent-request-1");
    EXPECT_EQ(parsed_recent_request.chat_session_id(), "chat-session-1");
    EXPECT_EQ(parsed_recent_request.msg_count(), 50);
    ASSERT_TRUE(parsed_recent_request.has_cur_time());
    EXPECT_EQ(parsed_recent_request.cur_time(), 1'700'000'600);
    ASSERT_TRUE(parsed_recent_request.has_user_id());
    EXPECT_EQ(parsed_recent_request.user_id(), "user-1001");
    EXPECT_FALSE(parsed_recent_request.has_session_id());

    bite_im::MsgSearchReq search_request;
    search_request.set_request_id("search-request-1");
    search_request.set_session_id("login-session-1");
    search_request.set_chat_session_id("chat-session-1");
    search_request.set_search_key("项目进度");

    std::string search_payload;
    ASSERT_TRUE(search_request.SerializeToString(&search_payload));
    bite_im::MsgSearchReq parsed_search_request;
    ASSERT_TRUE(parsed_search_request.ParseFromString(search_payload));
    EXPECT_EQ(parsed_search_request.request_id(), "search-request-1");
    EXPECT_FALSE(parsed_search_request.has_user_id());
    ASSERT_TRUE(parsed_search_request.has_session_id());
    EXPECT_EQ(parsed_search_request.session_id(), "login-session-1");
    EXPECT_EQ(parsed_search_request.chat_session_id(), "chat-session-1");
    EXPECT_EQ(parsed_search_request.search_key(), "项目进度");
} // RoundTripsHistoryRecentAndSearchRequests：验证历史、最近和关键词搜索三类请求的正常字段能够完整往返

TEST(MessageProtoContractTest, RoundTripsEmptyPopulatedAndFailedResponses) {
    bite_im::GetHistoryMsgRsp empty_history_response;
    empty_history_response.set_request_id("history-empty-1");
    empty_history_response.set_success(true);

    std::string empty_history_payload;
    ASSERT_TRUE(empty_history_response.SerializeToString(&empty_history_payload));
    bite_im::GetHistoryMsgRsp parsed_empty_history_response;
    ASSERT_TRUE(parsed_empty_history_response.ParseFromString(empty_history_payload));
    EXPECT_EQ(parsed_empty_history_response.request_id(), "history-empty-1");
    EXPECT_TRUE(parsed_empty_history_response.success());
    EXPECT_TRUE(parsed_empty_history_response.errmsg().empty());
    EXPECT_EQ(parsed_empty_history_response.msg_list_size(), 0);

    const char file_bytes[]{
        static_cast<char>(0x41),
        static_cast<char>(0x00),
        static_cast<char>(0x42),
        static_cast<char>(0xFF)};
    const std::string file_content(file_bytes, sizeof(file_bytes));

    bite_im::MessageInfo text_message;
    text_message.set_message_id("message-text-1");
    text_message.set_chat_session_id("chat-session-1");
    text_message.set_timestamp(1'700'000'001);
    text_message.mutable_sender()->set_user_id("user-1001");
    text_message.mutable_message()->set_message_type(bite_im::STRING);
    text_message.mutable_message()->mutable_string_message()->set_content("hello");

    bite_im::MessageInfo file_message;
    file_message.set_message_id("message-file-1");
    file_message.set_chat_session_id("chat-session-1");
    file_message.set_timestamp(1'700'000'002);
    file_message.mutable_sender()->set_user_id("user-1002");
    file_message.mutable_message()->set_message_type(bite_im::FILE);
    auto* file_data = file_message.mutable_message()->mutable_file_message();
    file_data->set_file_id("file-1001");
    file_data->set_file_size(static_cast<std::int64_t>(file_content.size()));
    file_data->set_file_name("sample.bin");
    file_data->set_file_contents(file_content);

    bite_im::GetRecentMsgRsp populated_recent_response;
    populated_recent_response.set_request_id("recent-populated-1");
    populated_recent_response.set_success(true);
    populated_recent_response.add_msg_list()->CopyFrom(text_message);
    populated_recent_response.add_msg_list()->CopyFrom(file_message);
    populated_recent_response.add_msg_list()->CopyFrom(text_message);

    std::string populated_recent_payload;
    ASSERT_TRUE(populated_recent_response.SerializeToString(&populated_recent_payload));
    bite_im::GetRecentMsgRsp parsed_populated_recent_response;
    ASSERT_TRUE(parsed_populated_recent_response.ParseFromString(populated_recent_payload));
    EXPECT_EQ(parsed_populated_recent_response.request_id(), "recent-populated-1");
    EXPECT_TRUE(parsed_populated_recent_response.success());
    EXPECT_TRUE(parsed_populated_recent_response.errmsg().empty());
    ASSERT_EQ(parsed_populated_recent_response.msg_list_size(), 3);
    EXPECT_EQ(parsed_populated_recent_response.msg_list(0).message_id(), "message-text-1");
    EXPECT_EQ(parsed_populated_recent_response.msg_list(1).message_id(), "message-file-1");
    EXPECT_EQ(parsed_populated_recent_response.msg_list(2).message_id(), "message-text-1");
    EXPECT_TRUE(parsed_populated_recent_response.msg_list(0).has_sender());
    EXPECT_TRUE(parsed_populated_recent_response.msg_list(0).has_message());
    EXPECT_TRUE(parsed_populated_recent_response.msg_list(1).has_sender());
    EXPECT_TRUE(parsed_populated_recent_response.msg_list(1).has_message());
    EXPECT_EQ(parsed_populated_recent_response.msg_list(0).message().message_type(),
              bite_im::STRING);
    EXPECT_EQ(parsed_populated_recent_response.msg_list(0).message().msg_content_case(),
              bite_im::MessageContent::kStringMessage);
    EXPECT_EQ(parsed_populated_recent_response.msg_list(0).message()
                  .string_message().content(),
              "hello");
    EXPECT_EQ(parsed_populated_recent_response.msg_list(1).message().message_type(),
              bite_im::FILE);
    EXPECT_EQ(parsed_populated_recent_response.msg_list(1).message().msg_content_case(),
              bite_im::MessageContent::kFileMessage);
    const auto& parsed_file =
        parsed_populated_recent_response.msg_list(1).message().file_message();
    EXPECT_TRUE(parsed_file.has_file_id());
    EXPECT_TRUE(parsed_file.has_file_size());
    EXPECT_TRUE(parsed_file.has_file_name());
    EXPECT_TRUE(parsed_file.has_file_contents());
    EXPECT_EQ(parsed_file.file_id(), "file-1001");
    EXPECT_EQ(parsed_file.file_size(), static_cast<std::int64_t>(file_content.size()));
    EXPECT_EQ(parsed_file.file_name(), "sample.bin");
    EXPECT_EQ(parsed_file.file_contents(), file_content);

    bite_im::MsgSearchRsp failed_search_response;
    failed_search_response.set_request_id("search-failure-1");
    failed_search_response.set_success(false);
    failed_search_response.set_errmsg("search backend unavailable");

    std::string failed_search_payload;
    ASSERT_TRUE(failed_search_response.SerializeToString(&failed_search_payload));
    bite_im::MsgSearchRsp parsed_failed_search_response;
    ASSERT_TRUE(parsed_failed_search_response.ParseFromString(failed_search_payload));
    EXPECT_EQ(parsed_failed_search_response.request_id(), "search-failure-1");
    EXPECT_FALSE(parsed_failed_search_response.success());
    EXPECT_EQ(parsed_failed_search_response.errmsg(), "search backend unavailable");
    EXPECT_EQ(parsed_failed_search_response.msg_list_size(), 0);
} // RoundTripsEmptyPopulatedAndFailedResponses：验证成功空列表、保留插入顺序和重复项的二进制消息列表以及正常失败响应都能完整往返

TEST(MessageProtoContractTest, EncodesCombinationsThatRequireBusinessValidation) {
    bite_im::GetHistoryMsgReq reversed_history_request;
    reversed_history_request.set_request_id("history-invalid-1");
    reversed_history_request.set_start_time(200);
    reversed_history_request.set_over_time(100);

    std::string reversed_history_payload;
    ASSERT_TRUE(reversed_history_request.SerializeToString(&reversed_history_payload));
    bite_im::GetHistoryMsgReq parsed_reversed_history_request;
    ASSERT_TRUE(parsed_reversed_history_request.ParseFromString(reversed_history_payload));
    EXPECT_TRUE(parsed_reversed_history_request.chat_session_id().empty());
    EXPECT_GT(parsed_reversed_history_request.start_time(),
              parsed_reversed_history_request.over_time());

    const std::array<std::int64_t, 3> invalid_counts{{
        0,
        -1,
        std::numeric_limits<std::int64_t>::max(),
    }};
    for (const auto invalid_count : invalid_counts) {
        bite_im::GetRecentMsgReq recent_request;
        recent_request.set_request_id("recent-invalid-count");
        recent_request.set_msg_count(invalid_count);

        std::string recent_payload;
        ASSERT_TRUE(recent_request.SerializeToString(&recent_payload));
        bite_im::GetRecentMsgReq parsed_recent_request;
        ASSERT_TRUE(parsed_recent_request.ParseFromString(recent_payload));
        EXPECT_EQ(parsed_recent_request.msg_count(), invalid_count);
    }

    bite_im::MsgSearchReq empty_search_request;
    empty_search_request.set_request_id("search-empty-1");
    empty_search_request.set_chat_session_id("");
    empty_search_request.set_search_key("");

    std::string empty_search_payload;
    ASSERT_TRUE(empty_search_request.SerializeToString(&empty_search_payload));
    bite_im::MsgSearchReq parsed_empty_search_request;
    ASSERT_TRUE(parsed_empty_search_request.ParseFromString(empty_search_payload));
    EXPECT_TRUE(parsed_empty_search_request.chat_session_id().empty());
    EXPECT_TRUE(parsed_empty_search_request.search_key().empty());

    bite_im::GetHistoryMsgRsp success_with_error;
    success_with_error.set_request_id("history-contradiction-1");
    success_with_error.set_success(true);
    success_with_error.set_errmsg("error despite success");

    std::string success_with_error_payload;
    ASSERT_TRUE(success_with_error.SerializeToString(&success_with_error_payload));
    bite_im::GetHistoryMsgRsp parsed_success_with_error;
    ASSERT_TRUE(parsed_success_with_error.ParseFromString(success_with_error_payload));
    EXPECT_TRUE(parsed_success_with_error.success());
    EXPECT_EQ(parsed_success_with_error.errmsg(), "error despite success");

    bite_im::MsgSearchRsp failure_with_message;
    failure_with_message.set_request_id("search-contradiction-1");
    failure_with_message.set_success(false);
    failure_with_message.add_msg_list()->set_message_id("unexpected-message");

    std::string failure_with_message_payload;
    ASSERT_TRUE(failure_with_message.SerializeToString(&failure_with_message_payload));
    bite_im::MsgSearchRsp parsed_failure_with_message;
    ASSERT_TRUE(parsed_failure_with_message.ParseFromString(failure_with_message_payload));
    EXPECT_FALSE(parsed_failure_with_message.success());
    ASSERT_EQ(parsed_failure_with_message.msg_list_size(), 1);
    EXPECT_EQ(parsed_failure_with_message.msg_list(0).message_id(), "unexpected-message");
} // EncodesCombinationsThatRequireBusinessValidation：验证反向时间、非法数量、空查询字段和矛盾响应仍可编码并须由业务层拒绝

TEST(MessageProtoContractTest, RejectsTruncatedNestedMessageListPayload) {
    const char image_bytes[]{
        static_cast<char>(0x00),
        static_cast<char>(0x01),
        static_cast<char>(0x02),
        static_cast<char>(0xFF)};

    bite_im::MsgSearchRsp response;
    response.set_request_id("search-truncated-1");
    response.set_success(true);
    auto* message = response.add_msg_list();
    message->set_message_id("message-image-1");
    message->set_chat_session_id("chat-session-1");
    message->mutable_message()->set_message_type(bite_im::IMAGE);
    message->mutable_message()->mutable_image_message()->set_image_content(
        std::string(image_bytes, sizeof(image_bytes)));

    std::string payload;
    ASSERT_TRUE(response.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::MsgSearchRsp parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNestedMessageListPayload：验证含非空二进制正文的嵌套消息列表被截断后进入 Protobuf 解析失败路径

} // namespace
