#include "im/qt/message_service.h"

namespace im::qt {

QString ChatMessage::previewText() const {
    switch (kind) {
    case ChatMessageKind::Text:
        return text;
    case ChatMessageKind::Image:
        return QStringLiteral("[图片]");
    case ChatMessageKind::File:
        return QStringLiteral("[文件]");
    case ChatMessageKind::Speech:
        return QStringLiteral("[语音]");
    }
    return {};
} // previewText：把消息类型转换为会话列表可展示的摘要

bool ChatMessage::isVisibleText() const {
    return kind == ChatMessageKind::Text;
} // isVisibleText：判断消息是否属于本阶段可渲染的文字类型

} // namespace im::qt
