#include "im/qt/app_config.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QString>
#include <QStringList>

#include <utility>

namespace {

constexpr auto kDefaultHttpUrl = "http://127.0.0.1:9000";
constexpr auto kDefaultWebsocketUrl = "ws://127.0.0.1:9001/ws";

void SetError(QString* error_message, const QString& value) {
    if (error_message != nullptr) {
        *error_message = value;
    }
} // SetError：在调用方提供输出参数时写入配置错误说明

bool HasForbiddenUrlParts(const QUrl& url) {
    return !url.userName().isEmpty() || !url.password().isEmpty() ||
        url.hasQuery() || url.hasFragment();
} // HasForbiddenUrlParts：拒绝把凭据、查询参数或片段混入网关基础地址

} // namespace

namespace im::qt {

AppConfig AppConfig::defaults() {
    return AppConfig(
        QUrl(QString::fromLatin1(kDefaultHttpUrl), QUrl::StrictMode),
        QUrl(QString::fromLatin1(kDefaultWebsocketUrl), QUrl::StrictMode));
} // defaults：创建与服务器网关 9000/9001 默认端口一致的客户端配置

std::optional<AppConfig> AppConfig::fromArguments(
    const QStringList& arguments,
    QString* error_message) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("即时通讯 Qt 客户端"));

    const QCommandLineOption http_option(
        QStringList{QStringLiteral("http-url")},
        QStringLiteral("网关 HTTP 基础地址"),
        QStringLiteral("url"),
        QString::fromLatin1(kDefaultHttpUrl));
    const QCommandLineOption websocket_option(
        QStringList{QStringLiteral("websocket-url")},
        QStringLiteral("网关 WebSocket 完整地址"),
        QStringLiteral("url"),
        QString::fromLatin1(kDefaultWebsocketUrl));
    parser.addOption(http_option);
    parser.addOption(websocket_option);

    if (!parser.parse(arguments)) {
        SetError(error_message, parser.errorText());
        return std::nullopt;
    }

    return fromUrls(
        parser.value(http_option),
        parser.value(websocket_option),
        error_message);
} // fromArguments：解析命令行中的 HTTP 与 WebSocket 地址并执行统一校验

std::optional<AppConfig> AppConfig::fromUrls(
    const QString& http_url,
    const QString& websocket_url,
    QString* error_message) {
    const QUrl parsed_http(http_url, QUrl::StrictMode);
    const QUrl parsed_websocket(websocket_url, QUrl::StrictMode);

    if (!validateHttpUrl(parsed_http, error_message) ||
        !validateWebsocketUrl(parsed_websocket, error_message)) {
        return std::nullopt;
    }

    SetError(error_message, QString{});
    return AppConfig(parsed_http, parsed_websocket);
} // fromUrls：把两条文本地址转换为经过约束的不可变应用配置

const QUrl& AppConfig::httpBaseUrl() const {
    return _http_base_url;
} // httpBaseUrl：返回所有后续 HTTP API 路由使用的网关基础地址

const QUrl& AppConfig::websocketUrl() const {
    return _websocket_url;
} // websocketUrl：返回后续 WebSocket 传输层使用的完整鉴权地址

AppConfig::AppConfig(QUrl http_base_url, QUrl websocket_url)
    : _http_base_url(std::move(http_base_url)),
      _websocket_url(std::move(websocket_url)) {
} // AppConfig：保存已经通过校验的 HTTP 与 WebSocket 地址

bool AppConfig::validateHttpUrl(const QUrl& url, QString* error_message) {
    if (!validateCommonUrl(url, QStringLiteral("HTTP"), error_message)) {
        return false;
    }
    if (url.scheme() != QStringLiteral("http") &&
        url.scheme() != QStringLiteral("https")) {
        SetError(error_message, QStringLiteral("HTTP 地址必须使用 http 或 https 协议"));
        return false;
    }
    if (!url.path().isEmpty() && url.path() != QStringLiteral("/")) {
        SetError(error_message, QStringLiteral("HTTP 基础地址不能包含业务路径"));
        return false;
    }
    return true;
} // validateHttpUrl：限制 HTTP 基础地址的协议并阻止提前拼入业务路由

bool AppConfig::validateWebsocketUrl(const QUrl& url, QString* error_message) {
    if (!validateCommonUrl(url, QStringLiteral("WebSocket"), error_message)) {
        return false;
    }
    if (url.scheme() != QStringLiteral("ws") &&
        url.scheme() != QStringLiteral("wss")) {
        SetError(error_message, QStringLiteral("WebSocket 地址必须使用 ws 或 wss 协议"));
        return false;
    }
    if (url.path() != QStringLiteral("/ws")) {
        SetError(error_message, QStringLiteral("WebSocket 地址路径必须为 /ws"));
        return false;
    }
    return true;
} // validateWebsocketUrl：限制长连接协议并固定服务器实际注册的 ws 路径

bool AppConfig::validateCommonUrl(
    const QUrl& url,
    const QString& display_name,
    QString* error_message) {
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        SetError(error_message, display_name + QStringLiteral(" 地址格式不合法"));
        return false;
    }
    if (HasForbiddenUrlParts(url)) {
        SetError(
            error_message,
            display_name + QStringLiteral(" 地址不能包含凭据、查询参数或片段"));
        return false;
    }
    const int port = url.port(-1);
    if (port != -1 && (port < 1 || port > 65535)) {
        SetError(error_message, display_name + QStringLiteral(" 地址端口不合法"));
        return false;
    }
    return true;
} // validateCommonUrl：校验两类网关地址共享的主机、端口和敏感信息边界

} // namespace im::qt
