#include "im/file/file_service_impl.h"
#include "im/service/options.h"
#include "im/service/server.h"
#include "im/storage/local_file_storage.h"

#include <cstdint>
#include <memory>
#include <utility>

DEFINE_string(storage_path, "./data/", "文件存储目录");

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return 1;
    }

    im::storage::LocalFileStorage::ptr storage =
        std::make_shared<im::storage::LocalFileStorage>(FLAGS_storage_path);
    im::service::ServerBuilder builder;
    builder.make_rpc_server(
        new im::file::FileServiceImpl(std::move(storage)),
        static_cast<std::uint16_t>(FLAGS_listen_port),
        FLAGS_rpc_timeout,
        static_cast<std::uint8_t>(FLAGS_rpc_threads));
    builder.make_registry_object(
        FLAGS_registry_host,
        im::service::BuildServiceKey(FLAGS_base_service, FLAGS_instance_name),
        FLAGS_access_host);
    const im::service::Server::ptr server = builder.build();
    if (server == nullptr) {
        return 1;
    }
    server->Start();
    return 0;
} // main：初始化日志与参数，组装文件存储服务并注册 Etcd 后阻塞运行
