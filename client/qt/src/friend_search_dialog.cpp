#include "im/qt/friend_search_dialog.h"

#include "im/qt/friend_controller.h"
#include "im/qt/user_detail_dialog.h"
#include "im/qt/user_list_model.h"

#include <QAbstractItemView>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace im::qt {

FriendSearchDialog::FriendSearchDialog(FriendController* controller,
                                       QWidget* parent)
    : QDialog(parent),
      _controller(controller),
      _model(new UserListModel(this)) {
    setObjectName(QStringLiteral("friendSearchDialog"));
    setWindowTitle(QStringLiteral("搜索新朋友"));
    setMinimumSize(560, 520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(12);
    auto* title = new QLabel(QStringLiteral("搜索新朋友"), this);
    title->setObjectName(QStringLiteral("friendSearchTitle"));
    auto* hint = new QLabel(
        QStringLiteral("可按手机号、用户 ID 或昵称搜索"), this);
    hint->setObjectName(QStringLiteral("friendSearchHint"));
    _search_edit = new QLineEdit(this);
    _search_edit->setObjectName(QStringLiteral("friendSearchEdit"));
    _search_edit->setPlaceholderText(QStringLiteral("输入关键词"));
    _search_edit->setClearButtonEnabled(true);
    _result_view = new QListView(this);
    _result_view->setObjectName(QStringLiteral("friendSearchResultView"));
    _result_view->setModel(_model);
    _result_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _result_view->setSelectionMode(QAbstractItemView::SingleSelection);
    _result_view->setIconSize(QSize(48, 48));
    _result_view->setSpacing(6);
    _status_label = new QLabel(this);
    _status_label->setObjectName(QStringLiteral("friendSearchStatus"));
    _retry_button = new QPushButton(QStringLiteral("重新搜索"), this);
    _retry_button->setObjectName(QStringLiteral("friendSearchRetryButton"));

    root->addWidget(title);
    root->addWidget(hint);
    root->addWidget(_search_edit);
    root->addWidget(_status_label);
    root->addWidget(_retry_button, 0, Qt::AlignLeft);
    root->addWidget(_result_view, 1);

    connect(_search_edit, &QLineEdit::textChanged,
            this, [this](const QString& text) {
                if (_controller != nullptr) {
                    _controller->setSearchText(text);
                }
            });
    connect(_search_edit, &QLineEdit::returnPressed, this, [this]() {
        if (_controller != nullptr) {
            _controller->searchNow();
        }
    });
    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->searchNow();
        }
    });
    connect(_result_view, &QListView::clicked,
            this, &FriendSearchDialog::openSelectedUser);
    if (_controller != nullptr) {
        connect(_controller, &FriendController::searchChanged,
                this, &FriendSearchDialog::refreshSearch);
        _controller->clearSearch();
    }
    refreshSearch();
    _search_edit->setFocus();
} // FriendSearchDialog：建立防抖搜索、结果列表和 2A 详情入口

void FriendSearchDialog::refreshSearch() {
    if (_controller == nullptr) {
        _model->setUsers({});
        _status_label->setText(QStringLiteral("好友服务尚未接入"));
        _retry_button->hide();
        return;
    }
    _model->setUsers(_controller->searchResults());
    _status_label->setText(_controller->searchMessage());
    const bool failed =
        _controller->searchState() == FriendController::SearchState::Failed;
    _status_label->setProperty("error", failed);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
    _retry_button->setVisible(failed && !_controller->searchText().isEmpty());
} // refreshSearch：同步最新搜索模型并区分空态、进度和可重试错误

void FriendSearchDialog::openSelectedUser(const QModelIndex& index) {
    const FriendUser* user = _model->userAt(index.row());
    if (user == nullptr) {
        return;
    }
    auto* dialog = new UserDetailDialog(_controller, *user, true, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->open();
} // openSelectedUser：按 2A 从搜索行进入可发送申请的用户详情

} // namespace im::qt
