#include "base.pb.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace {

TEST(BaseProtoTest, PreservesCourseFieldNumbersAndEnumValues) {
    const auto* user_descriptor = bite_im::UserInfo::descriptor();
    const auto* message_descriptor = bite_im::MessageInfo::descriptor();
    const auto* content_descriptor = bite_im::MessageContent::descriptor();
    const auto* message_type_descriptor = bite_im::MessageType_descriptor();

    ASSERT_NE(user_descriptor, nullptr);
    ASSERT_NE(message_descriptor, nullptr);
    ASSERT_NE(content_descriptor, nullptr);
    ASSERT_NE(message_type_descriptor, nullptr);

    const auto* user_id_field = user_descriptor->FindFieldByName("user_id");
    const auto* avatar_field = user_descriptor->FindFieldByName("avatar");
    const auto* message_id_field = message_descriptor->FindFieldByName("message_id");
    const auto* message_field = message_descriptor->FindFieldByName("message");
    const auto* string_message_field = content_descriptor->FindFieldByName("string_message");
    const auto* image_message_field = content_descriptor->FindFieldByName("image_message");

    ASSERT_NE(user_id_field, nullptr);
    ASSERT_NE(avatar_field, nullptr);
    ASSERT_NE(message_id_field, nullptr);
    ASSERT_NE(message_field, nullptr);
    ASSERT_NE(string_message_field, nullptr);
    ASSERT_NE(image_message_field, nullptr);

    EXPECT_EQ(user_id_field->number(), 1);
    EXPECT_EQ(avatar_field->number(), 5);
    EXPECT_EQ(message_id_field->number(), 1);
    EXPECT_EQ(message_field->number(), 5);
    EXPECT_EQ(string_message_field->number(), 2);
    EXPECT_EQ(image_message_field->number(), 5);

    ASSERT_NE(message_type_descriptor->FindValueByName("STRING"), nullptr);
    ASSERT_NE(message_type_descriptor->FindValueByName("IMAGE"), nullptr);
    ASSERT_NE(message_type_descriptor->FindValueByName("FILE"), nullptr);
    ASSERT_NE(message_type_descriptor->FindValueByName("SPEECH"), nullptr);
    EXPECT_EQ(message_type_descriptor->FindValueByName("STRING")->number(), 0);
    EXPECT_EQ(message_type_descriptor->FindValueByName("IMAGE")->number(), 1);
    EXPECT_EQ(message_type_descriptor->FindValueByName("FILE")->number(), 2);
    EXPECT_EQ(message_type_descriptor->FindValueByName("SPEECH")->number(), 3);
} // PreservesCourseFieldNumbersAndEnumValues：验证课程公共协议的字段编号和枚举值不会被意外改动

TEST(BaseProtoTest, RoundTripsUserInfoWithBinaryAvatar) {
    const char avatar_bytes[] = {
        static_cast<char>(0x00),
        static_cast<char>(0x01),
        static_cast<char>(0x7F),
        static_cast<char>(0xFF)};
    const std::string avatar(avatar_bytes, sizeof(avatar_bytes));

    bite_im::UserInfo user;
    user.set_user_id("user-1001");
    user.set_nickname("flame");
    user.set_description("C++ learner");
    user.set_phone("13800000000");
    user.set_avatar(avatar);

    std::string payload;
    ASSERT_TRUE(user.SerializeToString(&payload));

    bite_im::UserInfo parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.user_id(), user.user_id());
    EXPECT_EQ(parsed.nickname(), user.nickname());
    EXPECT_EQ(parsed.description(), user.description());
    EXPECT_EQ(parsed.phone(), user.phone());
    EXPECT_EQ(parsed.avatar(), avatar);
} // RoundTripsUserInfoWithBinaryAvatar：验证用户资料和包含零字节的头像能够完整序列化往返

TEST(BaseProtoTest, DistinguishesAbsentOptionalFieldsFromDefaultValues) {
    bite_im::ChatSessionInfo session;
    EXPECT_FALSE(session.has_single_chat_friend_id());
    EXPECT_FALSE(session.has_prev_message());
    EXPECT_FALSE(session.has_avatar());

    session.set_single_chat_friend_id("");
    session.set_avatar("");
    session.mutable_prev_message()->set_message_id("message-1");

    EXPECT_TRUE(session.has_single_chat_friend_id());
    EXPECT_TRUE(session.has_prev_message());
    EXPECT_TRUE(session.has_avatar());
    EXPECT_TRUE(session.single_chat_friend_id().empty());
    EXPECT_TRUE(session.avatar().empty());

    bite_im::FileMessageInfo file;
    EXPECT_FALSE(file.has_file_size());
    EXPECT_FALSE(file.has_file_name());

    file.set_file_size(0);
    file.set_file_name("");

    EXPECT_TRUE(file.has_file_size());
    EXPECT_TRUE(file.has_file_name());
    EXPECT_EQ(file.file_size(), 0);
    EXPECT_TRUE(file.file_name().empty());
} // DistinguishesAbsentOptionalFieldsFromDefaultValues：验证 optional 能区分未设置字段与显式设置的空值或零值

TEST(BaseProtoTest, ReplacesPreviousOneofPayloadWhenNewPayloadIsSet) {
    bite_im::MessageContent content;
    content.set_message_type(bite_im::IMAGE);
    content.mutable_image_message()->set_file_id("image-1");

    EXPECT_EQ(content.msg_content_case(), bite_im::MessageContent::kImageMessage);
    EXPECT_TRUE(content.has_image_message());

    content.set_message_type(bite_im::STRING);
    content.mutable_string_message()->set_content("hello");

    EXPECT_EQ(content.msg_content_case(), bite_im::MessageContent::kStringMessage);
    EXPECT_TRUE(content.has_string_message());
    EXPECT_FALSE(content.has_image_message());
    EXPECT_EQ(content.string_message().content(), "hello");
} // ReplacesPreviousOneofPayloadWhenNewPayloadIsSet：验证设置新的 oneof 正文会自动清除旧正文

TEST(BaseProtoTest, KeepsDiscriminatorIndependentFromOneofPayload) {
    bite_im::MessageContent content;
    EXPECT_EQ(content.message_type(), bite_im::STRING);
    EXPECT_EQ(content.msg_content_case(), bite_im::MessageContent::MSG_CONTENT_NOT_SET);

    content.set_message_type(bite_im::IMAGE);
    content.mutable_string_message()->set_content("mismatched");

    EXPECT_EQ(content.message_type(), bite_im::IMAGE);
    EXPECT_EQ(content.msg_content_case(), bite_im::MessageContent::kStringMessage);
} // KeepsDiscriminatorIndependentFromOneofPayload：记录 message_type 与 oneof 不会自动保持一致并要求业务层后续校验

TEST(BaseProtoTest, RoundTripsNestedMessageAndSession) {
    bite_im::MessageInfo message;
    message.set_message_id("message-1001");
    message.set_chat_session_id("session-1001");
    message.set_timestamp(1'700'000'000);
    message.mutable_sender()->set_user_id("user-1001");
    message.mutable_sender()->set_nickname("flame");
    message.mutable_message()->set_message_type(bite_im::STRING);
    message.mutable_message()->mutable_string_message()->set_content("hello");

    bite_im::ChatSessionInfo session;
    session.set_single_chat_friend_id("user-1002");
    session.set_chat_session_id("session-1001");
    session.set_chat_session_name("single chat");
    session.mutable_prev_message()->CopyFrom(message);

    std::string payload;
    ASSERT_TRUE(session.SerializeToString(&payload));

    bite_im::ChatSessionInfo parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    ASSERT_TRUE(parsed.has_prev_message());
    EXPECT_EQ(parsed.prev_message().message_id(), "message-1001");
    EXPECT_EQ(parsed.prev_message().timestamp(), 1'700'000'000);
    EXPECT_EQ(parsed.prev_message().sender().nickname(), "flame");
    EXPECT_EQ(
        parsed.prev_message().message().msg_content_case(),
        bite_im::MessageContent::kStringMessage);
    EXPECT_EQ(
        parsed.prev_message().message().string_message().content(),
        "hello");
} // RoundTripsNestedMessageAndSession：验证会话、完整消息、发送者和正文的嵌套结构能够序列化往返

TEST(BaseProtoTest, RoundTripsFilePayloadWithEmbeddedNullBytes) {
    const std::string file_bytes("A\0B\0C", 5);

    bite_im::FileUploadData upload;
    upload.set_file_name("sample.bin");
    upload.set_file_size(static_cast<std::int64_t>(file_bytes.size()));
    upload.set_file_content(file_bytes);

    std::string payload;
    ASSERT_TRUE(upload.SerializeToString(&payload));

    bite_im::FileUploadData parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.file_name(), "sample.bin");
    EXPECT_EQ(parsed.file_size(), 5);
    EXPECT_EQ(parsed.file_content(), file_bytes);
} // RoundTripsFilePayloadWithEmbeddedNullBytes：验证文件大小和包含零字节的二进制内容不会被字符串结尾截断

TEST(BaseProtoTest, RejectsTruncatedNestedPayload) {
    bite_im::MessageInfo message;
    message.set_message_id("message-1001");
    message.set_chat_session_id("session-1001");
    message.mutable_message()->set_message_type(bite_im::STRING);
    message.mutable_message()->mutable_string_message()->set_content("payload");

    std::string payload;
    ASSERT_TRUE(message.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::MessageInfo parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNestedPayload：验证被截断的嵌套消息会走 Protobuf 解析失败路径

} // namespace
