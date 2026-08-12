#include "im/etcd/discovery.h"
#include "im/file/file_service_impl.h"
#include "im/logging/logger.h"
#include "im/rpc/channel.h"
#include "im/service/server.h"
#include "im/storage/local_file_storage.h"
#include "im/user/brpc_user_avatar_storage.h"

#include <etcd/Client.hpp>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr const char* kEtcdHost = "http://127.0.0.1:2379";

bool IsEtcdAvailable() {
    ::etcd::Client client(kEtcdHost);
    return client.ls("/").get().is_ok();
} // IsEtcdAvailable：确认正式头像集成测试使用的本地 Etcd 可以访问

int FindAvailablePort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);
    if (::bind(socket_fd, reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }

    socklen_t address_length = sizeof(address);
    if (::getsockname(socket_fd, reinterpret_cast<sockaddr*>(&address),
                      &address_length) != 0) {
        ::close(socket_fd);
        return -1;
    }
    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailablePort：向操作系统申请一个可用于真实文件 RPC 的临时端口

std::string MakeTempDir() {
    std::string path_template = "/tmp/im_user_avatar_XXXXXX";
    std::vector<char> buffer(path_template.begin(), path_template.end());
    buffer.push_back('\0');
    const char* result = ::mkdtemp(buffer.data());
    return result == nullptr ? std::string() : std::string(result);
} // MakeTempDir：创建并返回仅供当前头像集成测试使用的文件目录

std::string MakeUniqueBaseDir() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    return "/service/user_avatar_test_" + std::to_string(::getpid()) + "_" +
           std::to_string(nonce);
} // MakeUniqueBaseDir：生成进程与时间双重隔离的 Etcd 测试目录

TEST(UserAvatarFileAdapterTest, FailsClosedWithoutDiscoveredFileService) {
    auto service_manager = std::make_shared<im::rpc::ServiceManager>();
    const std::string service_name = "/service/missing_file_service";
    service_manager->declared(service_name);
    im::user::BrpcUserAvatarStorage storage(service_manager, service_name);

    std::string output = "stale";
    EXPECT_FALSE(storage.Upload("request-upload", "user-1", "avatar", &output));
    EXPECT_TRUE(output.empty());
    output = "stale";
    EXPECT_FALSE(storage.Download("request-download", "missing-file", &output));
    EXPECT_TRUE(output.empty());
    std::unordered_map<std::string, std::string> avatars{{"stale", "value"}};
    EXPECT_FALSE(storage.DownloadMany(
        "request-batch", {"missing-file"}, &avatars));
    EXPECT_TRUE(avatars.empty());
} // FailsClosedWithoutDiscoveredFileService：验证文件服务未发现时头像读写安全失败且不泄漏旧输出

class UserAvatarFileIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(IsEtcdAvailable())
            << "正式头像集成测试要求临时 Etcd 已启动，禁止跳过";
        _storage_dir = MakeTempDir();
        ASSERT_FALSE(_storage_dir.empty());
        const int port = FindAvailablePort();
        ASSERT_GT(port, 0);

        _base_dir = MakeUniqueBaseDir();
        _service_name = _base_dir + "/file_service";
        _instance_key = _service_name + "/instance";
        const std::string access_host = "127.0.0.1:" + std::to_string(port);

        im::service::ServerBuilder builder;
        builder.make_rpc_server(
            new im::file::FileServiceImpl(
                std::make_shared<im::storage::LocalFileStorage>(_storage_dir)),
            static_cast<std::uint16_t>(port), -1, 2);
        builder.make_registry_object(kEtcdHost, _instance_key, access_host);
        _file_server = builder.build();
        ASSERT_NE(_file_server, nullptr);

        _service_manager = std::make_shared<im::rpc::ServiceManager>();
        _service_manager->declared(_service_name);
        const auto online_callback =
            [manager = _service_manager](const std::string& key,
                                         const std::string& value) {
                manager->onServiceOnline(key, value);
            };
        const auto offline_callback =
            [manager = _service_manager](const std::string& key,
                                         const std::string& value) {
                manager->onServiceOffline(key, value);
            };
        _discovery = std::make_shared<im::etcd::Discovery>(
            kEtcdHost, _base_dir, online_callback, offline_callback);
        _avatar_storage = std::make_unique<im::user::BrpcUserAvatarStorage>(
            _service_manager, _service_name);
    } // SetUp：启动带唯一 Etcd 注册键的真实文件服务并创建头像存储适配器

    void TearDown() override {
        _avatar_storage.reset();
        _discovery.reset();
        if (_file_server != nullptr) {
            _file_server->Stop();
            _file_server.reset();
        }
        if (!_instance_key.empty()) {
            ::etcd::Client(kEtcdHost).rm(_instance_key).get();
        }
        if (!_storage_dir.empty()) {
            std::filesystem::remove_all(_storage_dir);
        }
    } // TearDown：停止真实文件服务并精确清理本测试的注册键和临时文件

    std::string _storage_dir;
    std::string _base_dir;
    std::string _service_name;
    std::string _instance_key;
    im::service::Server::ptr _file_server;
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    im::etcd::Discovery::ptr _discovery;
    std::unique_ptr<im::user::BrpcUserAvatarStorage> _avatar_storage;
};

TEST_F(UserAvatarFileIntegrationTest, UploadsAndDownloadsBinaryAvatarThroughDiscovery) {
    const std::string avatar("PNG\0avatar\xFF", 11U);
    std::string file_id;
    bool uploaded = false;
    for (int attempt = 0; attempt < 50 && !uploaded; ++attempt) {
        uploaded = _avatar_storage->Upload(
            "request-upload", "user-avatar", avatar, &file_id);
        if (!uploaded) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    ASSERT_TRUE(uploaded);
    ASSERT_FALSE(file_id.empty());

    std::string downloaded;
    ASSERT_TRUE(_avatar_storage->Download(
        "request-download", file_id, &downloaded));
    EXPECT_EQ(downloaded, avatar);

    std::unordered_map<std::string, std::string> avatars;
    ASSERT_TRUE(_avatar_storage->DownloadMany(
        "request-batch", {file_id}, &avatars));
    ASSERT_EQ(avatars.size(), 1U);
    EXPECT_EQ(avatars.at(file_id), avatar);
} // UploadsAndDownloadsBinaryAvatarThroughDiscovery：验证 Etcd 发现后的真实文件 RPC 可往返包含零字节的头像

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    im::logging::LoggerConfig config;
    config.name = "user-avatar-file-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);
    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行用户头像文件服务集成测试
