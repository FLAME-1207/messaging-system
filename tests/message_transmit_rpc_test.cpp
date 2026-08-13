#include "im/transmit/message_transmit_service_impl.h"

#include <brpc/channel.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

class FakeUserProfileReader final : public im::transmit::UserProfileReader {
public:
    bool Read(
        const std::string& request_id,
        const std::string& user_id,
        bite_im::UserInfo* user_info) override {
        ++_calls;
        if (!_succeed || request_id.empty() || user_id.empty() ||
            user_info == nullptr) {
            return false;
        }
        user_info->set_user_id(user_id);
        user_info->set_nickname("测试发送者");
        user_info->set_description("消息转发测试");
        user_info->set_phone("13800000000");
        user_info->set_avatar("avatar-bytes");
        return true;
    } // Read：按测试开关返回完整发送者资料并记录调用次数

    bool _succeed{true};
    int _calls{0};
};

class FakeMemberRepository final
    : public im::transmit::ChatSessionMemberRepository {
public:
    im::transmit::LoadMembersResult LoadMembers(
        const std::string& chat_session_id,
        std::vector<std::string>* user_ids) override {
        ++_calls;
        if (!_succeed || chat_session_id.empty() || user_ids == nullptr) {
            return im::transmit::LoadMembersResult::storage_error;
        }
        *user_ids = _members;
        return im::transmit::LoadMembersResult::loaded;
    } // LoadMembers：按测试开关返回预设成员列表并记录调用次数

    bool _succeed{true};
    int _calls{0};
    std::vector<std::string> _members;
};

class FakePublisher final : public im::rabbitmq::MessagePublisher {
public:
    bool Publish(const std::string& serialized_message) override {
        ++_calls;
        _messages.push_back(serialized_message);
        return _succeed;
    } // Publish：记录待发布字节并按测试开关返回本地发布结果

    bool _succeed{true};
    int _calls{0};
    std::vector<std::string> _messages;
};

bite_im::NewMessageReq MakeTextRequest(
    const std::string& request_id = "request-1",
    const std::string& user_id = "user-1",
    const std::string& chat_session_id = "chat-1") {
    bite_im::NewMessageReq request;
    request.set_request_id(request_id);
    request.set_user_id(user_id);
    request.set_chat_session_id(chat_session_id);
    request.mutable_message()->set_message_type(bite_im::STRING);
    request.mutable_message()->mutable_string_message()->set_content("你好");
    return request;
} // MakeTextRequest：构造带可信用户 ID 的合法文字消息请求

int FindAvailableTransmitPort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);
    if (::bind(
            socket_fd,
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }
    socklen_t address_length = sizeof(address);
    if (::getsockname(
            socket_fd,
            reinterpret_cast<sockaddr*>(&address),
            &address_length) != 0) {
        ::close(socket_fd);
        return -1;
    }
    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailableTransmitPort：向操作系统申请消息转发 RPC 测试使用的临时端口

struct ServiceFixture {
    ServiceFixture()
        : _users(std::make_shared<FakeUserProfileReader>()),
          _members(std::make_shared<FakeMemberRepository>()),
          _publisher(std::make_shared<FakePublisher>()),
          _service(
              _users,
              _members,
              _publisher,
              []() { return std::string("message-fixed"); },
              []() { return 1700000000; }) {
        if (_server.AddService(
                &_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            throw std::runtime_error("failed to add transmit RPC service");
        }
        _port = FindAvailableTransmitPort();
        if (_port <= 0) {
            throw std::runtime_error("failed to allocate transmit RPC port");
        }
        brpc::ServerOptions server_options;
        server_options.has_builtin_services = false;
        server_options.num_threads = 2;
        if (_server.Start(_port, &server_options) != 0) {
            throw std::runtime_error("failed to start transmit RPC service");
        }
        _running = true;

        brpc::ChannelOptions channel_options;
        channel_options.protocol = "baidu_std";
        channel_options.connect_timeout_ms = 500;
        channel_options.timeout_ms = 500;
        channel_options.max_retry = 0;
        const std::string address =
            "127.0.0.1:" + std::to_string(_port);
        if (_channel.Init(address.c_str(), &channel_options) != 0) {
            Stop();
            throw std::runtime_error("failed to initialize transmit RPC channel");
        }
        _stub = std::make_unique<bite_im::MsgTransmitService_Stub>(&_channel);
    } // ServiceFixture：使用固定 ID、时钟和三个可观测替身启动真实 brpc 转发服务

    ~ServiceFixture() {
        Stop();
    } // ~ServiceFixture：销毁测试夹具前停止并等待转发 RPC 服务退出

    ServiceFixture(const ServiceFixture&) = delete;
    ServiceFixture& operator=(const ServiceFixture&) = delete;

    bite_im::GetTransmitTargetRsp Call(
        const bite_im::NewMessageReq& request) {
        bite_im::GetTransmitTargetRsp response;
        brpc::Controller controller;
        _stub->GetTransmitTarget(
            &controller, &request, &response, nullptr);
        EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
        return response;
    } // Call：通过真实 brpc Channel 调用转发 Stub 并返回业务响应

    void Stop() {
        if (!_running) {
            return;
        }
        _server.Stop(0);
        _server.Join();
        _running = false;
    } // Stop：停止消息转发 RPC 测试服务并等待在途请求结束

    std::shared_ptr<FakeUserProfileReader> _users;
    std::shared_ptr<FakeMemberRepository> _members;
    std::shared_ptr<FakePublisher> _publisher;
    im::transmit::MessageTransmitServiceImpl _service;
    brpc::Server _server;
    brpc::Channel _channel;
    std::unique_ptr<bite_im::MsgTransmitService_Stub> _stub;
    int _port{-1};
    bool _running{false};
};

TEST(MessageTransmitRpcTest, BuildsCompleteMessageAndDeduplicatesTargets) {
    ServiceFixture fixture;
    fixture._members->_members = {"user-1", "user-2", "user-2", "", "user-3"};

    const auto response = fixture.Call(MakeTextRequest());

    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.request_id(), "request-1");
    EXPECT_EQ(response.message().message_id(), "message-fixed");
    EXPECT_EQ(response.message().chat_session_id(), "chat-1");
    EXPECT_EQ(response.message().timestamp(), 1700000000);
    EXPECT_EQ(response.message().sender().user_id(), "user-1");
    EXPECT_EQ(response.message().message().string_message().content(), "你好");
    ASSERT_EQ(response.target_id_list_size(), 3);
    EXPECT_EQ(response.target_id_list(0), "user-1");
    EXPECT_EQ(response.target_id_list(1), "user-2");
    EXPECT_EQ(response.target_id_list(2), "user-3");
    ASSERT_EQ(fixture._publisher->_messages.size(), 1U);
    bite_im::MessageInfo published;
    ASSERT_TRUE(published.ParseFromString(fixture._publisher->_messages.front()));
    EXPECT_EQ(published.SerializeAsString(), response.message().SerializeAsString());
} // BuildsCompleteMessageAndDeduplicatesTargets：验证完整消息组织、目标去重与发布内容一致

TEST(MessageTransmitRpcTest, KeepsCourseOneBWithoutMembershipAuthorization) {
    ServiceFixture fixture;
    fixture._members->_members = {"other-user"};
    auto response = fixture.Call(MakeTextRequest());
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.target_id_list_size(), 1);
    EXPECT_EQ(response.target_id_list(0), "other-user");

    fixture._members->_members.clear();
    response = fixture.Call(
        MakeTextRequest("request-empty", "user-1", "empty-chat"));
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.target_id_list_size(), 0);
    EXPECT_EQ(fixture._publisher->_calls, 2);
} // KeepsCourseOneBWithoutMembershipAuthorization：锁定非成员发送者与空成员列表仍可发布的 1B 语义

TEST(MessageTransmitRpcTest, RejectsInvalidEnvelopeBeforeDependencies) {
    ServiceFixture fixture;
    std::vector<bite_im::NewMessageReq> invalid_requests;
    auto missing_user = MakeTextRequest();
    missing_user.clear_user_id();
    invalid_requests.push_back(missing_user);
    auto empty_session = MakeTextRequest();
    empty_session.clear_chat_session_id();
    invalid_requests.push_back(empty_session);
    auto missing_message = MakeTextRequest();
    missing_message.clear_message();
    invalid_requests.push_back(missing_message);
    auto mismatched_body = MakeTextRequest();
    mismatched_body.mutable_message()->set_message_type(bite_im::IMAGE);
    invalid_requests.push_back(mismatched_body);

    for (const auto& request : invalid_requests) {
        const auto response = fixture.Call(request);
        EXPECT_FALSE(response.success());
        EXPECT_FALSE(response.has_message());
    }
    EXPECT_EQ(fixture._users->_calls, 0);
    EXPECT_EQ(fixture._members->_calls, 0);
    EXPECT_EQ(fixture._publisher->_calls, 0);
} // RejectsInvalidEnvelopeBeforeDependencies：验证缺失身份、会话、正文和类型错配均不会访问依赖

TEST(MessageTransmitRpcTest, ValidatesBinaryMessageVariants) {
    ServiceFixture fixture;
    std::vector<bite_im::NewMessageReq> valid_requests;

    auto image = MakeTextRequest("image", "user-1", "chat-1");
    image.mutable_message()->Clear();
    image.mutable_message()->set_message_type(bite_im::IMAGE);
    image.mutable_message()->mutable_image_message()->set_image_content("image");
    valid_requests.push_back(image);

    auto file = MakeTextRequest("file", "user-1", "chat-1");
    file.mutable_message()->Clear();
    file.mutable_message()->set_message_type(bite_im::FILE);
    file.mutable_message()->mutable_file_message()->set_file_name("a.bin");
    file.mutable_message()->mutable_file_message()->set_file_contents("data");
    file.mutable_message()->mutable_file_message()->set_file_size(4);
    valid_requests.push_back(file);

    auto speech = MakeTextRequest("speech", "user-1", "chat-1");
    speech.mutable_message()->Clear();
    speech.mutable_message()->set_message_type(bite_im::SPEECH);
    speech.mutable_message()->mutable_speech_message()->set_file_contents("voice");
    valid_requests.push_back(speech);

    for (const auto& request : valid_requests) {
        EXPECT_TRUE(fixture.Call(request).success());
    }
    auto empty_file = file;
    empty_file.set_request_id("empty-file");
    empty_file.mutable_message()->mutable_file_message()->set_file_contents("");
    empty_file.mutable_message()->mutable_file_message()->set_file_size(0);
    EXPECT_TRUE(fixture.Call(empty_file).success());
    auto wrong_size = file;
    wrong_size.mutable_message()->mutable_file_message()->set_file_size(3);
    EXPECT_FALSE(fixture.Call(wrong_size).success());
    auto prefilled_id = image;
    prefilled_id.mutable_message()->mutable_image_message()->set_file_id("client-id");
    EXPECT_FALSE(fixture.Call(prefilled_id).success());
    EXPECT_EQ(fixture._publisher->_calls, 4);
} // ValidatesBinaryMessageVariants：验证图片、文件和语音正文成功路径及空文件、大小与预填 ID 边界

TEST(MessageTransmitRpcTest, StopsWhenProfileOrMemberDependencyFails) {
    ServiceFixture fixture;
    fixture._users->_succeed = false;
    auto response = fixture.Call(MakeTextRequest("user-fail"));
    EXPECT_FALSE(response.success());
    EXPECT_EQ(fixture._members->_calls, 0);
    EXPECT_EQ(fixture._publisher->_calls, 0);

    fixture._users->_succeed = true;
    fixture._members->_succeed = false;
    response = fixture.Call(MakeTextRequest("member-fail"));
    EXPECT_FALSE(response.success());
    EXPECT_EQ(fixture._members->_calls, 1);
    EXPECT_EQ(fixture._publisher->_calls, 0);
} // StopsWhenProfileOrMemberDependencyFails：验证用户资料或成员查询失败时短路且不发布

TEST(MessageTransmitRpcTest, ReturnsFailureWhenLocalPublishIsRejected) {
    ServiceFixture fixture;
    fixture._members->_members = {"user-1", "user-2"};
    fixture._publisher->_succeed = false;

    const auto response = fixture.Call(MakeTextRequest("publish-fail"));

    EXPECT_FALSE(response.success());
    EXPECT_FALSE(response.has_message());
    EXPECT_EQ(response.target_id_list_size(), 0);
    EXPECT_EQ(fixture._publisher->_calls, 1);
} // ReturnsFailureWhenLocalPublishIsRejected：验证 2B 本地 publish 返回 false 时清理部分响应并失败

} // namespace
