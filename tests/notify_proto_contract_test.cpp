#include "notify.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.pb.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

TEST(NotifyProtoContractTest, PreservesSchemaOptionalAndOneofTags) {
    const auto* file_descriptor = bite_im::NotifyMessage::descriptor()->file();
    ASSERT_NE(file_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_TRUE(file_descriptor->options().cc_generic_services());
    ASSERT_EQ(file_descriptor->dependency_count(), 1);
    EXPECT_EQ(file_descriptor->dependency(0)->name(), "base.proto");
    EXPECT_EQ(file_descriptor->message_type_count(), 6);
    EXPECT_EQ(file_descriptor->enum_type_count(), 1);
    EXPECT_EQ(file_descriptor->service_count(), 0);

    int field_count = 0;
    int optional_count = 0;
    int repeated_count = 0;
    for (int message_index = 0; message_index < file_descriptor->message_type_count();
         ++message_index) {
        const auto* message = file_descriptor->message_type(message_index);
        ASSERT_NE(message, nullptr);
        for (int field_index = 0; field_index < message->field_count(); ++field_index) {
            const auto* field = message->field(field_index);
            ASSERT_NE(field, nullptr);
            ++field_count;
            repeated_count += field->is_repeated() ? 1 : 0;
            EXPECT_FALSE(field->is_map());

            google::protobuf::FieldDescriptorProto field_proto;
            field->CopyTo(&field_proto);
            optional_count += field_proto.proto3_optional() ? 1 : 0;
        }
    }
    EXPECT_EQ(field_count, 13);
    EXPECT_EQ(optional_count, 1);
    EXPECT_EQ(repeated_count, 0);

    const auto* notify_descriptor = bite_im::NotifyMessage::descriptor();
    const auto* event_id = notify_descriptor->FindFieldByName("notify_event_id");
    const auto* notify_type_field = notify_descriptor->FindFieldByName("notify_type");
    const auto* remarks = notify_descriptor->FindOneofByName("notify_remarks");
    ASSERT_NE(event_id, nullptr);
    ASSERT_NE(notify_type_field, nullptr);
    ASSERT_NE(remarks, nullptr);
    EXPECT_EQ(event_id->number(), 1);
    EXPECT_EQ(notify_type_field->number(), 2);
    ASSERT_NE(notify_type_field->enum_type(), nullptr);
    EXPECT_EQ(notify_type_field->enum_type()->full_name(), "bite_im.NotifyType");
    google::protobuf::FieldDescriptorProto event_id_proto;
    event_id->CopyTo(&event_id_proto);
    EXPECT_TRUE(event_id_proto.proto3_optional());
    ASSERT_EQ(remarks->field_count(), 5);

    struct ExpectedRemark {
        const char* name;
        int number;
        const char* message_type;
    };
    const std::array<ExpectedRemark, 5> expected_remarks{{
        {"friend_add_apply", 3, "bite_im.NotifyFriendAddApply"},
        {"friend_process_result", 4, "bite_im.NotifyFriendAddProcess"},
        {"new_chat_session_info", 5, "bite_im.NotifyNewChatSession"},
        {"new_message_info", 6, "bite_im.NotifyNewMessage"},
        {"friend_remove", 7, "bite_im.NotifyFriendRemove"},
    }};
    for (const auto& expected : expected_remarks) {
        const auto* field = notify_descriptor->FindFieldByName(expected.name);
        ASSERT_NE(field, nullptr);
        EXPECT_EQ(field->number(), expected.number);
        EXPECT_EQ(field->containing_oneof(), remarks);
        ASSERT_NE(field->message_type(), nullptr);
        EXPECT_EQ(field->message_type()->full_name(), expected.message_type);
    }

    struct ExpectedPayloadField {
        const char* message;
        const char* field;
        int number;
        google::protobuf::FieldDescriptor::CppType cpp_type;
        const char* message_type;
    };
    const std::array<ExpectedPayloadField, 6> expected_payload_fields{{
        {"NotifyFriendAddApply", "user_info", 1,
         google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE, "bite_im.UserInfo"},
        {"NotifyFriendAddProcess", "agree", 1,
         google::protobuf::FieldDescriptor::CPPTYPE_BOOL, nullptr},
        {"NotifyFriendAddProcess", "user_info", 2,
         google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE, "bite_im.UserInfo"},
        {"NotifyFriendRemove", "user_id", 1,
         google::protobuf::FieldDescriptor::CPPTYPE_STRING, nullptr},
        {"NotifyNewChatSession", "chat_session_info", 1,
         google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE, "bite_im.ChatSessionInfo"},
        {"NotifyNewMessage", "message_info", 1,
         google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE, "bite_im.MessageInfo"},
    }};
    for (const auto& expected : expected_payload_fields) {
        const auto* message = file_descriptor->FindMessageTypeByName(expected.message);
        ASSERT_NE(message, nullptr);
        const auto* field = message->FindFieldByName(expected.field);
        ASSERT_NE(field, nullptr);
        EXPECT_EQ(field->number(), expected.number);
        EXPECT_EQ(field->cpp_type(), expected.cpp_type);
        if (expected.message_type != nullptr) {
            ASSERT_NE(field->message_type(), nullptr);
            EXPECT_EQ(field->message_type()->full_name(), expected.message_type);
        }
    }

    const auto* notify_type = file_descriptor->enum_type(0);
    ASSERT_NE(notify_type, nullptr);
    const std::array<const char*, 5> expected_enum_names{{
        "FRIEND_ADD_APPLY_NOTIFY",
        "FRIEND_ADD_PROCESS_NOTIFY",
        "CHAT_SESSION_CREATE_NOTIFY",
        "CHAT_MESSAGE_NOTIFY",
        "FRIEND_REMOVE_NOTIFY",
    }};
    ASSERT_EQ(notify_type->value_count(), static_cast<int>(expected_enum_names.size()));
    for (std::size_t index = 0; index < expected_enum_names.size(); ++index) {
        const auto* value = notify_type->value(static_cast<int>(index));
        ASSERT_NE(value, nullptr);
        EXPECT_EQ(value->name(), expected_enum_names[index]);
        EXPECT_EQ(value->number(), static_cast<int>(index));
    }
} // PreservesSchemaOptionalAndOneofTags：锁定通知协议的消息统计、枚举编号、可选字段和五个 oneof 标签

TEST(NotifyProtoContractTest, RoundTripsFiveNotificationBranchesAndPresence) {
    bite_im::NotifyMessage apply;
    apply.set_notify_event_id("");
    apply.set_notify_type(bite_im::FRIEND_ADD_APPLY_NOTIFY);
    apply.mutable_friend_add_apply()->mutable_user_info()->set_user_id("applicant-1");
    std::string payload;
    ASSERT_TRUE(apply.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_apply;
    ASSERT_TRUE(parsed_apply.ParseFromString(payload));
    EXPECT_TRUE(parsed_apply.has_notify_event_id());
    EXPECT_TRUE(parsed_apply.notify_event_id().empty());
    EXPECT_EQ(parsed_apply.notify_remarks_case(), bite_im::NotifyMessage::kFriendAddApply);
    EXPECT_EQ(parsed_apply.friend_add_apply().user_info().user_id(), "applicant-1");

    bite_im::NotifyMessage process;
    process.set_notify_type(bite_im::FRIEND_ADD_PROCESS_NOTIFY);
    process.mutable_friend_process_result()->set_agree(true);
    process.mutable_friend_process_result()->mutable_user_info()->set_user_id("processor-1");
    ASSERT_TRUE(process.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_process;
    ASSERT_TRUE(parsed_process.ParseFromString(payload));
    EXPECT_FALSE(parsed_process.has_notify_event_id());
    EXPECT_EQ(parsed_process.notify_remarks_case(),
              bite_im::NotifyMessage::kFriendProcessResult);
    EXPECT_TRUE(parsed_process.friend_process_result().agree());

    bite_im::NotifyMessage session;
    session.set_notify_type(bite_im::CHAT_SESSION_CREATE_NOTIFY);
    auto* session_info = session.mutable_new_chat_session_info()->mutable_chat_session_info();
    session_info->set_chat_session_id("session-1");
    session_info->set_chat_session_name("group chat");
    ASSERT_TRUE(session.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_session;
    ASSERT_TRUE(parsed_session.ParseFromString(payload));
    EXPECT_EQ(parsed_session.notify_remarks_case(),
              bite_im::NotifyMessage::kNewChatSessionInfo);
    EXPECT_EQ(parsed_session.new_chat_session_info().chat_session_info().chat_session_id(),
              "session-1");

    bite_im::NotifyMessage message;
    message.set_notify_type(bite_im::CHAT_MESSAGE_NOTIFY);
    auto* message_info = message.mutable_new_message_info()->mutable_message_info();
    message_info->set_message_id("message-1");
    message_info->set_chat_session_id("session-1");
    message_info->mutable_sender()->set_user_id("sender-1");
    message_info->mutable_message()->set_message_type(bite_im::STRING);
    message_info->mutable_message()->mutable_string_message()->set_content("hello");
    ASSERT_TRUE(message.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_message;
    ASSERT_TRUE(parsed_message.ParseFromString(payload));
    EXPECT_EQ(parsed_message.notify_remarks_case(), bite_im::NotifyMessage::kNewMessageInfo);
    EXPECT_EQ(parsed_message.new_message_info().message_info().message().msg_content_case(),
              bite_im::MessageContent::kStringMessage);

    bite_im::NotifyMessage removed;
    removed.set_notify_type(bite_im::FRIEND_REMOVE_NOTIFY);
    removed.mutable_friend_remove()->set_user_id("remover-1");
    ASSERT_TRUE(removed.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_removed;
    ASSERT_TRUE(parsed_removed.ParseFromString(payload));
    EXPECT_EQ(parsed_removed.notify_remarks_case(), bite_im::NotifyMessage::kFriendRemove);
    EXPECT_EQ(parsed_removed.friend_remove().user_id(), "remover-1");

    bite_im::NotifyMessage overwritten;
    overwritten.mutable_friend_add_apply()->mutable_user_info()->set_user_id("user-1");
    overwritten.mutable_new_message_info()->mutable_message_info()->set_message_id("message-2");
    EXPECT_EQ(overwritten.notify_remarks_case(), bite_im::NotifyMessage::kNewMessageInfo);
    EXPECT_FALSE(overwritten.has_friend_add_apply());
} // RoundTripsFiveNotificationBranchesAndPresence：覆盖五类通知、可选事件 ID、公共嵌套消息和 oneof 后写覆盖前写

TEST(NotifyProtoContractTest, SeparatesWireParsingFromNotificationValidation) {
    bite_im::NotifyMessage mismatched;
    mismatched.set_notify_type(bite_im::FRIEND_ADD_APPLY_NOTIFY);
    mismatched.mutable_new_message_info()->mutable_message_info()->set_message_id("message-1");

    std::string payload;
    ASSERT_TRUE(mismatched.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_mismatched;
    ASSERT_TRUE(parsed_mismatched.ParseFromString(payload));
    EXPECT_EQ(parsed_mismatched.notify_type(), bite_im::FRIEND_ADD_APPLY_NOTIFY);
    EXPECT_EQ(parsed_mismatched.notify_remarks_case(),
              bite_im::NotifyMessage::kNewMessageInfo);

    bite_im::NotifyMessage no_remark;
    no_remark.set_notify_type(bite_im::FRIEND_ADD_APPLY_NOTIFY);
    ASSERT_TRUE(no_remark.SerializeToString(&payload));
    bite_im::NotifyMessage parsed_no_remark;
    ASSERT_TRUE(parsed_no_remark.ParseFromString(payload));
    EXPECT_EQ(parsed_no_remark.notify_remarks_case(),
              bite_im::NotifyMessage::NOTIFY_REMARKS_NOT_SET);

    bite_im::NotifyMessage empty_payload;
    ASSERT_TRUE(empty_payload.ParseFromString(std::string{}));
    EXPECT_EQ(empty_payload.notify_type(), bite_im::FRIEND_ADD_APPLY_NOTIFY);
    EXPECT_EQ(empty_payload.notify_remarks_case(),
              bite_im::NotifyMessage::NOTIFY_REMARKS_NOT_SET);

    bite_im::NotifyMessage complete;
    complete.set_notify_type(bite_im::CHAT_MESSAGE_NOTIFY);
    complete.mutable_new_message_info()
        ->mutable_message_info()
        ->mutable_message()
        ->mutable_string_message()
        ->set_content("non-empty nested payload");
    ASSERT_TRUE(complete.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();
    bite_im::NotifyMessage parsed_truncated;
    EXPECT_FALSE(parsed_truncated.ParseFromString(payload));
} // SeparatesWireParsingFromNotificationValidation：证明空分支和类型错配可解析但需契约层拒绝，而截断载荷由 Protobuf 解析器拒绝

} // namespace
