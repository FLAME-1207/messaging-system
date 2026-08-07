#include "im/service/options.h"
#include "im/service/server.h"
#include "im/speech/mock_asr_client.h"
#include "im/speech/speech_service_impl.h"

#include <cstdint>
#include <memory>
#include <utility>

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return 1;
    }

    im::speech::AsrClient::ptr asr_client = std::make_shared<im::speech::MockAsrClient>();
    im::service::ServerBuilder builder;
    builder.make_rpc_server(
        new im::speech::SpeechServiceImpl(std::move(asr_client)),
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
} // main：初始化日志与参数，组装语音识别服务并注册 Etcd 后阻塞运行
