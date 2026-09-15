#include "im/qt/speech_api.h"

#include "im/qt/attachment_policy.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/voice_policy.h"

#include "speech_recognition.qpb.h"

#include <utility>

namespace im::qt {

SpeechApi::SpeechApi(const ProtobufHttpClient* client)
    : _client(client) {
} // SpeechApi：保存模拟语音识别路由使用的公共 Protobuf 客户端

void SpeechApi::recognize(QString sessionId,
                          QByteArray content,
                          SpeechRecognitionCallback callback) {
    if (!callback) {
        return;
    }
    QString validation_error;
    if (_client == nullptr || sessionId.isEmpty()
        || !validateVoiceContent(content, &validation_error)) {
        SpeechRecognitionResult result;
        result.error.code = ClientErrorCode::InvalidRequest;
        result.error.message = validation_error.isEmpty()
            ? QStringLiteral("语音识别 API 未正确初始化")
            : validation_error;
        callback(std::move(result));
        return;
    }
    bite_im::SpeechRecognitionReq request;
    request.setSessionId(std::move(sessionId));
    request.setSpeechContent(std::move(content));
    _client->postWithTimeout<bite_im::SpeechRecognitionReq,
                             bite_im::SpeechRecognitionRsp>(
        QStringLiteral("/service/speech/recognition"), std::move(request),
        kAttachmentRequestTimeout,
        [callback = std::move(callback)](auto apiResult) mutable {
            SpeechRecognitionResult result;
            result.error = std::move(apiResult.error);
            if (result.isOk()
                && (!apiResult.response.hasRecognitionResult()
                    || apiResult.response.recognitionResult().isEmpty())) {
                result.error.code = ClientErrorCode::MalformedProtobuf;
                result.error.message = QStringLiteral("识别响应缺少非空结果");
            } else if (result.isOk()) {
                result.text = apiResult.response.recognitionResult();
            }
            callback(std::move(result));
        });
} // recognize：以 30 秒总期限提交合法 PCM 并严格要求非空识别结果

} // namespace im::qt
