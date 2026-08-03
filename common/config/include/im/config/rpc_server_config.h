#pragma once

#include <string>

namespace im::config {

inline constexpr int kMinimumRpcPort = 1;
inline constexpr int kMaximumRpcPort = 65535;
inline constexpr int kDisabledIdleTimeoutSeconds = -1;
inline constexpr int kMinimumRpcServerThreads = 1;
inline constexpr int kMaximumRpcServerThreads = 64;

struct RpcServerConfig {
    std::string listen_address{"0.0.0.0"};
    int listen_port{8000};
    int idle_timeout_seconds{kDisabledIdleTimeoutSeconds};
    int thread_count{2};
};

bool ValidateRpcServerConfig(
    const RpcServerConfig& config,
    std::string* error_message);

bool ParseRpcServerConfigFlags(
    int* argc,
    char*** argv,
    RpcServerConfig* config,
    std::string* error_message);

} // namespace im::config
