#include "im/config/rpc_server_config.h"

#include <gflags/gflags.h>

#include <cstdint>
#include <string>

DEFINE_string(im_rpc_listen_address, "0.0.0.0", "RPC server listen address");
DEFINE_int32(im_rpc_listen_port, 8000, "RPC server listen port");
DEFINE_int32(im_rpc_idle_timeout_s, -1, "RPC idle connection timeout in seconds");
DEFINE_int32(im_rpc_thread_count, 2, "RPC server worker thread count");

namespace im::config {

bool ValidateRpcServerConfig(
    const RpcServerConfig& config,
    std::string* error_message) {
    if (error_message != nullptr) {
        error_message->clear();
    }

    if (config.listen_address.empty()) {
        if (error_message != nullptr) {
            *error_message = "RPC listen address must not be empty";
        }
        return false;
    }

    if (config.listen_port < kMinimumRpcPort || config.listen_port > kMaximumRpcPort) {
        if (error_message != nullptr) {
            *error_message = "RPC listen port must be between 1 and 65535";
        }
        return false;
    }

    if (config.idle_timeout_seconds < kDisabledIdleTimeoutSeconds) {
        if (error_message != nullptr) {
            *error_message = "RPC idle timeout must be -1 or greater";
        }
        return false;
    }

    if (config.thread_count < kMinimumRpcServerThreads ||
        config.thread_count > kMaximumRpcServerThreads) {
        if (error_message != nullptr) {
            *error_message = "RPC thread count must be between 1 and 64";
        }
        return false;
    }

    return true;
} // ValidateRpcServerConfig：校验 RPC 服务监听地址、端口、空闲超时和线程数配置

bool ParseRpcServerConfigFlags(
    int* argc,
    char*** argv,
    RpcServerConfig* config,
    std::string* error_message) {
    if (error_message != nullptr) {
        error_message->clear();
    }

    if (argc == nullptr || argv == nullptr || *argv == nullptr || config == nullptr) {
        if (error_message != nullptr) {
            *error_message = "RPC flag parser arguments must not be null";
        }
        return false;
    }

    google::ParseCommandLineFlags(argc, argv, true);

    config->listen_address = FLAGS_im_rpc_listen_address;
    config->listen_port = static_cast<int>(FLAGS_im_rpc_listen_port);
    config->idle_timeout_seconds = static_cast<int>(FLAGS_im_rpc_idle_timeout_s);
    config->thread_count = static_cast<int>(FLAGS_im_rpc_thread_count);

    return ValidateRpcServerConfig(*config, error_message);
} // ParseRpcServerConfigFlags：解析 gflags 命令行参数并生成经过校验的 RPC 服务配置

} // namespace im::config
