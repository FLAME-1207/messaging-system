#include "im/qt/file_api.h"

#include "im/qt/attachment_policy.h"
#include "im/qt/protobuf_http_client.h"

#include "file.qpb.h"

#include <utility>

namespace im::qt {
namespace {

FileDownloadResult InvalidDownload(QString message) {
    FileDownloadResult result;
    result.error.code = ClientErrorCode::InvalidRequest;
    result.error.message = std::move(message);
    return result;
} // InvalidDownload：构造不会发出网络请求的单文件下载参数错误

} // namespace

FileApi::FileApi(const ProtobufHttpClient* client)
    : _client(client) {
} // FileApi：保存公共 Protobuf HTTP 客户端

void FileApi::fetchSingle(QString sessionId,
                          QString fileId,
                          FileDownloadCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || sessionId.isEmpty() || fileId.isEmpty()) {
        callback(InvalidDownload(QStringLiteral("单文件下载参数无效")));
        return;
    }
    const QString requested_file_id = fileId;
    bite_im::GetSingleFileReq request;
    request.setSessionId(std::move(sessionId));
    request.setFileId(std::move(fileId));
    _client->postWithTimeout<bite_im::GetSingleFileReq,
                             bite_im::GetSingleFileRsp>(
        QStringLiteral("/service/file/get_single_file"), std::move(request),
        kAttachmentRequestTimeout,
        [callback = std::move(callback), requested_file_id](auto result) mutable {
            FileDownloadResult download;
            download.error = std::move(result.error);
            if (!download.isOk()) {
                callback(std::move(download));
                return;
            }
            if (!result.response.hasFileData()
                || result.response.fileData().fileId() != requested_file_id) {
                download.error.code = ClientErrorCode::MalformedProtobuf;
                download.error.message = QStringLiteral(
                    "单文件响应缺少正文或文件 ID 不匹配");
                callback(std::move(download));
                return;
            }
            download.fileId = requested_file_id;
            download.content = result.response.fileData().fileContent();
            callback(std::move(download));
        });
} // fetchSingle：按 30 秒总期限下载并严格校验单文件响应与回显 ID

} // namespace im::qt
