#include "im/qt/message_service.h"

namespace im::qt {

QString ChatMessage::previewText() const {
    switch (kind) {
    case ChatMessageKind::Text:
        return text;
    case ChatMessageKind::Image:
        return QStringLiteral("[图片]");
    case ChatMessageKind::File:
        return fileName.isEmpty()
            ? QStringLiteral("[文件]")
            : QStringLiteral("[文件] %1").arg(fileName);
    case ChatMessageKind::Speech:
        return QStringLiteral("[语音]");
    }
    return {};
} // previewText：把消息类型转换为会话列表可展示的摘要

bool ChatMessage::isVisible() const {
    return kind != ChatMessageKind::Speech;
} // isVisible：判断消息是否属于 Qt-13 可渲染的文字、图片或文件类型

} // namespace im::qt
