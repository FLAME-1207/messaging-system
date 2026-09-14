#pragma once

#include "im/qt/attachment_service.h"

namespace im::qt {

class ProtobufHttpClient;

class FileApi final : public AttachmentService {
public:
    explicit FileApi(const ProtobufHttpClient* client);

    void fetchSingle(QString sessionId,
                     QString fileId,
                     FileDownloadCallback callback) override;

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
