#include "im/qt/message_proto_mapper.h"

#include <utility>

namespace im::qt {
namespace {

bool Reject(QString reason, QString* errorMessage) {
    if (errorMessage != nullptr) {
        *errorMessage = std::move(reason);
    }
    return false;
} // Reject：向调用者写入消息映射失败原因

} // namespace

bool mapMessageInfo(const bite_im::MessageInfo& source,
                    ChatMessage* message,
                    QString* errorMessage) {
    if (message == nullptr || source.messageId().isEmpty()
        || source.chatSessionId().isEmpty() || source.timestamp() <= 0
        || !source.hasSender() || source.sender().userId().isEmpty()
        || source.sender().nickname().isEmpty() || !source.hasMessage()) {
        return Reject(QStringLiteral("消息响应缺少稳定 ID、会话、时间或发送者"),
                      errorMessage);
    }
    const auto& content = source.message();
    using Type = bite_im::MessageTypeGadget::MessageType;
    using Field = bite_im::MessageContent::Msg_contentFields;
    ChatMessage mapped;
    mapped.messageId = source.messageId();
    mapped.sessionId = source.chatSessionId();
    mapped.timestamp = source.timestamp();
    mapped.senderId = source.sender().userId();
    mapped.senderName = source.sender().nickname();
    switch (content.messageType()) {
    case Type::STRING:
        if (content.msg_contentField() != Field::StringMessage
            || !content.hasStringMessage()
            || content.stringMessage().content().isEmpty()) {
            return Reject(QStringLiteral("文字消息类型与内容不匹配"), errorMessage);
        }
        mapped.kind = ChatMessageKind::Text;
        mapped.text = content.stringMessage().content();
        break;
    case Type::IMAGE:
        if (content.msg_contentField() != Field::ImageMessage
            || !content.hasImageMessage()) {
            return Reject(QStringLiteral("图片消息类型与内容不匹配"), errorMessage);
        }
        mapped.kind = ChatMessageKind::Image;
        break;
    case Type::FILE:
        if (content.msg_contentField() != Field::FileMessage
            || !content.hasFileMessage()) {
            return Reject(QStringLiteral("文件消息类型与内容不匹配"), errorMessage);
        }
        mapped.kind = ChatMessageKind::File;
        break;
    case Type::SPEECH:
        if (content.msg_contentField() != Field::SpeechMessage
            || !content.hasSpeechMessage()) {
            return Reject(QStringLiteral("语音消息类型与内容不匹配"), errorMessage);
        }
        mapped.kind = ChatMessageKind::Speech;
        break;
    default:
        return Reject(QStringLiteral("消息类型超出客户端支持范围"), errorMessage);
    }
    *message = std::move(mapped);
    return true;
} // mapMessageInfo：严格校验消息类型与 oneof 并映射权威消息域对象

} // namespace im::qt
