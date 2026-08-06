#include "friend.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.pb.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

TEST(FriendProtoContractTest, PreservesSchemaShapeAndRpcSignatures) {
    const auto* file_descriptor = bite_im::GetFriendListReq::descriptor()->file();
    const auto* service_descriptor = bite_im::FriendService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_TRUE(file_descriptor->options().cc_generic_services());
    ASSERT_EQ(file_descriptor->dependency_count(), 1);
    EXPECT_EQ(file_descriptor->dependency(0)->name(), "base.proto");
    EXPECT_EQ(file_descriptor->message_type_count(), 19);
    EXPECT_EQ(file_descriptor->service_count(), 1);
    ASSERT_EQ(service_descriptor->method_count(), 9);

    struct ExpectedMethod {
        const char* name;
        const char* input_type;
        const char* output_type;
    };

    const std::array<ExpectedMethod, 9> expected_methods{{
        {"GetFriendList", "bite_im.GetFriendListReq", "bite_im.GetFriendListRsp"},
        {"FriendRemove", "bite_im.FriendRemoveReq", "bite_im.FriendRemoveRsp"},
        {"FriendAdd", "bite_im.FriendAddReq", "bite_im.FriendAddRsp"},
        {"FriendAddProcess", "bite_im.FriendAddProcessReq",
         "bite_im.FriendAddProcessRsp"},
        {"FriendSearch", "bite_im.FriendSearchReq", "bite_im.FriendSearchRsp"},
        {"GetChatSessionList", "bite_im.GetChatSessionListReq",
         "bite_im.GetChatSessionListRsp"},
        {"ChatSessionCreate", "bite_im.ChatSessionCreateReq",
         "bite_im.ChatSessionCreateRsp"},
        {"GetChatSessionMember", "bite_im.GetChatSessionMemberReq",
         "bite_im.GetChatSessionMemberRsp"},
        {"GetPendingFriendEventList", "bite_im.GetPendingFriendEventListReq",
         "bite_im.GetPendingFriendEventListRsp"},
    }};

    for (std::size_t index = 0; index < expected_methods.size(); ++index) {
        const auto* method = service_descriptor->method(static_cast<int>(index));
        ASSERT_NE(method, nullptr);
        EXPECT_EQ(method->name(), expected_methods[index].name);
        EXPECT_EQ(method->input_type()->full_name(), expected_methods[index].input_type);
        EXPECT_EQ(method->output_type()->full_name(), expected_methods[index].output_type);
    }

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
            if (field_proto.proto3_optional()) {
                ++optional_count;
                EXPECT_NE(field->containing_oneof(), nullptr);
            } else {
                EXPECT_EQ(field->containing_oneof(), nullptr);
            }
        }
    }

    EXPECT_EQ(field_count, 73);
    EXPECT_EQ(optional_count, 21);
    EXPECT_EQ(repeated_count, 6);

    const auto* event_descriptor = bite_im::FriendEvent::descriptor();
    const auto* event_id = event_descriptor->FindFieldByName("event_id");
    const auto* sender = event_descriptor->FindFieldByName("sender");
    ASSERT_NE(event_id, nullptr);
    ASSERT_NE(sender, nullptr);
    EXPECT_EQ(event_id->number(), 1);
    EXPECT_EQ(event_descriptor->FindFieldByNumber(2), nullptr);
    EXPECT_EQ(sender->number(), 3);
    ASSERT_NE(sender->message_type(), nullptr);
    EXPECT_EQ(sender->message_type()->full_name(), "bite_im.UserInfo");

    const auto* list_session_id =
        bite_im::GetFriendListReq::descriptor()->FindFieldByName("session_id");
    const auto* add_session_id =
        bite_im::FriendAddReq::descriptor()->FindFieldByName("session_id");
    const auto* process_session_id =
        bite_im::FriendAddProcessReq::descriptor()->FindFieldByName("session_id");
    ASSERT_NE(list_session_id, nullptr);
    ASSERT_NE(add_session_id, nullptr);
    ASSERT_NE(process_session_id, nullptr);
    EXPECT_EQ(list_session_id->number(), 3);
    EXPECT_EQ(add_session_id->number(), 2);
    EXPECT_EQ(process_session_id->number(), 5);
} // PreservesSchemaShapeAndRpcSignatures：用统计、关键字段和方法签名验证好友协议骨架，避免逐项硬编码全部七十三个字段

TEST(FriendProtoContractTest, RoundTripsPresenceSuccessFailureAndResponseTypes) {
    bite_im::GetFriendListReq identity;
    EXPECT_FALSE(identity.has_user_id());
    EXPECT_FALSE(identity.has_session_id());
    identity.set_user_id("");
    identity.set_session_id("");

    std::string identity_payload;
    ASSERT_TRUE(identity.SerializeToString(&identity_payload));
    bite_im::GetFriendListReq parsed_identity;
    ASSERT_TRUE(parsed_identity.ParseFromString(identity_payload));
    EXPECT_TRUE(parsed_identity.has_user_id());
    EXPECT_TRUE(parsed_identity.has_session_id());
    EXPECT_TRUE(parsed_identity.user_id().empty());
    EXPECT_TRUE(parsed_identity.session_id().empty());

    bite_im::FriendEvent event;
    EXPECT_FALSE(event.has_event_id());
    event.set_event_id("");
    event.mutable_sender()->set_user_id("user-1001");

    std::string event_payload;
    ASSERT_TRUE(event.SerializeToString(&event_payload));
    bite_im::FriendEvent parsed_event;
    ASSERT_TRUE(parsed_event.ParseFromString(event_payload));
    EXPECT_TRUE(parsed_event.has_event_id());
    EXPECT_TRUE(parsed_event.event_id().empty());
    EXPECT_TRUE(parsed_event.has_sender());

    bite_im::FriendAddProcessRsp accepted;
    accepted.set_request_id("process-1");
    accepted.set_success(true);
    accepted.set_new_session_id("chat-session-1");

    std::string accepted_payload;
    ASSERT_TRUE(accepted.SerializeToString(&accepted_payload));
    bite_im::FriendAddProcessRsp parsed_accepted;
    ASSERT_TRUE(parsed_accepted.ParseFromString(accepted_payload));
    EXPECT_TRUE(parsed_accepted.success());
    ASSERT_TRUE(parsed_accepted.has_new_session_id());
    EXPECT_EQ(parsed_accepted.new_session_id(), "chat-session-1");

    bite_im::FriendAddRsp wrongly_typed_response;
    ASSERT_TRUE(wrongly_typed_response.ParseFromString(accepted_payload));
    EXPECT_EQ(wrongly_typed_response.notify_event_id(), "chat-session-1");

    bite_im::FriendAddProcessRsp failed;
    failed.set_request_id("process-2");
    failed.set_success(false);
    failed.set_errmsg("friend request does not exist");

    std::string failed_payload;
    ASSERT_TRUE(failed.SerializeToString(&failed_payload));
    bite_im::FriendAddProcessRsp parsed_failed;
    ASSERT_TRUE(parsed_failed.ParseFromString(failed_payload));
    EXPECT_FALSE(parsed_failed.success());
    EXPECT_EQ(parsed_failed.errmsg(), "friend request does not exist");
    EXPECT_FALSE(parsed_failed.has_new_session_id());

    bite_im::ChatSessionCreateRsp created;
    created.set_request_id("create-1");
    created.set_success(true);
    created.mutable_chat_session_info();

    std::string created_payload;
    ASSERT_TRUE(created.SerializeToString(&created_payload));
    bite_im::ChatSessionCreateRsp parsed_created;
    ASSERT_TRUE(parsed_created.ParseFromString(created_payload));
    EXPECT_TRUE(parsed_created.has_chat_session_info());
} // RoundTripsPresenceSuccessFailureAndResponseTypes：验证代表性 optional、正常成功与失败响应，并记录错误响应类型可能解析成功但语义错误

TEST(FriendProtoContractTest, RoundTripsListsAndNestedSessions) {
    bite_im::FriendSearchRsp empty_search;
    empty_search.set_request_id("search-1");
    empty_search.set_success(true);

    std::string empty_search_payload;
    ASSERT_TRUE(empty_search.SerializeToString(&empty_search_payload));
    bite_im::FriendSearchRsp parsed_empty_search;
    ASSERT_TRUE(parsed_empty_search.ParseFromString(empty_search_payload));
    EXPECT_TRUE(parsed_empty_search.success());
    EXPECT_EQ(parsed_empty_search.user_info_size(), 0);

    bite_im::ChatSessionCreateReq create_request;
    create_request.set_request_id("create-1");
    create_request.add_member_id_list("creator-1");
    create_request.add_member_id_list("friend-1");
    create_request.add_member_id_list("friend-1");

    std::string create_payload;
    ASSERT_TRUE(create_request.SerializeToString(&create_payload));
    bite_im::ChatSessionCreateReq parsed_create;
    ASSERT_TRUE(parsed_create.ParseFromString(create_payload));
    ASSERT_EQ(parsed_create.member_id_list_size(), 3);
    EXPECT_EQ(parsed_create.member_id_list(0), "creator-1");
    EXPECT_EQ(parsed_create.member_id_list(1), "friend-1");
    EXPECT_EQ(parsed_create.member_id_list(2), "friend-1");

    const std::string avatar("A\0B", 3);
    bite_im::GetChatSessionListRsp session_list;
    session_list.set_request_id("sessions-1");
    session_list.set_success(true);
    auto* single_session = session_list.add_chat_session_info_list();
    single_session->set_single_chat_friend_id("friend-1");
    single_session->set_chat_session_id("single-1");
    single_session->set_chat_session_name("single chat");
    single_session->set_avatar(avatar);
    auto* previous_message = single_session->mutable_prev_message();
    previous_message->set_message_id("message-1");
    previous_message->set_chat_session_id("single-1");
    previous_message->mutable_sender()->set_user_id("friend-1");
    previous_message->mutable_message()->set_message_type(bite_im::STRING);
    previous_message->mutable_message()->mutable_string_message()->set_content("hello");
    auto* group_session = session_list.add_chat_session_info_list();
    group_session->set_chat_session_id("group-1");
    group_session->set_chat_session_name("group chat");

    std::string session_payload;
    ASSERT_TRUE(session_list.SerializeToString(&session_payload));
    bite_im::GetChatSessionListRsp parsed_sessions;
    ASSERT_TRUE(parsed_sessions.ParseFromString(session_payload));
    ASSERT_EQ(parsed_sessions.chat_session_info_list_size(), 2);
    const auto& parsed_single = parsed_sessions.chat_session_info_list(0);
    EXPECT_TRUE(parsed_single.has_single_chat_friend_id());
    EXPECT_TRUE(parsed_single.has_prev_message());
    EXPECT_TRUE(parsed_single.has_avatar());
    EXPECT_EQ(parsed_single.avatar(), avatar);
    EXPECT_TRUE(parsed_single.prev_message().has_sender());
    EXPECT_TRUE(parsed_single.prev_message().has_message());
    EXPECT_EQ(parsed_single.prev_message().message().msg_content_case(),
              bite_im::MessageContent::kStringMessage);
    EXPECT_EQ(parsed_sessions.chat_session_info_list(1).chat_session_id(), "group-1");
} // RoundTripsListsAndNestedSessions：用空列表、一个标量列表和一个嵌套会话列表验证 repeated 顺序、重复项及公共消息往返

TEST(FriendProtoContractTest, SeparatesWireParsingFromBusinessValidation) {
    bite_im::FriendAddReq self_add;
    self_add.set_request_id("self-add-1");
    self_add.set_user_id("user-1");
    self_add.set_respondent_id("user-1");

    std::string self_add_payload;
    ASSERT_TRUE(self_add.SerializeToString(&self_add_payload));
    bite_im::FriendAddReq parsed_self_add;
    ASSERT_TRUE(parsed_self_add.ParseFromString(self_add_payload));
    EXPECT_EQ(parsed_self_add.user_id(), parsed_self_add.respondent_id());

    bite_im::FriendAddProcessReq omitted_agree;
    omitted_agree.set_request_id("agree-1");
    omitted_agree.set_apply_user_id("user-1");
    bite_im::FriendAddProcessReq explicit_false = omitted_agree;
    explicit_false.set_agree(false);

    std::string omitted_payload;
    std::string explicit_false_payload;
    ASSERT_TRUE(omitted_agree.SerializeToString(&omitted_payload));
    ASSERT_TRUE(explicit_false.SerializeToString(&explicit_false_payload));
    EXPECT_EQ(omitted_payload, explicit_false_payload);

    bite_im::GetChatSessionListRsp response;
    response.set_request_id("truncated-1");
    response.set_success(true);
    auto* session = response.add_chat_session_info_list();
    session->set_chat_session_id("session-1");
    session->mutable_prev_message()
        ->mutable_message()
        ->mutable_string_message()
        ->set_content("non-empty nested payload");

    std::string truncated_payload;
    ASSERT_TRUE(response.SerializeToString(&truncated_payload));
    ASSERT_FALSE(truncated_payload.empty());
    truncated_payload.pop_back();

    bite_im::GetChatSessionListRsp parsed_truncated;
    EXPECT_FALSE(parsed_truncated.ParseFromString(truncated_payload));
} // SeparatesWireParsingFromBusinessValidation：证明自加好友和默认布尔值可通过编解码但需业务校验，而截断载荷由 Protobuf 解析器拒绝

} // namespace
