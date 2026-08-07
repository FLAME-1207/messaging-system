#include "im/speech/asr_client.h"
#include "im/speech/mock_asr_client.h"
#include "im/speech/speech_service_impl.h"

#include "im/etcd/discovery.h"
#include "im/logging/logger.h"
#include "im/service/server.h"
#include "speech.pb.h"

#include <brpc/channel.h>
#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <etcd/Client.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace {

constexpr const char* kEtcdHost = "http://127.0.0.1:2379";
constexpr const char* kTestBaseDir = "/service/speech_test";

bool IsEtcdAvailable() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    return response.is_ok();
} // IsEtcdAvailable：探测本地 Etcd 是否可达

void CleanupTestKeys() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    if (!response.is_ok()) {
        return;
    }
    for (const auto& key : response.keys()) {
        client.rm(key).get();
    }
} // CleanupTestKeys：删除测试目录下可能残留的 key

int FindAvailablePort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);

    if (::bind(socket_fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }

    socklen_t address_length = sizeof(address);
    if (::getsockname(socket_fd, reinterpret_cast<sockaddr*>(&address), &address_length) != 0) {
        ::close(socket_fd);
        return -1;
    }

    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailablePort：向操作系统申请并返回一个可用于本机 RPC 测试的临时端口

TEST(SpeechTest, MockAsrClientReturnsConfiguredResult) {
    im::speech::MockAsrClient client(
        [](const std::string&, std::string&) { return std::string("你好"); });
    std::string err;
    EXPECT_EQ(client.Recognize("pcm data", err), "你好");
    EXPECT_TRUE(err.empty());
} // MockAsrClientReturnsConfiguredResult：验证注入成功处理函数时返回识别文本且无错误

TEST(SpeechTest, MockAsrClientForwardsExternalError) {
    im::speech::MockAsrClient client(
        [](const std::string&, std::string& err) {
            err = "第三方平台内部错误";
            return std::string();
        });
    std::string err;
    EXPECT_TRUE(client.Recognize("pcm data", err).empty());
    EXPECT_EQ(err, "第三方平台内部错误");
} // MockAsrClientForwardsExternalError：验证外部平台失败时返回空并透传错误信息

TEST(SpeechTest, MockAsrClientSimulatesTimeout) {
    im::speech::MockAsrClient client(
        [](const std::string&, std::string& err) {
            err = "识别请求超时";
            return std::string();
        });
    std::string err;
    EXPECT_TRUE(client.Recognize("pcm data", err).empty());
    EXPECT_EQ(err, "识别请求超时");
} // MockAsrClientSimulatesTimeout：验证超时边界通过注入错误信息模拟

TEST(SpeechTest, MockAsrClientRejectsEmptyAudioByDefault) {
    im::speech::MockAsrClient client;
    std::string err;
    EXPECT_TRUE(client.Recognize("", err).empty());
    EXPECT_FALSE(err.empty());

    err.clear();
    EXPECT_EQ(client.Recognize("pcm data", err), im::speech::MockAsrClient::kDefaultResult);
} // MockAsrClientRejectsEmptyAudioByDefault：验证默认行为空音频判定为非法音频、非空音频返回固定文本

TEST(SpeechTest, SpeechServiceRecognizesAndRejectsViaRpc) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    const int port = FindAvailablePort();
    ASSERT_GT(port, 0);
    const std::string service_name = std::string(kTestBaseDir) + "/speech_service/instance";
    const std::string access_host = "127.0.0.1:" + std::to_string(port);

    im::service::ServerBuilder builder;
    builder.make_rpc_server(
        new im::speech::SpeechServiceImpl(std::make_shared<im::speech::MockAsrClient>()),
        static_cast<std::uint16_t>(port), -1, 2);
    builder.make_registry_object(kEtcdHost, service_name, access_host);
    const im::service::Server::ptr server = builder.build();
    ASSERT_NE(server, nullptr);

    brpc::ChannelOptions options;
    options.max_retry = 0;
    brpc::Channel channel;
    ASSERT_EQ(channel.Init("127.0.0.1", port, &options), 0);
    ::bite_im::SpeechService_Stub stub(&channel);

    // 成功路径：非空音频返回默认识别文本
    ::bite_im::SpeechRecognitionReq request;
    ::bite_im::SpeechRecognitionRsp response;
    brpc::Controller controller;
    request.set_request_id("req-1");
    request.set_speech_content("fake pcm data");
    stub.SpeechRecognition(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_TRUE(response.success());
    EXPECT_EQ(response.recognition_result(), im::speech::MockAsrClient::kDefaultResult);

    // 失败路径：空音频返回失败与错误信息
    ::bite_im::SpeechRecognitionReq empty_request;
    ::bite_im::SpeechRecognitionRsp empty_response;
    brpc::Controller empty_controller;
    empty_request.set_request_id("req-2");
    stub.SpeechRecognition(&empty_controller, &empty_request, &empty_response, nullptr);
    ASSERT_FALSE(empty_controller.Failed());
    EXPECT_FALSE(empty_response.success());
    EXPECT_FALSE(empty_response.errmsg().empty());

    server->Stop();
    CleanupTestKeys();
} // SpeechServiceRecognizesAndRejectsViaRpc：验证真实 RPC 成功返回识别文本、空音频返回失败与错误信息

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "speech-service-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行全部语音服务测试后按测试结果返回退出码
