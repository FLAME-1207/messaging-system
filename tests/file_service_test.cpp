#include "im/storage/local_file_storage.h"

#include "im/etcd/discovery.h"
#include "im/file/file_service_impl.h"
#include "im/id/uuid.h"
#include "im/logging/logger.h"
#include "im/service/server.h"
#include "file.pb.h"

#include <brpc/channel.h>
#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <etcd/Client.hpp>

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
#include <vector>

namespace {

constexpr const char* kEtcdHost = "http://127.0.0.1:2379";
constexpr const char* kTestBaseDir = "/service/file_test";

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

std::string MakeTempDir() {
    std::string tmpl = "/tmp/im_file_test_XXXXXX";
    std::vector<char> buffer(tmpl.begin(), tmpl.end());
    buffer.push_back('\0');
    char* result = ::mkdtemp(buffer.data());
    if (result == nullptr) {
        return std::string();
    }
    return std::string(result);
} // MakeTempDir：创建并返回一个临时测试目录

TEST(FileStorageTest, LocalFileStorageWritesAndReadsBack) {
    const std::string dir = MakeTempDir();
    ASSERT_FALSE(dir.empty());
    const std::string content = "hello im file service";

    im::storage::LocalFileStorage storage(dir);
    std::string err;
    const std::string fid = storage.Put(content, err);
    ASSERT_FALSE(fid.empty());
    EXPECT_TRUE(err.empty());

    std::string read_back;
    EXPECT_TRUE(storage.Get(fid, read_back, err));
    EXPECT_EQ(read_back, content);
    EXPECT_EQ(storage.StoragePath(), dir + "/");

    std::filesystem::remove_all(dir);
} // LocalFileStorageWritesAndReadsBack：验证写入后读取内容一致且目录末尾斜杠被规范化

TEST(FileStorageTest, LocalFileStorageRejectsMissingFile) {
    const std::string dir = MakeTempDir();
    ASSERT_FALSE(dir.empty());
    im::storage::LocalFileStorage storage(dir);

    std::string content;
    std::string err;
    EXPECT_FALSE(storage.Get(im::id::Uuid(), content, err));
    EXPECT_FALSE(err.empty());

    std::filesystem::remove_all(dir);
} // LocalFileStorageRejectsMissingFile：验证读取不存在的文件返回失败并写入错误信息

TEST(FileStorageTest, LocalFileStorageRejectsIllegalFileId) {
    const std::string dir = MakeTempDir();
    ASSERT_FALSE(dir.empty());
    im::storage::LocalFileStorage storage(dir);

    std::string content;
    std::string err;
    EXPECT_FALSE(storage.Get("../../etc/passwd", content, err));
    EXPECT_FALSE(storage.Get("a/b", content, err));
    EXPECT_FALSE(storage.Get("not-a-valid-uuid", content, err));

    std::filesystem::remove_all(dir);
} // LocalFileStorageRejectsIllegalFileId：验证路径穿越与非法格式的文件 ID 被拒绝

TEST(FileStorageTest, LocalFileStorageHandlesEmptyFile) {
    const std::string dir = MakeTempDir();
    ASSERT_FALSE(dir.empty());
    im::storage::LocalFileStorage storage(dir);

    std::string err;
    const std::string fid = storage.Put("", err);
    ASSERT_FALSE(fid.empty());

    std::string content;
    EXPECT_TRUE(storage.Get(fid, content, err));
    EXPECT_TRUE(content.empty());

    std::filesystem::remove_all(dir);
} // LocalFileStorageHandlesEmptyFile：验证零字节空文件上传后下载返回成功且内容为空（与缺失区分）

TEST(FileStorageTest, FileServiceRpcUploadAndDownloadViaRpc) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    const std::string dir = MakeTempDir();
    ASSERT_FALSE(dir.empty());
    const int port = FindAvailablePort();
    ASSERT_GT(port, 0);
    const std::string service_name = std::string(kTestBaseDir) + "/file_service/instance";
    const std::string access_host = "127.0.0.1:" + std::to_string(port);

    im::service::ServerBuilder builder;
    builder.make_rpc_server(
        new im::file::FileServiceImpl(std::make_shared<im::storage::LocalFileStorage>(dir)),
        static_cast<std::uint16_t>(port), -1, 2);
    builder.make_registry_object(kEtcdHost, service_name, access_host);
    const im::service::Server::ptr server = builder.build();
    ASSERT_NE(server, nullptr);

    brpc::ChannelOptions options;
    options.max_retry = 0;
    brpc::Channel channel;
    ASSERT_EQ(channel.Init("127.0.0.1", port, &options), 0);
    ::bite_im::FileService_Stub stub(&channel);

    // 单文件上传后下载往返，内容为 256KB 覆盖大小边界
    const std::string big_content(256 * 1024, 'x');
    ::bite_im::PutSingleFileReq put_req;
    put_req.set_request_id("req-put");
    put_req.mutable_file_data()->set_file_name("big.bin");
    put_req.mutable_file_data()->set_file_size(static_cast<google::protobuf::int64>(big_content.size()));
    put_req.mutable_file_data()->set_file_content(big_content);
    ::bite_im::PutSingleFileRsp put_rsp;
    brpc::Controller put_ctl;
    stub.PutSingleFile(&put_ctl, &put_req, &put_rsp, nullptr);
    ASSERT_FALSE(put_ctl.Failed());
    EXPECT_TRUE(put_rsp.success());
    ASSERT_FALSE(put_rsp.file_info().file_id().empty());

    ::bite_im::GetSingleFileReq get_req;
    get_req.set_request_id("req-get");
    get_req.set_file_id(put_rsp.file_info().file_id());
    ::bite_im::GetSingleFileRsp get_rsp;
    brpc::Controller get_ctl;
    stub.GetSingleFile(&get_ctl, &get_req, &get_rsp, nullptr);
    ASSERT_FALSE(get_ctl.Failed());
    EXPECT_TRUE(get_rsp.success());
    EXPECT_EQ(get_rsp.file_data().file_content(), big_content);

    // 下载缺失文件返回失败与错误信息
    ::bite_im::GetSingleFileReq missing_req;
    missing_req.set_request_id("req-missing");
    missing_req.set_file_id(im::id::Uuid());
    ::bite_im::GetSingleFileRsp missing_rsp;
    brpc::Controller missing_ctl;
    stub.GetSingleFile(&missing_ctl, &missing_req, &missing_rsp, nullptr);
    ASSERT_FALSE(missing_ctl.Failed());
    EXPECT_FALSE(missing_rsp.success());
    EXPECT_FALSE(missing_rsp.errmsg().empty());

    // 批量上传后批量下载往返
    ::bite_im::PutMultiFileReq multi_put_req;
    multi_put_req.set_request_id("req-multi-put");
    ::bite_im::FileUploadData* first = multi_put_req.add_file_data();
    first->set_file_name("a.txt");
    first->set_file_content("aaa");
    ::bite_im::FileUploadData* second = multi_put_req.add_file_data();
    second->set_file_name("b.txt");
    second->set_file_content("bbb");
    ::bite_im::PutMultiFileRsp multi_put_rsp;
    brpc::Controller multi_put_ctl;
    stub.PutMultiFile(&multi_put_ctl, &multi_put_req, &multi_put_rsp, nullptr);
    ASSERT_FALSE(multi_put_ctl.Failed());
    EXPECT_TRUE(multi_put_rsp.success());
    ASSERT_EQ(multi_put_rsp.file_info_size(), 2);

    ::bite_im::GetMultiFileReq multi_get_req;
    multi_get_req.set_request_id("req-multi-get");
    multi_get_req.add_file_id_list(multi_put_rsp.file_info(0).file_id());
    multi_get_req.add_file_id_list(multi_put_rsp.file_info(1).file_id());
    ::bite_im::GetMultiFileRsp multi_get_rsp;
    brpc::Controller multi_get_ctl;
    stub.GetMultiFile(&multi_get_ctl, &multi_get_req, &multi_get_rsp, nullptr);
    ASSERT_FALSE(multi_get_ctl.Failed());
    EXPECT_TRUE(multi_get_rsp.success());
    EXPECT_EQ(multi_get_rsp.file_data_size(), 2);
    EXPECT_EQ(multi_get_rsp.file_data().at(multi_put_rsp.file_info(0).file_id()).file_content(), "aaa");
    EXPECT_EQ(multi_get_rsp.file_data().at(multi_put_rsp.file_info(1).file_id()).file_content(), "bbb");

    server->Stop();
    CleanupTestKeys();
    std::filesystem::remove_all(dir);
} // FileServiceRpcUploadAndDownloadViaRpc：验证真实 RPC 单/批量上传下载往返、缺失文件失败与 256KB 大小边界

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "file-service-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行全部文件服务测试后按测试结果返回退出码
