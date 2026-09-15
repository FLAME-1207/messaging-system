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
    return true;
} // isVisible：判断当前四种已支持消息都可进入 Qt-14 气泡模型

} // namespace im::qt
