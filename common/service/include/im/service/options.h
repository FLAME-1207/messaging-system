#pragma once

#include <gflags/gflags.h>

#include <string>

// 统一服务参数：DEFINE 定义在 common/service/src/options.cpp，各服务 main 用 DECLARE 引用
DECLARE_bool(run_mode);
DECLARE_string(log_file);
DECLARE_int32(log_level);
DECLARE_string(registry_host);
DECLARE_string(base_service);
DECLARE_string(instance_name);
DECLARE_string(access_host);
DECLARE_int32(listen_port);
DECLARE_int32(rpc_timeout);
DECLARE_int32(rpc_threads);

namespace im::service {

// BuildServiceKey：把服务监控根目录与实例名称拼接为 Etcd 注册 key
std::string BuildServiceKey(const std::string& base_service, const std::string& instance_name);

// InitFromFlags：解析 gflags 命令行参数并按照运行模式初始化日志，返回是否初始化成功
bool InitFromFlags(int* argc, char*** argv);

} // namespace im::service
