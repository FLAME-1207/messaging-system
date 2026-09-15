#include "im/qt/message_api.h"

#include "im/qt/attachment_policy.h"
#include "im/qt/message_proto_mapper.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/voice_policy.h"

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
    sendContent(std::move(sessionId), std::move(chatSessionId),
                std::move(content), false, std::move(callback));
} // sendText：构造仅含文字 oneof 的请求并交付提交结果

void MessageApi::sendImage(QString sessionId,
                           QString chatSessionId,
                           QByteArray contentBytes,
                           SendTextCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || sessionId.isEmpty() || chatSessionId.isEmpty()
        || contentBytes.isEmpty() || contentBytes.size() > kMaximumImageBytes) {
        callback(InvalidClientResult<SendTextResult>(
            QStringLiteral("图片消息参数无效或超过 8 MiB")));
        return;
    }
    bite_im::ImageMessageInfo image;
    image.setImageContent(std::move(contentBytes));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::IMAGE);
    content.setImageMessage(std::move(image));
    sendContent(std::move(sessionId), std::move(chatSessionId),
                std::move(content), true, std::move(callback));
} // sendImage：构造无文件 ID 的内联图片 oneof 并按附件期限提交

void MessageApi::sendFile(QString sessionId,
                          QString chatSessionId,
                          QString fileName,
                          QByteArray contentBytes,
                          SendTextCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr || sessionId.isEmpty() || chatSessionId.isEmpty()
        || fileName.isEmpty()
        || fileName.size() > kMaximumAttachmentFileNameLength
        || contentBytes.size() > kMaximumFileBytes) {
        callback(InvalidClientResult<SendTextResult>(
            QStringLiteral("文件消息参数无效或超过 12 MiB")));
        return;
    }
    bite_im::FileMessageInfo file;
    file.setFileName(std::move(fileName));
    file.setFileSize(contentBytes.size());
    file.setFileContents(std::move(contentBytes));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::FILE);
    content.setFileMessage(std::move(file));
    sendContent(std::move(sessionId), std::move(chatSessionId),
                std::move(content), true, std::move(callback));
} // sendFile：构造名称、大小和正文一致且允许零字节的文件 oneof

void MessageApi::sendSpeech(QString sessionId,
                            QString chatSessionId,
                            QByteArray contentBytes,
                            SendTextCallback callback) {
    if (!callback) {
        return;
    }
    QString validation_error;
    if (_client == nullptr || sessionId.isEmpty() || chatSessionId.isEmpty()
        || !validateVoiceContent(contentBytes, &validation_error)) {
        callback(InvalidClientResult<SendTextResult>(
            validation_error.isEmpty()
                ? QStringLiteral("语音消息参数无效") : validation_error));
        return;
    }
    bite_im::SpeechMessageInfo speech;
    speech.setFileContents(std::move(contentBytes));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::SPEECH);
    content.setSpeechMessage(std::move(speech));
    sendContent(std::move(sessionId), std::move(chatSessionId),
                std::move(content), true, std::move(callback));
} // sendSpeech：构造无文件 ID 的固定 PCM oneof 并按附件期限提交

void MessageApi::sendContent(QString sessionId,
                             QString chatSessionId,
                             bite_im::MessageContent content,
                             bool attachment,
                             SendTextCallback callback) {
    bite_im::NewMessageReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    request.setMessage(std::move(content));
    auto complete = [callback = std::move(callback)](auto result) mutable {
            SendTextResult send_result;
            send_result.error = std::move(result.error);
            callback(std::move(send_result));
        }; // complete：把统一新消息响应转换为发送结果
    if (attachment) {
        _client->postWithTimeout<bite_im::NewMessageReq,
                                 bite_im::NewMessageRsp>(
            QStringLiteral("/service/message_transmit/new_message"),
            std::move(request), kAttachmentRequestTimeout,
            std::move(complete));
    } else {
        _client->post<bite_im::NewMessageReq, bite_im::NewMessageRsp>(
            QStringLiteral("/service/message_transmit/new_message"),
            std::move(request), std::move(complete));
    }
} // sendContent：按消息类型选择默认或附件总期限并映射简化响应

} // namespace im::qt
