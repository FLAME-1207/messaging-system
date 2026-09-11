#include "im/qt/session_notification_router.h"

#include "im/qt/session_controller.h"
#include "im/qt/session_proto_mapper.h"

#include "notify.qpb.h"

#include <QProtobufSerializer>

#include <utility>

namespace im::qt {

SessionNotificationRouter::SessionNotificationRouter(
    SessionController* controller,
    QObject* parent)
    : QObject(parent), _controller(controller) {
} // SessionNotificationRouter：保存会话状态控制器作为实时通知落点

bool SessionNotificationRouter::handlePayload(const QByteArray& payload) {
    bite_im::NotifyMessage notification;
    QProtobufSerializer serializer;
    if (!notification.deserialize(&serializer, payload)) {
        return reject(QStringLiteral("实时通知不是有效的 Protobuf"));
    }
    using Type = bite_im::NotifyTypeGadget::NotifyType;
    using Field = bite_im::NotifyMessage::Notify_remarksFields;
    if (notification.notifyType() != Type::CHAT_SESSION_CREATE_NOTIFY) {
        return true;
    }
    if (notification.notify_remarksField() != Field::NewChatSessionInfo
        || !notification.hasNewChatSessionInfo()
        || !notification.newChatSessionInfo().hasChatSessionInfo()) {
        return reject(QStringLiteral("会话通知类型与内容不匹配"));
    }
    ChatSessionSummary session;
    QString mapping_error;
    if (!mapSessionInfo(
            notification.newChatSessionInfo().chatSessionInfo(),
            &session, &mapping_error)) {
        return reject(mapping_error.isEmpty()
            ? QStringLiteral("会话通知字段不完整") : mapping_error);
    }
    if (_controller == nullptr
        || !_controller->applySessionCreated(std::move(session))) {
        return reject(QStringLiteral("会话通知暂无可用账号状态"));
    }
    return true;
} // handlePayload：仅校验并幂等分派新会话通知

bool SessionNotificationRouter::reject(QString reason) {
    emit notificationRejected(reason);
    return false;
} // reject：报告无效会话通知并保持实时连接

} // namespace im::qt
