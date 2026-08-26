#pragma once

#include <QStringList>
#include <QUrl>

#include <optional>

class QString;

namespace im::qt {

class AppConfig final {
public:
    static AppConfig defaults();
    static std::optional<AppConfig> fromArguments(
        const QStringList& arguments,
        QString* error_message);
    static std::optional<AppConfig> fromUrls(
        const QString& http_url,
        const QString& websocket_url,
        QString* error_message);

    const QUrl& httpBaseUrl() const;
    const QUrl& websocketUrl() const;

private:
    AppConfig(QUrl http_base_url, QUrl websocket_url);

    static bool validateHttpUrl(const QUrl& url, QString* error_message);
    static bool validateWebsocketUrl(const QUrl& url, QString* error_message);
    static bool validateCommonUrl(
        const QUrl& url,
        const QString& display_name,
        QString* error_message);

    QUrl _http_base_url;
    QUrl _websocket_url;
};

} // namespace im::qt
