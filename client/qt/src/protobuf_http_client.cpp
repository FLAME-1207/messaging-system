#include "im/qt/protobuf_http_client.h"

#include <QUuid>

#include <utility>

namespace im::qt {

ProtobufHttpClient::ProtobufHttpClient(QUrl baseUrl,
                                       HttpTransport* transport,
                                       std::chrono::milliseconds timeout,
                                       RequestIdFactory requestIdFactory)
    : _baseUrl(std::move(baseUrl)),
      _transport(transport),
      _timeout(timeout),
      _requestIdFactory(requestIdFactory ? std::move(requestIdFactory)
                                         : &ProtobufHttpClient::createRequestId) {
} // ProtobufHttpClient：保存网关地址、可替换传输器、总超时和请求 ID 工厂

bool ProtobufHttpClient::isBaseUrlValid() const {
    return _baseUrl.isValid() && !_baseUrl.host().isEmpty()
        && (_baseUrl.scheme() == QStringLiteral("http")
            || _baseUrl.scheme() == QStringLiteral("https"));
} // isBaseUrlValid：确认基础地址可用于 HTTP 或 HTTPS 请求

bool ProtobufHttpClient::isRouteValid(const QString& route) {
    return route.startsWith(QLatin1Char('/')) && !route.startsWith(QStringLiteral("//"))
        && !route.contains(QLatin1Char('?')) && !route.contains(QLatin1Char('#'));
} // isRouteValid：限制 API 路由为不携带查询和片段的绝对路径

QUrl ProtobufHttpClient::buildUrl(const QString& route) const {
    QUrl url = _baseUrl;
    url.setPath(route);
    url.setQuery({});
    url.setFragment({});
    return url;
} // buildUrl：用受校验的路由替换基础地址路径并保留主机端口

QString ProtobufHttpClient::createRequestId() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
} // createRequestId：生成不含花括号的客户端唯一请求 ID

} // namespace im::qt
