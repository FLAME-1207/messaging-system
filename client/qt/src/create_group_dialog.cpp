#include "im/qt/create_group_dialog.h"

#include "im/qt/session_controller.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <utility>

namespace im::qt {

CreateGroupDialog::CreateGroupDialog(SessionController* controller,
                                     QList<FriendUser> friends,
                                     QString currentUserId,
                                     QWidget* parent)
    : QDialog(parent),
      _controller(controller),
      _current_user_id(std::move(currentUserId)),
      _name_edit(new QLineEdit(this)),
      _member_list(new QListWidget(this)),
      _status_label(new QLabel(this)),
      _submit_button(new QPushButton(QStringLiteral("创建群聊"), this)) {
    setObjectName(QStringLiteral("createGroupDialog"));
    setWindowTitle(QStringLiteral("创建群聊"));
    setWindowModality(Qt::WindowModal);
    setMinimumSize(500, 560);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(12);
    auto* title = new QLabel(QStringLiteral("创建群聊"), this);
    title->setObjectName(QStringLiteral("dialogTitle"));
    auto* name_label = new QLabel(QStringLiteral("群聊名称（1～32 个字符）"), this);
    name_label->setObjectName(QStringLiteral("groupFormLabel"));
    _name_edit->setObjectName(QStringLiteral("groupNameEdit"));
    _name_edit->setText(QStringLiteral("新的群聊"));
    _name_edit->selectAll();
    auto* member_label = new QLabel(
        QStringLiteral("选择好友（至少 2 位，你会自动加入）"), this);
    member_label->setObjectName(QStringLiteral("groupFormLabel"));
    _member_list->setObjectName(QStringLiteral("groupMemberList"));
    _member_list->setSelectionMode(QAbstractItemView::NoSelection);
    for (const auto& user : friends) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1  ·  %2").arg(user.nickname, user.userId),
            _member_list);
        item->setData(Qt::UserRole, user.userId);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }
    _status_label->setObjectName(QStringLiteral("groupCreateStatus"));
    _status_label->setWordWrap(true);
    auto* actions = new QHBoxLayout;
    auto* cancel = new QPushButton(QStringLiteral("取消"), this);
    cancel->setObjectName(QStringLiteral("groupCancelButton"));
    _submit_button->setObjectName(QStringLiteral("groupCreateButton"));
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(_submit_button);

    root->addWidget(title);
    root->addWidget(name_label);
    root->addWidget(_name_edit);
    root->addWidget(member_label);
    root->addWidget(_member_list, 1);
    root->addWidget(_status_label);
    root->addLayout(actions);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(_submit_button, &QPushButton::clicked,
            this, &CreateGroupDialog::submit);
    if (_controller != nullptr) {
        connect(_controller, &SessionController::createStateChanged,
                this, &CreateGroupDialog::refreshState);
    }
    refreshState();
} // CreateGroupDialog：创建可命名、可多选好友且自动加入当前用户的群聊对话框

void CreateGroupDialog::submit() {
    if (_controller == nullptr) {
        return;
    }
    _controller->createGroup(_name_edit->text(), selectedFriendIds(),
                             _current_user_id);
    refreshState();
} // submit：收集群名和已选好友并交给控制器二次校验

void CreateGroupDialog::refreshState() {
    const auto state = _controller == nullptr
        ? SessionController::CreateState::Failed
        : _controller->createState();
    const bool busy = state == SessionController::CreateState::Submitting;
    _name_edit->setEnabled(!busy);
    _member_list->setEnabled(!busy);
    _submit_button->setEnabled(!busy);
    _submit_button->setText(busy
        ? QStringLiteral("正在创建…") : QStringLiteral("创建群聊"));
    _status_label->setText(_controller == nullptr
        ? QStringLiteral("会话服务尚未接入") : _controller->createMessage());
    _status_label->setProperty(
        "error", state == SessionController::CreateState::Failed);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
    if (state == SessionController::CreateState::Succeeded) {
        accept();
    }
} // refreshState：根据创建状态锁定输入、展示错误或关闭成功对话框

QList<QString> CreateGroupDialog::selectedFriendIds() const {
    QList<QString> ids;
    for (int row = 0; row < _member_list->count(); ++row) {
        const auto* item = _member_list->item(row);
        if (item->checkState() == Qt::Checked) {
            ids.push_back(item->data(Qt::UserRole).toString());
        }
    }
    return ids;
} // selectedFriendIds：返回勾选行中去界面化的好友 ID 列表

} // namespace im::qt
