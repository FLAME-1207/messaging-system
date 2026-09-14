#pragma once

#include "im/qt/client_error.h"

#include <QByteArray>
#include <QString>

#include <functional>

namespace im::qt {

struct FileDownloadResult {
    ClientError error;
    QString fileId;
    QByteArray content;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断单文件下载是否通过传输、协议与业务校验
};

using FileDownloadCallback = std::function<void(FileDownloadResult)>;

class AttachmentService {
public:
    virtual ~AttachmentService() = default; // ~AttachmentService：允许通过附件服务抽象安全销毁实现

    virtual void fetchSingle(QString sessionId,
                             QString fileId,
                             FileDownloadCallback callback) = 0;
};

} // namespace im::qt
