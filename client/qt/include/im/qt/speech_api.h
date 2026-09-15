#pragma once

#include "im/qt/speech_service.h"

namespace im::qt {

class ProtobufHttpClient;

class SpeechApi final : public SpeechService {
public:
    explicit SpeechApi(const ProtobufHttpClient* client);

    void recognize(QString sessionId,
                   QByteArray content,
                   SpeechRecognitionCallback callback) override;

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
