#pragma once

#include "im/qt/client_error.h"

#include <QByteArray>
#include <QString>

#include <functional>

namespace im::qt {

struct SpeechRecognitionResult {
    ClientError error;
    QString text;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断模拟语音识别请求及结果字段是否完整成功
};

using SpeechRecognitionCallback =
    std::function<void(SpeechRecognitionResult)>;

class SpeechService {
public:
    virtual ~SpeechService() = default; // ~SpeechService：允许通过识别服务抽象安全销毁具体 API

    virtual void recognize(QString sessionId,
                           QByteArray content,
                           SpeechRecognitionCallback callback) = 0;
};

} // namespace im::qt
