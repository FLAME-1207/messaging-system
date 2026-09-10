#include "im/qt/friend_notification_router.h"

#include "im/qt/friend_controller.h"
#include "notify.qpb.h"
#include <QProtobufSerializer>
#include <utility>
namespace im::qt {
namespace {
bool MapNotificationUser(const bite_im::UserInfo& source,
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
} // MapNotificationUser：校验并映射通知携带的完整用户资料
} // namespace
FriendNotificationRouter::FriendNotificationRouter(
    FriendController* controller,
    QObject* parent)
    : QObject(parent), _controller(controller) {
} // FriendNotificationRouter：保存好友状态控制器作为通知落点
bool FriendNotificationRouter::handlePayload(const QByteArray& payload) {
    bite_im::NotifyMessage notification;
    QProtobufSerializer serializer;
    if (!notification.deserialize(&serializer, payload)) {
        return reject(QStringLiteral("实时通知不是有效的 Protobuf"));
    }
    using Type = bite_im::NotifyTypeGadget::NotifyType;
    using Field = bite_im::NotifyMessage::Notify_remarksFields;
    switch (notification.notifyType()) {
    case Type::FRIEND_ADD_APPLY_NOTIFY: {
        if (notification.notify_remarksField() != Field::FriendAddApply
            || !notification.hasFriendAddApply()
            || !notification.hasNotifyEventId()
            || notification.notifyEventId().isEmpty()
            || !notification.friendAddApply().hasUserInfo()) {
            return reject(QStringLiteral("好友申请通知字段不完整"));
        }
        PendingFriendApplication application;
        application.eventId = notification.notifyEventId();
        if (!MapNotificationUser(
                notification.friendAddApply().userInfo(),
                &application.sender)) {
            return reject(QStringLiteral("好友申请通知缺少申请人资料"));
        }
        return _controller != nullptr
            && _controller->applyIncomingApplication(std::move(application));
    }
    case Type::FRIEND_ADD_PROCESS_NOTIFY: {
        if (notification.notify_remarksField() != Field::FriendProcessResult
            || !notification.hasFriendProcessResult()
            || !notification.hasNotifyEventId()
            || notification.notifyEventId().isEmpty()
            || !notification.friendProcessResult().hasUserInfo()) {
            return reject(QStringLiteral("好友申请处理通知字段不完整"));
        }
        FriendUser processor;
        if (!MapNotificationUser(
                notification.friendProcessResult().userInfo(), &processor)) {
            return reject(QStringLiteral("好友申请处理通知缺少处理人资料"));
        }
        return _controller != nullptr
            && _controller->applyApplicationProcessed(
                notification.notifyEventId(),
                notification.friendProcessResult().agree(),
                std::move(processor));
    }
    case Type::FRIEND_REMOVE_NOTIFY:
        if (notification.notify_remarksField() != Field::FriendRemove
            || !notification.hasFriendRemove()
            || notification.friendRemove().userId().isEmpty()) {
            return reject(QStringLiteral("好友删除通知字段不完整"));
        }
        return _controller != nullptr
            && _controller->applyFriendRemoved(
                notification.friendRemove().userId());
    case Type::CHAT_SESSION_CREATE_NOTIFY:
        if (notification.notify_remarksField() != Field::NewChatSessionInfo
            || !notification.hasNewChatSessionInfo()) {
            return reject(QStringLiteral("会话通知类型与内容不匹配"));
        }
        emit deferredNotificationReceived(
            static_cast<int>(notification.notifyType()));
        return true;
    case Type::CHAT_MESSAGE_NOTIFY:
        if (notification.notify_remarksField() != Field::NewMessageInfo
            || !notification.hasNewMessageInfo()) {
            return reject(QStringLiteral("消息通知类型与内容不匹配"));
        }
        emit deferredNotificationReceived(
            static_cast<int>(notification.notifyType()));
        return true;
    }
    return reject(QStringLiteral("实时通知类型不受支持"));
} // handlePayload：严格校验通知类型、oneof 和必需字段后分派好友事件
bool FriendNotificationRouter::reject(QString reason) {
    emit notificationRejected(reason);
    return false;
} // reject：报告无效业务通知并让实时连接继续保持
} // namespace im::qt
