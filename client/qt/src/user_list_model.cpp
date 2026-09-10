#include "im/qt/user_list_model.h"

#include <QIcon>
#include <QPixmap>
#include <QSet>

#include <utility>

namespace im::qt {

UserListModel::UserListModel(QObject* parent)
    : QAbstractListModel(parent) {
} // UserListModel：创建由 Qt 视图消费的用户列表模型

int UserListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : _users.size();
} // rowCount：返回顶层用户条目数量并拒绝树形子项

QVariant UserListModel::data(const QModelIndex& index, int role) const {
    const FriendUser* user = userAt(index.row());
    if (!index.isValid() || user == nullptr) {
        return {};
    }
    switch (role) {
    case Qt::DisplayRole:
        return user->description.isEmpty()
            ? user->nickname
            : user->nickname + QStringLiteral("\n") + user->description;
    case Qt::DecorationRole: {
        QPixmap avatar;
        return avatar.loadFromData(user->avatar)
            ? QVariant::fromValue(QIcon(avatar)) : QVariant{};
    }
    case UserIdRole:
        return user->userId;
    case NicknameRole:
        return user->nickname;
    case DescriptionRole:
        return user->description;
    case PhoneRole:
        return user->phone;
    case AvatarRole:
        return user->avatar;
    default:
        return {};
    }
} // data：按标准角色和自定义角色提供用户展示与详情数据

QHash<int, QByteArray> UserListModel::roleNames() const {
    return {
        {UserIdRole, "userId"},
        {NicknameRole, "nickname"},
        {DescriptionRole, "description"},
        {PhoneRole, "phone"},
        {AvatarRole, "avatar"},
    };
} // roleNames：公开用户字段角色名称供视图和测试识别

void UserListModel::setUsers(QList<FriendUser> users) {
    QList<FriendUser> normalized;
    QSet<QString> seen;
    normalized.reserve(users.size());
    for (auto& user : users) {
        if (user.userId.isEmpty() || seen.contains(user.userId)) {
            continue;
        }
        seen.insert(user.userId);
        normalized.push_back(std::move(user));
    }
    beginResetModel();
    _users = std::move(normalized);
    endResetModel();
} // setUsers：按用户 ID 去重后原子替换完整模型

const FriendUser* UserListModel::userAt(int row) const {
    return row >= 0 && row < _users.size() ? &_users.at(row) : nullptr;
} // userAt：在行号有效时返回对应用户详情

} // namespace im::qt
