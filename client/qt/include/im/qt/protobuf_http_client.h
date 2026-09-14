#pragma once

#include "im/qt/http_transport.h"

#include <QProtobufSerializer>
#include <QUrl>

#include <chrono>
#include <functional>
#include <utility>

namespace im::qt {

template <typename Response>
struct ApiResult {
    Response response;
    ClientError error;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断传输、协议、关联和业务检查是否全部成功
};

template <typename Response>
using ApiCallback = std::function<void(ApiResult<Response>)>;

class ProtobufHttpClient final {
public:
    using RequestIdFactory = std::function<QString()>;

    ProtobufHttpClient(QUrl baseUrl,
                       HttpTransport* transport,
                       std::chrono::milliseconds timeout = std::chrono::milliseconds{5000},
                       RequestIdFactory requestIdFactory = {});

    template <typename Request, typename Response>
    void post(const QString& route,
              Request request,
              ApiCallback<Response> callback) const {
        postWithTimeout<Request, Response>(route, std::move(request), _timeout,
                                           std::move(callback));
    } // post：使用客户端默认总超时发送 Protobuf 请求

    template <typename Request, typename Response>
    void postWithTimeout(const QString& route,
                         Request request,
                         std::chrono::milliseconds timeout,
                         ApiCallback<Response> callback) const {
        if (!callback) {
            return;
        }

        const auto fail = [&callback](ClientErrorCode code,
                                      QString message,
                                      QString requestId = {}) {
            ApiResult<Response> result;
            result.error.code = code;
            result.error.message = std::move(message);
            result.error.requestId = std::move(requestId);
            callback(std::move(result));
        }; // fail：在请求发出前把参数或序列化错误统一交付给调用者

        if (_transport == nullptr || !isBaseUrlValid() || !isRouteValid(route)
            || timeout.count() <= 0) {
            fail(ClientErrorCode::InvalidRequest,
                 QStringLiteral("HTTP 客户端配置或路由无效"));
            return;
        }

        const QString requestId = _requestIdFactory ? _requestIdFactory() : QString{};
        if (requestId.isEmpty()) {
            fail(ClientErrorCode::InvalidRequest,
                 QStringLiteral("请求 ID 生成失败"));
            return;
        }
        request.setRequestId(requestId);

        QProtobufSerializer serializer;
        QByteArray payload = request.serialize(&serializer);
        if (serializer.lastError() != QAbstractProtobufSerializer::Error::None) {
            fail(ClientErrorCode::Serialization,
                 QStringLiteral("Protobuf 请求序列化失败"), requestId);
            return;
        }

        HttpRequest httpRequest;
        httpRequest.url = buildUrl(route);
        httpRequest.body = std::move(payload);
        httpRequest.timeout = timeout;

        _transport->post(std::move(httpRequest),
                         [requestId, callback = std::move(callback)](
                             HttpResult httpResult) mutable {
                             ApiResult<Response> result;

                             if (!httpResult.isOk()) {
                                 result.error = std::move(httpResult.error);
                                 result.error.requestId = requestId;
                                 callback(std::move(result));
                                 return;
                             }

                             QProtobufSerializer responseSerializer;
                             if (httpResult.body.isEmpty()
                                 || !result.response.deserialize(&responseSerializer,
                                                                 httpResult.body)) {
                                 result.error.code = ClientErrorCode::MalformedProtobuf;
                                 result.error.message =
                                     QStringLiteral("Protobuf 响应无法解析");
                             } else if (result.response.requestId() != requestId) {
                                 result.error.code = ClientErrorCode::RequestIdMismatch;
                                 result.error.message =
                                     QStringLiteral("响应 request_id 与请求不一致");
                             } else if (!result.response.success()) {
                                 result.error.code = ClientErrorCode::Business;
                                 result.error.message = result.response.errmsg().isEmpty()
                                     ? QStringLiteral("服务器返回业务失败")
                                     : result.response.errmsg();
                             }

                             result.error.httpStatus = httpResult.httpStatus;
                             result.error.requestId = requestId;
                             callback(std::move(result));
                         });
    } // postWithTimeout：按调用方总期限发送请求并完成关联、协议和业务校验

private:
    [[nodiscard]] bool isBaseUrlValid() const;
    [[nodiscard]] static bool isRouteValid(const QString& route);
    [[nodiscard]] QUrl buildUrl(const QString& route) const;
    [[nodiscard]] static QString createRequestId();

    QUrl _baseUrl;
    HttpTransport* _transport;
    std::chrono::milliseconds _timeout;
    RequestIdFactory _requestIdFactory;
};

} // namespace im::qt
