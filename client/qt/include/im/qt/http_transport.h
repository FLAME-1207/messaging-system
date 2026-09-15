#pragma once

#include "im/qt/client_error.h"

#include <QByteArray>
#include <QUrl>

#include <chrono>
#include <functional>

namespace im::qt {

struct HttpRequest {
    QUrl url;
    QByteArray body;
    std::chrono::milliseconds timeout{5000};
};

struct HttpResult {
    ClientError error;
    QByteArray body;
    int httpStatus = 0;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断 HTTP 传输是否成功并可交给协议层解析
};

using HttpCallback = std::function<void(HttpResult)>;

class HttpTransport {
public:
    virtual ~HttpTransport() = default; // ~HttpTransport：允许通过抽象传输接口安全销毁具体实现

    virtual void post(HttpRequest request, HttpCallback callback) = 0;
    virtual void cancelAll() {
    } // cancelAll：为账号生命周期提供可选的全部在途请求物理取消入口
};

} // namespace im::qt
