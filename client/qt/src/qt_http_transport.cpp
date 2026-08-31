#include "im/qt/qt_http_transport.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QVariant>

#include <memory>
#include <utility>

namespace im::qt {
namespace {

struct ReplyState {
    bool completed = false;
    HttpCallback callback;
};

ClientError makeTransportError(ClientErrorCode code,
                               QString message,
                               int httpStatus = 0) {
    ClientError error;
    error.code = code;
    error.message = std::move(message);
    error.httpStatus = httpStatus;
    return error;
} // makeTransportError：构造不包含敏感正文的统一传输错误

} // namespace

QtHttpTransport::QtHttpTransport(QObject* parent)
    : QObject(parent),
      _manager(new QNetworkAccessManager(this)) {
} // QtHttpTransport：创建与当前 QObject 线程绑定的长期 HTTP 管理器

void QtHttpTransport::post(HttpRequest request, HttpCallback callback) {
    if (!callback) {
        return;
    }

    if (!request.url.isValid() || request.url.host().isEmpty()
        || (request.url.scheme() != QStringLiteral("http")
            && request.url.scheme() != QStringLiteral("https"))) {
        QTimer::singleShot(0, this, [callback = std::move(callback)]() mutable {
            HttpResult result;
            result.error = makeTransportError(ClientErrorCode::InvalidRequest,
                                              QStringLiteral("HTTP 地址无效"));
            callback(std::move(result));
        });
        return;
    }

    if (request.timeout.count() <= 0) {
        QTimer::singleShot(0, this, [callback = std::move(callback)]() mutable {
            HttpResult result;
            result.error = makeTransportError(ClientErrorCode::InvalidRequest,
                                              QStringLiteral("HTTP 总超时必须大于 0 毫秒"));
            callback(std::move(result));
        });
        return;
    }

    QNetworkRequest networkRequest(request.url);
    networkRequest.setHeader(QNetworkRequest::ContentTypeHeader,
                             QStringLiteral("application/x-protobuf"));

    QNetworkReply* reply = _manager->post(networkRequest, request.body);
    QTimer* deadline = new QTimer(reply);
    deadline->setSingleShot(true);

    auto state = std::make_shared<ReplyState>();
    state->callback = std::move(callback);

    auto takeCallback = [state]() mutable -> HttpCallback {
        if (state->completed) {
            return {};
        }
        state->completed = true;
        return std::move(state->callback);
    }; // takeCallback：以共享门闩取得唯一一次向上层交付结果的权利

    connect(reply, &QNetworkReply::finished, this,
            [reply, deadline, takeCallback]() mutable {
                deadline->stop();

                HttpCallback callback = takeCallback();
                if (!callback) {
                    reply->deleteLater();
                    return;
                }

                HttpResult result;
                result.httpStatus = reply->attribute(
                    QNetworkRequest::HttpStatusCodeAttribute).toInt();

                if (result.httpStatus != 0
                    && (result.httpStatus < 200 || result.httpStatus >= 300)) {
                    result.error = makeTransportError(
                        ClientErrorCode::HttpStatus,
                        QStringLiteral("HTTP 状态码不是 2xx"),
                        result.httpStatus);
                } else if (reply->error() != QNetworkReply::NoError) {
                    const ClientErrorCode code =
                        reply->error() == QNetworkReply::TimeoutError
                            ? ClientErrorCode::Timeout
                            : ClientErrorCode::Network;
                    result.error = makeTransportError(code, reply->errorString(),
                                                      result.httpStatus);
                } else {
                    result.body = reply->readAll();
                }

                reply->deleteLater();
                callback(std::move(result));
            });

    connect(deadline, &QTimer::timeout, this,
            [reply, takeCallback]() mutable {
                HttpCallback callback = takeCallback();
                if (!callback) {
                    return;
                }

                HttpResult result;
                result.error = makeTransportError(ClientErrorCode::Timeout,
                                                  QStringLiteral("HTTP 请求超过总期限"));
                if (!reply->isFinished()) {
                    reply->abort();
                }
                reply->deleteLater();
                callback(std::move(result));
            });

    deadline->start(request.timeout);
} // post：异步发送 Protobuf POST，并统一处理状态码、网络错误、总超时和安全清理

} // namespace im::qt
