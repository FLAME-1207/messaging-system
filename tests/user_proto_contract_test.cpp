#include "user.pb.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

TEST(UserProtoContractTest, PreservesPackageAndElevenRpcMethodSignatures) {
    const auto* file_descriptor = bite_im::UserRegisterReq::descriptor()->file();
    const auto* service_descriptor = bite_im::UserService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_EQ(service_descriptor->full_name(), "bite_im.UserService");

    struct ExpectedMethod {
        const char* name;
        const char* input_type;
        const char* output_type;
    };

    constexpr std::array<ExpectedMethod, 11> expected_methods{{
        {"UserRegister", "bite_im.UserRegisterReq", "bite_im.UserRegisterRsp"},
        {"UserLogin", "bite_im.UserLoginReq", "bite_im.UserLoginRsp"},
        {"GetPhoneVerifyCode", "bite_im.PhoneVerifyCodeReq", "bite_im.PhoneVerifyCodeRsp"},
        {"PhoneRegister", "bite_im.PhoneRegisterReq", "bite_im.PhoneRegisterRsp"},
        {"PhoneLogin", "bite_im.PhoneLoginReq", "bite_im.PhoneLoginRsp"},
        {"GetUserInfo", "bite_im.GetUserInfoReq", "bite_im.GetUserInfoRsp"},
        {"GetMultiUserInfo", "bite_im.GetMultiUserInfoReq", "bite_im.GetMultiUserInfoRsp"},
        {"SetUserAvatar", "bite_im.SetUserAvatarReq", "bite_im.SetUserAvatarRsp"},
        {"SetUserNickname", "bite_im.SetUserNicknameReq", "bite_im.SetUserNicknameRsp"},
        {"SetUserDescription", "bite_im.SetUserDescriptionReq", "bite_im.SetUserDescriptionRsp"},
        {"SetUserPhoneNumber", "bite_im.SetUserPhoneNumberReq", "bite_im.SetUserPhoneNumberRsp"},
    }};

    ASSERT_EQ(service_descriptor->method_count(), static_cast<int>(expected_methods.size()));
    for (std::size_t index = 0; index < expected_methods.size(); ++index) {
        const auto* method = service_descriptor->method(static_cast<int>(index));
        ASSERT_NE(method, nullptr);
        EXPECT_EQ(method->name(), expected_methods[index].name);
        EXPECT_EQ(method->input_type()->full_name(), expected_methods[index].input_type);
        EXPECT_EQ(method->output_type()->full_name(), expected_methods[index].output_type);
    }
} // PreservesPackageAndElevenRpcMethodSignatures：验证课程包名以及十一项用户 RPC 的顺序和输入输出类型保持稳定

TEST(UserProtoContractTest, PreservesCriticalFieldNumbersAndShapes) {
    struct ExpectedField {
        const google::protobuf::Descriptor* message;
        const char* field_name;
        int field_number;
    };

    const std::array<ExpectedField, 22> expected_fields{{
        {bite_im::UserRegisterReq::descriptor(), "request_id", 1},
        {bite_im::UserRegisterReq::descriptor(), "verify_code_id", 4},
        {bite_im::UserRegisterReq::descriptor(), "verify_code", 5},
        {bite_im::UserLoginReq::descriptor(), "nickname", 2},
        {bite_im::UserLoginReq::descriptor(), "verify_code_id", 4},
        {bite_im::UserLoginReq::descriptor(), "verify_code", 5},
        {bite_im::UserLoginRsp::descriptor(), "login_session_id", 4},
        {bite_im::PhoneVerifyCodeReq::descriptor(), "phone_number", 2},
        {bite_im::PhoneVerifyCodeRsp::descriptor(), "verify_code_id", 4},
        {bite_im::PhoneRegisterReq::descriptor(), "verify_code_id", 3},
        {bite_im::PhoneRegisterReq::descriptor(), "verify_code", 4},
        {bite_im::PhoneLoginRsp::descriptor(), "login_session_id", 4},
        {bite_im::GetUserInfoReq::descriptor(), "user_id", 2},
        {bite_im::GetUserInfoReq::descriptor(), "session_id", 3},
        {bite_im::GetUserInfoRsp::descriptor(), "user_info", 4},
        {bite_im::GetMultiUserInfoReq::descriptor(), "users_id", 2},
        {bite_im::GetMultiUserInfoRsp::descriptor(), "users_info", 4},
        {bite_im::SetUserAvatarReq::descriptor(), "avatar", 4},
        {bite_im::SetUserNicknameReq::descriptor(), "nickname", 4},
        {bite_im::SetUserDescriptionReq::descriptor(), "description", 4},
        {bite_im::SetUserPhoneNumberReq::descriptor(), "phone_verify_code_id", 5},
        {bite_im::SetUserPhoneNumberReq::descriptor(), "phone_verify_code", 6},
    }};

    for (const auto& expected : expected_fields) {
        ASSERT_NE(expected.message, nullptr);
        const auto* field = expected.message->FindFieldByName(expected.field_name);
        ASSERT_NE(field, nullptr) << expected.message->full_name() << '.' << expected.field_name;
        EXPECT_EQ(field->number(), expected.field_number);
    }

    const auto* user_info_field =
        bite_im::GetUserInfoRsp::descriptor()->FindFieldByName("user_info");
    const auto* users_id_field =
        bite_im::GetMultiUserInfoReq::descriptor()->FindFieldByName("users_id");
    const auto* users_info_field =
        bite_im::GetMultiUserInfoRsp::descriptor()->FindFieldByName("users_info");

    ASSERT_NE(user_info_field, nullptr);
    ASSERT_NE(users_id_field, nullptr);
    ASSERT_NE(users_info_field, nullptr);
    ASSERT_NE(user_info_field->message_type(), nullptr);
    EXPECT_EQ(user_info_field->message_type()->full_name(), "bite_im.UserInfo");
    EXPECT_TRUE(users_id_field->is_repeated());
    EXPECT_EQ(users_id_field->cpp_type(), google::protobuf::FieldDescriptor::CPPTYPE_STRING);
    EXPECT_TRUE(users_info_field->is_map());

    const auto* map_value_field = users_info_field->message_type()->FindFieldByName("value");
    ASSERT_NE(map_value_field, nullptr);
    ASSERT_NE(map_value_field->message_type(), nullptr);
    EXPECT_EQ(map_value_field->message_type()->full_name(), "bite_im.UserInfo");
} // PreservesCriticalFieldNumbersAndShapes：验证认证、资料查询和资料修改消息的关键字段编号与容器形状

TEST(UserProtoContractTest, DistinguishesAbsentOptionalIdentityFromExplicitEmptyValues) {
    bite_im::GetUserInfoReq request;
    EXPECT_FALSE(request.has_user_id());
    EXPECT_FALSE(request.has_session_id());
    EXPECT_TRUE(request.user_id().empty());
    EXPECT_TRUE(request.session_id().empty());

    request.set_user_id("");
    request.set_session_id("");

    EXPECT_TRUE(request.has_user_id());
    EXPECT_TRUE(request.has_session_id());
    EXPECT_TRUE(request.user_id().empty());
    EXPECT_TRUE(request.session_id().empty());

    bite_im::UserLoginReq login_request;
    EXPECT_FALSE(login_request.has_verify_code_id());
    EXPECT_FALSE(login_request.has_verify_code());

    login_request.set_verify_code_id("");
    login_request.set_verify_code("");

    EXPECT_TRUE(login_request.has_verify_code_id());
    EXPECT_TRUE(login_request.has_verify_code());
} // DistinguishesAbsentOptionalIdentityFromExplicitEmptyValues：验证 optional 能区分字段未发送和客户端显式发送空字符串

TEST(UserProtoContractTest, RoundTripsUsernameAndPhoneAuthenticationMessages) {
    bite_im::UserLoginReq username_request;
    username_request.set_request_id("login-name-1");
    username_request.set_nickname("flame");
    username_request.set_password("Pass123");
    username_request.set_verify_code_id("verify-name-1");
    username_request.set_verify_code("246810");

    std::string username_payload;
    ASSERT_TRUE(username_request.SerializeToString(&username_payload));

    bite_im::UserLoginReq parsed_username_request;
    ASSERT_TRUE(parsed_username_request.ParseFromString(username_payload));
    EXPECT_EQ(parsed_username_request.request_id(), "login-name-1");
    EXPECT_EQ(parsed_username_request.nickname(), "flame");
    EXPECT_EQ(parsed_username_request.password(), "Pass123");
    EXPECT_TRUE(parsed_username_request.has_verify_code_id());
    EXPECT_EQ(parsed_username_request.verify_code(), "246810");

    bite_im::PhoneLoginReq phone_request;
    phone_request.set_request_id("login-phone-1");
    phone_request.set_phone_number("13800000000");
    phone_request.set_verify_code_id("verify-phone-1");
    phone_request.set_verify_code("135790");

    std::string phone_payload;
    ASSERT_TRUE(phone_request.SerializeToString(&phone_payload));

    bite_im::PhoneLoginReq parsed_phone_request;
    ASSERT_TRUE(parsed_phone_request.ParseFromString(phone_payload));
    EXPECT_EQ(parsed_phone_request.request_id(), "login-phone-1");
    EXPECT_EQ(parsed_phone_request.phone_number(), "13800000000");
    EXPECT_EQ(parsed_phone_request.verify_code_id(), "verify-phone-1");
    EXPECT_EQ(parsed_phone_request.verify_code(), "135790");

    bite_im::PhoneLoginRsp response;
    response.set_request_id("login-phone-1");
    response.set_success(true);
    response.set_login_session_id("session-1001");

    std::string response_payload;
    ASSERT_TRUE(response.SerializeToString(&response_payload));

    bite_im::PhoneLoginRsp parsed_response;
    ASSERT_TRUE(parsed_response.ParseFromString(response_payload));
    EXPECT_EQ(parsed_response.request_id(), "login-phone-1");
    EXPECT_TRUE(parsed_response.success());
    EXPECT_EQ(parsed_response.login_session_id(), "session-1001");
} // RoundTripsUsernameAndPhoneAuthenticationMessages：验证用户名登录和手机号登录的认证请求响应可以完整序列化往返

TEST(UserProtoContractTest, RoundTripsMultiUserRequestAndNestedUserInfoMap) {
    bite_im::GetMultiUserInfoReq request;
    request.set_request_id("multi-user-1");
    request.add_users_id("user-1001");
    request.add_users_id("user-1002");

    std::string request_payload;
    ASSERT_TRUE(request.SerializeToString(&request_payload));

    bite_im::GetMultiUserInfoReq parsed_request;
    ASSERT_TRUE(parsed_request.ParseFromString(request_payload));
    ASSERT_EQ(parsed_request.users_id_size(), 2);
    EXPECT_EQ(parsed_request.users_id(0), "user-1001");
    EXPECT_EQ(parsed_request.users_id(1), "user-1002");

    bite_im::GetMultiUserInfoRsp response;
    response.set_request_id("multi-user-1");
    response.set_success(true);
    auto& first_user = (*response.mutable_users_info())["user-1001"];
    first_user.set_user_id("user-1001");
    first_user.set_nickname("flame");
    first_user.set_description("C++ learner");
    auto& second_user = (*response.mutable_users_info())["user-1002"];
    second_user.set_user_id("user-1002");
    second_user.set_nickname("friend");

    std::string response_payload;
    ASSERT_TRUE(response.SerializeToString(&response_payload));

    bite_im::GetMultiUserInfoRsp parsed_response;
    ASSERT_TRUE(parsed_response.ParseFromString(response_payload));
    ASSERT_EQ(parsed_response.users_info_size(), 2);
    const auto first_user_it = parsed_response.users_info().find("user-1001");
    const auto second_user_it = parsed_response.users_info().find("user-1002");
    ASSERT_NE(first_user_it, parsed_response.users_info().end());
    ASSERT_NE(second_user_it, parsed_response.users_info().end());
    EXPECT_EQ(first_user_it->second.user_id(), "user-1001");
    EXPECT_EQ(first_user_it->second.nickname(), "flame");
    EXPECT_EQ(first_user_it->second.description(), "C++ learner");
    EXPECT_EQ(second_user_it->second.nickname(), "friend");
} // RoundTripsMultiUserRequestAndNestedUserInfoMap：验证批量用户 ID 和以用户 ID 映射嵌套 UserInfo 的响应可以完整往返

TEST(UserProtoContractTest, RoundTripsAvatarWithEmbeddedNullBytes) {
    const char avatar_bytes[]{
        static_cast<char>(0x41),
        static_cast<char>(0x00),
        static_cast<char>(0x42),
        static_cast<char>(0xFF)};
    const std::string avatar(avatar_bytes, sizeof(avatar_bytes));

    bite_im::SetUserAvatarReq request;
    request.set_request_id("avatar-1");
    request.set_user_id("user-1001");
    request.set_avatar(avatar);

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    bite_im::SetUserAvatarReq parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.request_id(), "avatar-1");
    EXPECT_TRUE(parsed.has_user_id());
    EXPECT_EQ(parsed.user_id(), "user-1001");
    EXPECT_EQ(parsed.avatar().size(), avatar.size());
    EXPECT_EQ(parsed.avatar(), avatar);
} // RoundTripsAvatarWithEmbeddedNullBytes：验证头像 bytes 字段中的零字节和高位字节不会被字符串结尾规则截断

TEST(UserProtoContractTest, RejectsTruncatedNestedUserInfoPayload) {
    const char avatar_bytes[]{
        static_cast<char>(0x00),
        static_cast<char>(0x01),
        static_cast<char>(0x02),
        static_cast<char>(0x03)};

    bite_im::GetMultiUserInfoRsp response;
    response.set_request_id("multi-user-truncated");
    response.set_success(true);
    auto& user = (*response.mutable_users_info())["user-1001"];
    user.set_user_id("user-1001");
    user.set_nickname("flame");
    user.set_avatar(std::string(avatar_bytes, sizeof(avatar_bytes)));

    std::string payload;
    ASSERT_TRUE(response.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::GetMultiUserInfoRsp parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNestedUserInfoPayload：验证被截断的 map 条目及其嵌套 UserInfo 会进入 Protobuf 解析失败路径

} // namespace
