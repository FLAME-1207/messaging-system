#pragma once

#include "im/qt/http_transport.h"

#include <QObject>
#include <QSet>

class QNetworkAccessManager;
class QNetworkReply;

namespace im::qt {

class QtHttpTransport final : public QObject, public HttpTransport {
    Q_OBJECT

public:
    explicit QtHttpTransport(QObject* parent = nullptr);

    void post(HttpRequest request, HttpCallback callback) override;
    void cancelAll() override;
    [[nodiscard]] int activeRequestCount() const;

private:
    QNetworkAccessManager* _manager;
    QSet<QNetworkReply*> _active_replies;
};

} // namespace im::qt
