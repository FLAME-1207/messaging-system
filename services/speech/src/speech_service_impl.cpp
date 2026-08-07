#include "im/speech/speech_service_impl.h"

#include "im/logging/logger.h"

#include <brpc/closure_guard.h>

#include <utility>

namespace im::speech {

SpeechServiceImpl::SpeechServiceImpl(AsrClient::ptr asr_client)
    : _asr_client(std::move(asr_client)) {
} // SpeechServiceImpl：保存注入的语音识别客户端

void SpeechServiceImpl::SpeechRecognition(google::protobuf::RpcController* controller,
                                          const ::bite_im::SpeechRecognitionReq* request,
                                          ::bite_im::SpeechRecognitionRsp* response,
                                          google::protobuf::Closure* done) {
    static_cast<void>(controller);
    brpc::ClosureGuard done_guard(done);

    std::string err;
    const std::string result = _asr_client->Recognize(request->speech_content(), err);
    if (result.empty()) {
        IM_LOG_ERROR("语音识别失败：{}", err);
        response->set_request_id(request->request_id());
        response->set_success(false);
        response->set_errmsg("语音识别失败:" + err);
        return;
    }
    response->set_request_id(request->request_id());
    response->set_success(true);
    response->set_recognition_result(result);
} // SpeechRecognition：调用 ASR 客户端识别音频，成功返回识别文本，失败返回错误信息

} // namespace im::speech
