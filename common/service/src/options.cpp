#include "im/service/options.h"

#include "im/logging/logger.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>

DEFINE_bool(run_mode, false, "程序的运行模式，false-调试； true-发布；");
DEFINE_string(log_file, "", "发布模式下，用于指定日志的输出文件");
DEFINE_int32(log_level, 0, "发布模式下，用于指定日志输出等级");
DEFINE_string(registry_host, "http://127.0.0.1:2379", "服务注册中心地址");
DEFINE_string(base_service, "/service", "服务监控根目录");
DEFINE_string(instance_name, "/instance", "当前实例名称");
DEFINE_string(access_host, "127.0.0.1:10000", "当前实例的外部访问地址");
DEFINE_int32(listen_port, 10000, "Rpc服务器监听端口");
DEFINE_int32(rpc_timeout, -1, "Rpc调用超时时间");
DEFINE_int32(rpc_threads, 1, "Rpc的IO线程数量");

namespace im::service {

std::string BuildServiceKey(const std::string& base_service, const std::string& instance_name) {
    return base_service + instance_name;
} // BuildServiceKey：把服务监控根目录与实例名称原样拼接作为 Etcd 注册 key

bool InitFromFlags(int* argc, char*** argv) {
    if (argc == nullptr || argv == nullptr || *argv == nullptr) {
        return false;
    }
    google::ParseCommandLineFlags(argc, argv, true);

    im::logging::LoggerConfig config;
    config.name = "im-service";
    // 老师约定 log_level=0 输出最详细日志，等级值越大越精简，直接映射到项目日志枚举
    config.level = static_cast<im::logging::LogLevel>(
        std::min(FLAGS_log_level, static_cast<int32_t>(im::logging::LogLevel::critical)));
    if (FLAGS_run_mode) {
        // 发布模式写入日志文件，调试模式只输出到控制台
        config.file_enabled = true;
        config.file_path = FLAGS_log_file;
    }

    std::string error_message;
    return im::logging::Initialize(config, &error_message);
} // InitFromFlags：解析 gflags 命令行参数，并按照运行模式初始化项目日志

} // namespace im::service
