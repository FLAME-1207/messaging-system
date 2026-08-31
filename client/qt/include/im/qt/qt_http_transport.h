#pragma once

#include "im/qt/http_transport.h"

#include <QObject>

class QNetworkAccessManager;

namespace im::qt {

class QtHttpTransport final : public QObject, public HttpTransport {
    Q_OBJECT

public:
    explicit QtHttpTransport(QObject* parent = nullptr);

    void post(HttpRequest request, HttpCallback callback) override;

private:
    QNetworkAccessManager* _manager;
};

} // namespace im::qt
