#pragma once

#include <QString>

namespace im::qt {

enum class ClientErrorCode {
    None,
    InvalidRequest,
    Serialization,
    Timeout,
    Network,
    HttpStatus,
    MalformedProtobuf,
    RequestIdMismatch,
    Business,
};

struct ClientError {
    ClientErrorCode code = ClientErrorCode::None;
    QString message;
    int httpStatus = 0;
    QString requestId;

    [[nodiscard]] bool isOk() const {
        return code == ClientErrorCode::None;
    } // isOk：判断当前结果是否没有任何客户端错误
};

} // namespace im::qt
