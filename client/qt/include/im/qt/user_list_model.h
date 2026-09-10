#pragma once

#include "im/qt/friend_service.h"

#include <QAbstractListModel>

namespace im::qt {

class UserListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        UserIdRole = Qt::UserRole + 1,
        NicknameRole,
        DescriptionRole,
        PhoneRole,
        AvatarRole,
    };

    explicit UserListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index,
                  int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setUsers(QList<FriendUser> users);
    [[nodiscard]] const FriendUser* userAt(int row) const;

private:
    QList<FriendUser> _users;
};

} // namespace im::qt
