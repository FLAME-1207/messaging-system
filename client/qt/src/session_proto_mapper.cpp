#include "im/qt/session_proto_mapper.h"

namespace im::qt {
namespace {

bool MapPreview(const bite_im::MessageInfo& message,
                QString* preview) {
    if (preview == nullptr || !message.hasMessage()) {
        return false;
    }
    const auto& content = message.message();
    using Type = bite_im::MessageTypeGadget::MessageType;
    using Field = bite_im::MessageContent::Msg_contentFields;
    switch (content.messageType()) {
    case Type::STRING:
        if (content.msg_contentField() != Field::StringMessage
            || !content.hasStringMessage()) {
            return false;
        }
        *preview = content.stringMessage().content();
        return true;
    case Type::IMAGE:
        if (content.msg_contentField() != Field::ImageMessage
            || !content.hasImageMessage()) {
            return false;
        }
        *preview = QStringLiteral("[图片]");
        return true;
    case Type::FILE:
        if (content.msg_contentField() != Field::FileMessage
            || !content.hasFileMessage()) {
            return false;
        }
        *preview = QStringLiteral("[文件]");
        return true;
    case Type::SPEECH:
        if (content.msg_contentField() != Field::SpeechMessage
            || !content.hasSpeechMessage()) {
            return false;
        }
        *preview = QStringLiteral("[语音]");
        return true;
    }
    return false;
} // MapPreview：严格校验最后一条消息的类型和 oneof 后生成会话摘要

} // namespace

bool mapSessionInfo(const bite_im::ChatSessionInfo& source,
                    ChatSessionSummary* session,
                    QString* errorMessage) {
    if (session == nullptr || source.chatSessionId().isEmpty()
        || source.chatSessionName().isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("会话响应缺少稳定 ID 或名称");
        }
        return false;
    }
    ChatSessionSummary mapped;
    mapped.sessionId = source.chatSessionId();
    mapped.name = source.chatSessionName();
    mapped.avatar = source.hasAvatar() ? source.avatar() : QByteArray{};
    if (source.hasSingleChatFriendId()) {
        if (source.singleChatFriendId().isEmpty()) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("单聊会话缺少对端用户 ID");
            }
            return false;
        }
        mapped.kind = ChatSessionKind::Single;
        mapped.singlePeerId = source.singleChatFriendId();
    }
    if (source.hasPrevMessage()) {
        if (!MapPreview(source.prevMessage(), &mapped.previewText)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("会话最新消息内容与类型不匹配");
            }
            return false;
        }
        mapped.latestMessageId = source.prevMessage().messageId();
        mapped.latestTimestamp = source.prevMessage().timestamp();
    } else {
        mapped.previewText = QStringLiteral("暂无消息");
    }
    *session = std::move(mapped);
    return true;
} // mapSessionInfo：把完整协议会话映射为客户端稳定域对象

bool mapSessionUser(const bite_im::UserInfo& source,
                    FriendUser* user) {
    if (user == nullptr || source.userId().isEmpty()
        || source.nickname().isEmpty()) {
        return false;
    }
    user->userId = source.userId();
    user->nickname = source.nickname();
    user->description = source.description();
    user->phone = source.phone();
    user->avatar = source.avatar();
    return true;
} // mapSessionUser：把会话成员协议资料映射为复用的用户域对象

} // namespace im::qt
