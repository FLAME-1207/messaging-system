#include "im/qt/message_notification_router.h"

#include "im/qt/message_controller.h"
#include "im/qt/message_proto_mapper.h"

#include "notify.qpb.h"

#include <QProtobufSerializer>

#include <utility>

namespace im::qt {

MessageNotificationRouter::MessageNotificationRouter(
    MessageController* controller,
    QObject* parent)
    : QObject(parent), _controller(controller) {
} // MessageNotificationRouter：保存消息状态控制器作为实时通知落点

bool MessageNotificationRouter::handlePayload(const QByteArray& payload) {
    bite_im::NotifyMessage notification;
    QProtobufSerializer serializer;
    if (!notification.deserialize(&serializer, payload)) {
        return reject(QStringLiteral("实时通知不是有效的 Protobuf"));
    }
    using Type = bite_im::NotifyTypeGadget::NotifyType;
    using Field = bite_im::NotifyMessage::Notify_remarksFields;
    if (notification.notifyType() != Type::CHAT_MESSAGE_NOTIFY) {
        return true;
    }
    if (notification.notify_remarksField() != Field::NewMessageInfo
        || !notification.hasNewMessageInfo()
        || !notification.newMessageInfo().hasMessageInfo()) {
        return reject(QStringLiteral("消息通知类型与内容不匹配"));
    }
    ChatMessage message;
    QString mapping_error;
    if (!mapMessageInfo(notification.newMessageInfo().messageInfo(),
                        &message, &mapping_error)) {
        return reject(mapping_error.isEmpty()
            ? QStringLiteral("消息通知字段不完整") : mapping_error);
    }
    if (_controller == nullptr
        || !_controller->applyIncoming(std::move(message))) {
        return reject(QStringLiteral("消息通知暂无可用账号状态"));
    }
    return true;
} // handlePayload：仅严格校验并按消息 ID 分派新消息通知

bool MessageNotificationRouter::reject(QString reason) {
    emit notificationRejected(reason);
    return false;
} // reject：报告无效消息通知并保持实时连接

} // namespace im::qt
