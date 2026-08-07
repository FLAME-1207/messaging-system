#pragma once

#include "im/speech/asr_client.h"

#include "speech.pb.h"

namespace im::speech {

// SpeechServiceImpl：实现语音识别 RPC 服务，识别能力通过 AsrClient 抽象注入
class SpeechServiceImpl final : public ::bite_im::SpeechService {
public:
    explicit SpeechServiceImpl(AsrClient::ptr asr_client);

    void SpeechRecognition(google::protobuf::RpcController* controller,
                           const ::bite_im::SpeechRecognitionReq* request,
                           ::bite_im::SpeechRecognitionRsp* response,
                           google::protobuf::Closure* done) override;

private:
    AsrClient::ptr _asr_client;
};

} // namespace im::speech
