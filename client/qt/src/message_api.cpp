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
Result InvalidClientResult(QString message =
                               QStringLiteral("消息 API 未正确初始化")) {
    Result result;
    result.error.code = ClientErrorCode::InvalidRequest;
    result.error.message = std::move(message);
    return result;
} // InvalidClientResult：构造协议客户端缺失时的消息错误

template <typename Result>
Result MapMessages(
    ClientError error,
    const QList<bite_im::MessageInfo>& source,
    const QString& requestedSessionId,
    const QString& operationName,
    bool textOnly = false) {
    Result result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    QSet<QString> message_ids;
    for (const auto& info : source) {
        ChatMessage message;
        QString mapping_error;
        const bool mapped = mapMessageInfo(info, &message, &mapping_error);
        if (!mapped || message.sessionId != requestedSessionId
            || message_ids.contains(message.messageId)
            || (textOnly && message.kind != ChatMessageKind::Text)) {
            result.messages.clear();
            result.error.code = ClientErrorCode::MalformedProtobuf;
            result.error.message = !mapped
                ? mapping_error
                : message_ids.contains(message.messageId)
                ? QStringLiteral("%1响应包含重复消息 ID").arg(operationName)
                : message.sessionId != requestedSessionId
                    ? QStringLiteral("%1响应混入其他会话").arg(operationName)
                    : QStringLiteral("%1响应包含非文字消息").arg(operationName);
            return result;
        }
        message_ids.insert(message.messageId);
        result.messages.push_back(std::move(message));
    }
    return result;
} // MapMessages：严格映射消息列表并拒绝重复 ID 与跨会话数据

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
            callback(MapMessages<RecentMessagesResult>(
                std::move(result.error), result.response.msgList(),
                requested_session_id, QStringLiteral("最近消息")));
        });
} // fetchRecent：携带 Session 获取并严格校验指定会话最近消息

void MessageApi::fetchHistory(QString sessionId,
                              QString chatSessionId,
                              qint64 startTime,
                              qint64 endTime,
                              MessageQueryCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || sessionId.isEmpty() || chatSessionId.isEmpty()
        || startTime < 0 || endTime < startTime) {
        callback(InvalidClientResult<MessageQueryResult>(
            QStringLiteral("历史消息请求参数无效")));
        return;
    }
    const QString requested_session_id = chatSessionId;
    bite_im::GetHistoryMsgReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    request.setStartTime(startTime);
    request.setOverTime(endTime);
    _client->post<bite_im::GetHistoryMsgReq, bite_im::GetHistoryMsgRsp>(
        QStringLiteral("/service/message_storage/get_history"),
        std::move(request),
        [callback = std::move(callback), requested_session_id](auto result) mutable {
            callback(MapMessages<MessageQueryResult>(
                std::move(result.error), result.response.msgList(),
                requested_session_id, QStringLiteral("历史消息")));
        });
} // fetchHistory：按秒级闭区间查询并严格映射指定会话历史消息

void MessageApi::searchMessages(QString sessionId,
                                QString chatSessionId,
                                QString keyword,
                                MessageQueryCallback callback) {
    if (!callback) {
        return;
    }
    keyword = keyword.trimmed();
    if (_client == nullptr || sessionId.isEmpty() || chatSessionId.isEmpty()
        || keyword.isEmpty()) {
        callback(InvalidClientResult<MessageQueryResult>(
            QStringLiteral("消息搜索请求参数无效")));
        return;
    }
    const QString requested_session_id = chatSessionId;
    bite_im::MsgSearchReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    request.setSearchKey(std::move(keyword));
    _client->post<bite_im::MsgSearchReq, bite_im::MsgSearchRsp>(
        QStringLiteral("/service/message_storage/search_history"),
        std::move(request),
        [callback = std::move(callback), requested_session_id](auto result) mutable {
            callback(MapMessages<MessageQueryResult>(
                std::move(result.error), result.response.msgList(),
                requested_session_id, QStringLiteral("消息搜索"), true));
        });
} // searchMessages：按关键词搜索并保持消息存储服务的相关性返回顺序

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
