#include "im/qt/message_api.h"

#include "im/qt/message_proto_mapper.h"
#include "im/qt/protobuf_http_client.h"

#include "message_storage.qpb.h"
#include "message_transmit.qpb.h"

#include <QSet>

#include <utility>

namespace im::qt {
namespace {

template <typename Result>
Result InvalidClientResult() {
    Result result;
    result.error.code = ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("消息 API 未正确初始化");
    return result;
} // InvalidClientResult：构造协议客户端缺失时的消息错误

RecentMessagesResult MapRecent(
    ClientError error,
    const QList<bite_im::MessageInfo>& source,
    const QString& requestedSessionId) {
    RecentMessagesResult result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    QSet<QString> message_ids;
    for (const auto& info : source) {
        ChatMessage message;
        QString mapping_error;
        if (!mapMessageInfo(info, &message, &mapping_error)
            || message.sessionId != requestedSessionId
            || message_ids.contains(message.messageId)) {
            result.messages.clear();
            result.error.code = ClientErrorCode::MalformedProtobuf;
            result.error.message = message_ids.contains(message.messageId)
                ? QStringLiteral("最近消息响应包含重复消息 ID")
                : message.sessionId != requestedSessionId
                    ? QStringLiteral("最近消息响应混入其他会话")
                    : mapping_error;
            return result;
        }
        message_ids.insert(message.messageId);
        result.messages.push_back(std::move(message));
    }
    return result;
} // MapRecent：严格映射最近消息并拒绝重复 ID 与跨会话数据

} // namespace

MessageApi::MessageApi(const ProtobufHttpClient* client)
    : _client(client) {
} // MessageApi：保存发送消息 Protobuf 请求的公共客户端

void MessageApi::fetchRecent(QString sessionId,
                             QString chatSessionId,
                             int count,
                             RecentMessagesCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || chatSessionId.isEmpty()
        || count < 1 || count > 100) {
        callback(InvalidClientResult<RecentMessagesResult>());
        return;
    }
    const QString requested_session_id = chatSessionId;
    bite_im::GetRecentMsgReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    request.setMsgCount(count);
    _client->post<bite_im::GetRecentMsgReq, bite_im::GetRecentMsgRsp>(
        QStringLiteral("/service/message_storage/get_recent"),
        std::move(request),
        [callback = std::move(callback), requested_session_id](auto result) mutable {
            callback(MapRecent(std::move(result.error),
                               result.response.msgList(),
                               requested_session_id));
        });
} // fetchRecent：携带 Session 获取并严格校验指定会话最近消息

void MessageApi::sendText(QString sessionId,
                          QString chatSessionId,
                          QString text,
                          SendTextCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || chatSessionId.isEmpty() || text.isEmpty()) {
        callback(InvalidClientResult<SendTextResult>());
        return;
    }
    bite_im::StringMessageInfo string_message;
    string_message.setContent(std::move(text));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::STRING);
    content.setStringMessage(std::move(string_message));
    bite_im::NewMessageReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    request.setMessage(std::move(content));
    _client->post<bite_im::NewMessageReq, bite_im::NewMessageRsp>(
        QStringLiteral("/service/message_transmit/new_message"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            SendTextResult send_result;
            send_result.error = std::move(result.error);
            callback(std::move(send_result));
        });
} // sendText：构造仅含文字 oneof 的请求并交付提交结果

} // namespace im::qt
