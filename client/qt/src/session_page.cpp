#include "im/qt/session_page.h"

#include "im/qt/attachment_controller.h"
#include "im/qt/attachment_utils.h"
#include "im/qt/chat_session_list_model.h"
#include "im/qt/create_group_dialog.h"
#include "im/qt/friend_controller.h"
#include "im/qt/message_controller.h"
#include "im/qt/message_history_controller.h"
#include "im/qt/message_history_dialog.h"
#include "im/qt/message_item_delegate.h"
#include "im/qt/message_list_model.h"
#include "im/qt/image_preview_dialog.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/voice_controller.h"

#include <QAbstractItemView>
#include <QDateTime>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextEdit>
#include <QVBoxLayout>

namespace im::qt {
namespace {

void RefreshStateStyle(QLabel* label, bool error) {
    if (label == nullptr) {
        return;
    }
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
} // RefreshStateStyle：刷新会话页状态文本的错误动态样式

class ChatSessionItemDelegate final : public QStyledItemDelegate {
public:
    explicit ChatSessionItemDelegate(QObject* parent)
        : QStyledItemDelegate(parent) {
    } // ChatSessionItemDelegate：建立紧凑深色会话行绘制器

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        painter->save();
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
        const QRect row = option.rect;
        painter->fillRect(row, QColor(selected ? QStringLiteral("#0a9e78")
                                               : hovered ? QStringLiteral("#393939")
                                                         : QStringLiteral("#303030")));
        const QPixmap avatar = index.data(Qt::DecorationRole).value<QPixmap>();
        const QRect avatar_rect(row.left() + 12, row.top() + 12, 48, 48);
        if (!avatar.isNull()) {
            painter->drawPixmap(avatar_rect, avatar);
        }
        const int text_left = avatar_rect.right() + 12;
        const int text_right = row.right() - 12;
        const qint64 timestamp = index.data(Qt::UserRole + 3).toLongLong();
        const QString time = timestamp <= 0 ? QString{}
            : QDateTime::fromSecsSinceEpoch(timestamp).toString(
                QStringLiteral("HH:mm"));
        QFont time_font = option.font;
        time_font.setPixelSize(11);
        painter->setFont(time_font);
        painter->setPen(QColor(selected ? QStringLiteral("#d9fff0")
                                       : QStringLiteral("#909090")));
        painter->drawText(QRect(text_right - 54, row.top() + 13, 54, 20),
                          Qt::AlignRight | Qt::AlignVCenter, time);

        QFont name_font = option.font;
        name_font.setPixelSize(14);
        name_font.setWeight(QFont::DemiBold);
        painter->setFont(name_font);
        painter->setPen(QColor(QStringLiteral("#f2f2f2")));
        const QString name = index.data(Qt::UserRole + 4).toString();
        painter->drawText(QRect(text_left, row.top() + 12,
                                text_right - text_left - 62, 22),
                          Qt::AlignVCenter,
                          QFontMetrics(name_font).elidedText(
                              name, Qt::ElideRight, text_right - text_left - 62));

        QFont preview_font = option.font;
        preview_font.setPixelSize(12);
        painter->setFont(preview_font);
        painter->setPen(QColor(selected ? QStringLiteral("#d9fff0")
                                       : QStringLiteral("#a3a3a3")));
        const int unread = index.data(Qt::UserRole + 2).toInt();
        const int preview_width = text_right - text_left - (unread > 0 ? 31 : 0);
        const QString preview = index.data(Qt::UserRole + 1).toString();
        painter->drawText(QRect(text_left, row.top() + 39, preview_width, 22),
                          Qt::AlignVCenter,
                          QFontMetrics(preview_font).elidedText(
                              preview.isEmpty() ? QStringLiteral("暂无消息") : preview,
                              Qt::ElideRight, preview_width));
        if (unread > 0) {
            const QRect badge(text_right - 26, row.top() + 43, 24, 19);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(QStringLiteral("#fa635f")));
            painter->drawRoundedRect(badge, 9, 9);
            painter->setPen(Qt::white);
            painter->drawText(badge, Qt::AlignCenter,
                              unread > 99 ? QStringLiteral("99+")
                                          : QString::number(unread));
        }
        painter->setPen(QColor(selected ? QStringLiteral("#0a9e78")
                                       : QStringLiteral("#3b3b3b")));
        painter->drawLine(row.bottomLeft(), row.bottomRight());
        painter->restore();
    } // paint：绘制头像、会话名、时间、摘要及未读角标并突出选中行

    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override {
        Q_UNUSED(option)
        Q_UNUSED(index)
        return QSize(0, 78);
    } // sizeHint：为双行会话摘要和头像固定预留可点击高度
};

} // namespace

SessionPage::SessionPage(SessionController* controller,
                         FriendController* friendController,
                         ProfileController* profileController,
                         MessageController* messageController,
                         MessageHistoryController* messageHistoryController,
                         AttachmentController* attachmentController,
                         VoiceController* voiceController,
                         QWidget* parent)
    : QWidget(parent),
      _controller(controller),
      _friend_controller(friendController),
      _profile_controller(profileController),
      _message_controller(messageController),
      _message_history_controller(messageHistoryController),
      _attachment_controller(attachmentController),
      _voice_controller(voiceController),
      _model(new ChatSessionListModel(this)),
      _search_model(new QSortFilterProxyModel(this)),
      _message_model(new MessageListModel(this)),
      _status_label(new QLabel(this)),
      _event_label(new QLabel(this)),
      _retry_button(new QPushButton(QStringLiteral("刷新会话"), this)),
      _create_button(new QPushButton(QStringLiteral("+"), this)),
      _session_search(new QLineEdit(this)),
      _session_view(new QListView(this)),
      _detail_title(new QLabel(this)),
      _detail_kind(new QLabel(this)),
      _detail_id(new QLabel(this)),
      _detail_peer(new QLabel(this)),
      _message_status(new QLabel(this)),
      _message_view(new QListView(this)),
      _message_edit(new QTextEdit(this)),
      _send_button(new QPushButton(QStringLiteral("发送"), this)),
      _image_button(new QPushButton(QStringLiteral("图片"), this)),
      _file_button(new QPushButton(QStringLiteral("文件"), this)),
      _voice_button(new QPushButton(QStringLiteral("录音"), this)),
      _voice_draft_panel(new QFrame(this)),
      _voice_draft_label(new QLabel(this)),
      _voice_preview_button(new QPushButton(QStringLiteral("试听"), this)),
      _voice_send_button(new QPushButton(QStringLiteral("发送语音"), this)),
      _voice_cancel_button(new QPushButton(QStringLiteral("取消"), this)),
      _member_button(new QPushButton(QStringLiteral("查看成员"), this)),
      _history_button(new QPushButton(QStringLiteral("查找消息"), this)) {
    setObjectName(QStringLiteral("sessionPage"));
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* list_pane = new QFrame(this);
    list_pane->setObjectName(QStringLiteral("sessionListPane"));
    list_pane->setMinimumWidth(280);
    list_pane->setMaximumWidth(340);
    auto* list_layout = new QVBoxLayout(list_pane);
    list_layout->setContentsMargins(12, 14, 12, 8);
    list_layout->setSpacing(8);
    auto* list_toolbar = new QHBoxLayout;
    _session_search->setObjectName(QStringLiteral("sessionSearchEdit"));
    _session_search->setPlaceholderText(QStringLiteral("搜索会话或消息摘要"));
    _session_search->setClearButtonEnabled(true);
    _create_button->setToolTip(QStringLiteral("创建群聊"));
    _create_button->setAccessibleName(QStringLiteral("创建群聊"));
    _create_button->setFixedWidth(40);
    _retry_button->setObjectName(QStringLiteral("sessionRetryButton"));
    _create_button->setObjectName(QStringLiteral("createGroupEntryButton"));
    list_toolbar->addWidget(_session_search, 1);
    list_toolbar->addWidget(_create_button);
    list_layout->addLayout(list_toolbar);

    _status_label->setObjectName(QStringLiteral("sessionListStatus"));
    _event_label->setObjectName(QStringLiteral("sessionEventStatus"));
    _event_label->setWordWrap(true);
    list_layout->addWidget(_event_label);
    list_layout->addWidget(_status_label);
    list_layout->addWidget(_retry_button, 0, Qt::AlignLeft);

    _search_model->setSourceModel(_model);
    _search_model->setFilterRole(Qt::DisplayRole);
    _search_model->setFilterCaseSensitivity(Qt::CaseInsensitive);
    _search_model->setDynamicSortFilter(true);
    _session_view->setObjectName(QStringLiteral("chatSessionList"));
    _session_view->setModel(_search_model);
    _session_view->setItemDelegate(new ChatSessionItemDelegate(_session_view));
    _session_view->setIconSize(QSize(52, 52));
    _session_view->setSpacing(2);
    _session_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _session_view->setSelectionMode(QAbstractItemView::SingleSelection);
    list_layout->addWidget(_session_view, 1);

    auto* detail = new QFrame(this);
    detail->setObjectName(QStringLiteral("sessionDetail"));
    auto* detail_layout = new QVBoxLayout(detail);
    detail_layout->setContentsMargins(0, 0, 0, 0);
    detail_layout->setSpacing(0);
    auto* detail_header = new QFrame(detail);
    detail_header->setObjectName(QStringLiteral("sessionDetailHeader"));
    auto* detail_heading = new QHBoxLayout;
    detail_heading->setContentsMargins(20, 14, 20, 12);
    auto* detail_titles = new QVBoxLayout;
    detail_titles->setSpacing(2);
    _detail_title->setObjectName(QStringLiteral("sessionDetailTitle"));
    _detail_kind->setObjectName(QStringLiteral("sessionDetailKind"));
    _detail_id->setObjectName(QStringLiteral("sessionDetailId"));
    _detail_id->setTextInteractionFlags(Qt::TextSelectableByMouse);
    _detail_peer->setObjectName(QStringLiteral("sessionDetailPeer"));
    _detail_peer->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detail_titles->addWidget(_detail_title);
    detail_titles->addWidget(_detail_kind);
    detail_heading->addLayout(detail_titles, 1);
    _member_button->setObjectName(QStringLiteral("sessionMemberButton"));
    _history_button->setObjectName(QStringLiteral("messageHistoryEntryButton"));
    detail_heading->addWidget(_history_button, 0, Qt::AlignTop);
    detail_heading->addWidget(_member_button, 0, Qt::AlignTop);
    auto* detail_header_layout = new QVBoxLayout(detail_header);
    detail_header_layout->setContentsMargins(0, 0, 0, 0);
    detail_header_layout->setSpacing(0);
    detail_header_layout->addLayout(detail_heading);
    auto* meta_panel = new QFrame(detail_header);
    meta_panel->setObjectName(QStringLiteral("sessionMetaPanel"));
    auto* meta_layout = new QVBoxLayout(meta_panel);
    meta_layout->setContentsMargins(20, 0, 20, 10);
    meta_layout->addWidget(_detail_id);
    meta_layout->addWidget(_detail_peer);
    detail_header_layout->addWidget(meta_panel);
    meta_panel->hide();
    auto* details_button = new QPushButton(QStringLiteral("···"), detail_header);
    details_button->setObjectName(QStringLiteral("sessionDetailsButton"));
    details_button->setToolTip(QStringLiteral("显示会话信息"));
    details_button->setCheckable(true);
    detail_heading->addWidget(details_button, 0, Qt::AlignTop);
    connect(details_button, &QPushButton::toggled,
            meta_panel, &QWidget::setVisible);
    detail_layout->addWidget(detail_header);

    _message_status->setObjectName(QStringLiteral("messageStatus"));
    _message_status->setWordWrap(true);
    _message_view->setObjectName(QStringLiteral("messageList"));
    _message_model->setAttachmentController(_attachment_controller);
    _message_model->setVoiceController(_voice_controller);
    _message_view->setModel(_message_model);
    _message_view->setItemDelegate(new MessageItemDelegate(_message_view));
    _message_view->setSelectionMode(QAbstractItemView::NoSelection);
    _message_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _message_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    _message_view->setContextMenuPolicy(Qt::CustomContextMenu);
    detail_layout->addWidget(_message_status);
    detail_layout->addWidget(_message_view, 1);

    auto* media_actions = new QHBoxLayout;
    _image_button->setObjectName(QStringLiteral("messageImageButton"));
    _file_button->setObjectName(QStringLiteral("messageFileButton"));
    _voice_button->setObjectName(QStringLiteral("messageVoiceButton"));
    media_actions->addWidget(_image_button);
    media_actions->addWidget(_file_button);
    media_actions->addWidget(_voice_button);
    media_actions->addStretch();

    _voice_draft_panel->setObjectName(QStringLiteral("voiceDraftPanel"));
    auto* voice_draft_layout = new QHBoxLayout(_voice_draft_panel);
    voice_draft_layout->setContentsMargins(10, 6, 10, 6);
    _voice_draft_label->setObjectName(QStringLiteral("voiceDraftStatus"));
    _voice_draft_label->setWordWrap(true);
    _voice_preview_button->setObjectName(QStringLiteral("voicePreviewButton"));
    _voice_send_button->setObjectName(QStringLiteral("voiceSendButton"));
    _voice_cancel_button->setObjectName(QStringLiteral("voiceCancelButton"));
    voice_draft_layout->addWidget(_voice_draft_label, 1);
    voice_draft_layout->addWidget(_voice_preview_button);
    voice_draft_layout->addWidget(_voice_send_button);
    voice_draft_layout->addWidget(_voice_cancel_button);
    detail_layout->addWidget(_voice_draft_panel);

    auto* composer_panel = new QFrame(detail);
    composer_panel->setObjectName(QStringLiteral("messageComposerPanel"));
    auto* composer_layout = new QVBoxLayout(composer_panel);
    composer_layout->setContentsMargins(14, 10, 14, 12);
    composer_layout->setSpacing(6);
    _message_edit->setObjectName(QStringLiteral("messageComposer"));
    _message_edit->setPlaceholderText(
        QStringLiteral("输入文字消息；Enter 发送，Shift+Enter 换行"));
    _message_edit->setMinimumHeight(76);
    _message_edit->setMaximumHeight(112);
    _message_edit->installEventFilter(this);
    _send_button->setObjectName(QStringLiteral("messageSendButton"));
    media_actions->addWidget(_send_button);
    composer_layout->addWidget(_message_edit);
    composer_layout->addLayout(media_actions);
    detail_layout->addWidget(composer_panel);
    root->addWidget(list_pane);
    root->addWidget(detail, 1);

    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retrySessions();
        }
        if (_message_controller != nullptr && _controller != nullptr
            && !_controller->selectedSessionId().isEmpty()) {
            _message_controller->refreshRecent(
                _controller->selectedSessionId());
        }
    });
    connect(_create_button, &QPushButton::clicked,
            this, &SessionPage::openCreateGroup);
    connect(_session_search, &QLineEdit::textChanged,
            _search_model, &QSortFilterProxyModel::setFilterFixedString);
    connect(_session_search, &QLineEdit::textChanged,
            this, [this]() { refreshSelection(); });
    connect(_session_view, &QListView::clicked, this,
            [this](const QModelIndex& index) {
                const QModelIndex source = _search_model->mapToSource(index);
                const auto* session = _model->sessionAt(source.row());
                if (_controller != nullptr && session != nullptr) {
                    _controller->selectSession(session->sessionId);
                }
            });
    connect(_member_button, &QPushButton::clicked,
            this, &SessionPage::showMembers);
    connect(_history_button, &QPushButton::clicked,
            this, &SessionPage::openMessageHistory);
    connect(_send_button, &QPushButton::clicked,
            this, &SessionPage::submitDraft);
    connect(_image_button, &QPushButton::clicked,
            this, &SessionPage::selectAndSendImage);
    connect(_file_button, &QPushButton::clicked,
            this, &SessionPage::selectAndSendFile);
    connect(_voice_button, &QPushButton::clicked,
            this, &SessionPage::toggleVoiceRecording);
    connect(_voice_preview_button, &QPushButton::clicked,
            this, &SessionPage::previewVoiceDraft);
    connect(_voice_send_button, &QPushButton::clicked,
            this, &SessionPage::sendVoiceDraft);
    connect(_voice_cancel_button, &QPushButton::clicked,
            this, &SessionPage::cancelVoiceDraft);
    connect(_message_view, &QListView::clicked,
            this, &SessionPage::activateMessage);
    connect(_message_view, &QListView::customContextMenuRequested,
            this, &SessionPage::showVoiceContextMenu);
    connect(_message_edit, &QTextEdit::textChanged, this, [this]() {
        if (_controller != nullptr
            && !_controller->selectedSessionId().isEmpty()) {
            _drafts[_controller->selectedSessionId()] =
                _message_edit->toPlainText();
        }
        refreshSendState();
    });
    if (_controller != nullptr) {
        connect(_controller, &SessionController::sessionsChanged,
                this, &SessionPage::refreshSessions);
        connect(_controller, &SessionController::selectionChanged,
                this, &SessionPage::refreshSelection);
        connect(_controller, &SessionController::createStateChanged,
                this, &SessionPage::refreshCreateAvailability);
        connect(_controller, &SessionController::eventMessageChanged,
                this, &SessionPage::refreshSessions);
    }
    if (_message_controller != nullptr) {
        connect(_message_controller, &MessageController::messagesChanged,
                this, &SessionPage::refreshMessages);
        connect(_message_controller, &MessageController::sendStateChanged,
                this, &SessionPage::refreshSendState);
        connect(_message_controller, &MessageController::draftAccepted,
                this, [this](const QString& sessionId, const QString& text) {
                    if (_controller != nullptr
                        && _controller->selectedSessionId() == sessionId
                        && _message_edit->toPlainText() == text) {
                        _message_edit->clear();
                        _drafts.remove(sessionId);
                    } else if (_drafts.value(sessionId) == text) {
                        _drafts.remove(sessionId);
                    }
                });
        connect(_message_controller, &MessageController::speechDraftAccepted,
                this, [this](const QString& sessionId) {
                    if (_controller != nullptr && _voice_controller != nullptr
                        && _controller->selectedSessionId() == sessionId) {
                        _voice_controller->acceptDraft();
                    }
                });
    }
    if (_attachment_controller != nullptr) {
        connect(_attachment_controller,
                &AttachmentController::attachmentChanged,
                this, &SessionPage::completeAttachmentAction);
    }
    if (_friend_controller != nullptr) {
        connect(_friend_controller, &FriendController::friendsChanged,
                this, &SessionPage::refreshCreateAvailability);
    }
    if (_profile_controller != nullptr) {
        connect(_profile_controller, &ProfileController::stateChanged,
                this, &SessionPage::refreshCreateAvailability);
    }
    if (_voice_controller != nullptr) {
        connect(_voice_controller, &VoiceController::draftChanged,
                this, &SessionPage::refreshVoiceDraft);
    }
    refreshSessions();
    refreshSelection();
    refreshCreateAvailability();
    refreshVoiceDraft();
} // SessionPage：创建会话列表、四类权威气泡与录音草稿发送工作区

bool SessionPage::hasUnsavedWork() const {
    if (!_message_edit->toPlainText().trimmed().isEmpty()) {
        return true;
    }
    for (auto draft = _drafts.cbegin(); draft != _drafts.cend(); ++draft) {
        if (!draft.value().trimmed().isEmpty()) {
            return true;
        }
    }
    if (_voice_controller != nullptr
        && _voice_controller->draftState() != VoiceController::DraftState::Idle) {
        return true;
    }
    return _message_controller != nullptr
        && _message_controller->hasPendingSend();
} // hasUnsavedWork：判断退出是否会丢失文字草稿、语音草稿或在途发送

void SessionPage::clearAccountState() {
    const QList<QDialog*> dialogs = findChildren<QDialog*>();
    for (QDialog* dialog : dialogs) {
        dialog->close();
    }
    _history_dialog = nullptr;
    _drafts.clear();
    _last_send_states.clear();
    _pending_image_previews.clear();
    _pending_file_saves.clear();
    _pending_voice_actions.clear();
    _displayed_session_id.clear();
    {
        const QSignalBlocker blocker(_message_edit);
        _message_edit->clear();
    }
    _model->setSessions({});
    _session_search->clear();
    _message_model->setMessages({}, {});
    _message_status->clear();
    refreshSelection();
    refreshVoiceDraft();
} // clearAccountState：关闭账号窗口并清空草稿、待执行动作和列表展示状态

void SessionPage::refreshSelectedMessages() {
    if (_controller != nullptr && _message_controller != nullptr
        && !_controller->selectedSessionId().isEmpty()) {
        _message_controller->refreshRecent(_controller->selectedSessionId());
    }
} // refreshSelectedMessages：在全量同步时刷新当前稳定会话的权威最近消息

bool SessionPage::eventFilter(QObject* watched, QEvent* event) {
    if (watched == _message_edit && event->type() == QEvent::KeyPress) {
        const auto* key_event = static_cast<QKeyEvent*>(event);
        if ((key_event->key() == Qt::Key_Return
             || key_event->key() == Qt::Key_Enter)
            && !key_event->modifiers().testFlag(Qt::ShiftModifier)) {
            submitDraft();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
} // eventFilter：将 Enter 映射为发送并保留 Shift+Enter 换行

void SessionPage::refreshSessions() {
    const QString selected_id = _controller == nullptr
        ? QString{} : _controller->selectedSessionId();
    _model->setSessions(_controller == nullptr
        ? QList<ChatSessionSummary>{} : _controller->sessions());
    const int selected_row = _model->rowForId(selected_id);
    const QModelIndex visible_index = selected_row < 0 ? QModelIndex{}
        : _search_model->mapFromSource(_model->index(selected_row, 0));
    if (visible_index.isValid()) {
        QSignalBlocker blocker(_session_view->selectionModel());
        _session_view->setCurrentIndex(visible_index);
    } else {
        _session_view->clearSelection();
    }
    if (_controller == nullptr) {
        _status_label->setText(QStringLiteral("会话服务尚未接入"));
        _event_label->hide();
        _retry_button->hide();
    } else {
        _status_label->setText(_controller->listMessage());
        const bool failed = _controller->listState()
            == SessionController::ListState::Failed;
        RefreshStateStyle(_status_label, failed);
        _retry_button->setVisible(failed);
        _retry_button->setEnabled(
            _controller->listState() != SessionController::ListState::Loading);
        _event_label->setText(_controller->eventMessage());
        _event_label->setVisible(!_controller->eventMessage().isEmpty());
    }
    if (_message_controller != nullptr) {
        _message_controller->reconcileSessions();
    }
} // refreshSessions：刷新摘要、未读和稳定选中项并协调未知会话通知

void SessionPage::refreshSelection() {
    const auto* session = _controller == nullptr
        ? nullptr : _controller->selectedSession();
    if (session == nullptr) {
        _displayed_session_id.clear();
        _detail_title->setText(QStringLiteral("选择一个会话"));
        _detail_kind->setText(QStringLiteral("消息将显示在这里"));
        _detail_id->clear();
        _detail_peer->clear();
        _message_model->setMessages({}, {});
        _message_edit->clear();
        _message_edit->setEnabled(false);
        _send_button->setEnabled(false);
        _image_button->setEnabled(false);
        _file_button->setEnabled(false);
        _voice_button->setEnabled(false);
        _member_button->setEnabled(false);
        _history_button->setEnabled(false);
        if (_voice_controller != nullptr) {
            _voice_controller->bindChatSession({});
        }
        refreshVoiceDraft();
        return;
    }
    const bool changed = _displayed_session_id != session->sessionId;
    _displayed_session_id = session->sessionId;
    if (_voice_controller != nullptr && changed) {
        _voice_controller->bindChatSession(session->sessionId);
    }
    _detail_title->setText(session->name);
    _detail_kind->setText(session->kind == ChatSessionKind::Single
        ? QStringLiteral("单聊") : QStringLiteral("群聊"));
    _detail_id->setText(QStringLiteral("会话 ID：%1").arg(session->sessionId));
    _detail_peer->setText(session->kind == ChatSessionKind::Single
        ? QStringLiteral("对端用户 ID：%1").arg(session->singlePeerId)
        : QStringLiteral("群聊消息"));
    const int row = _model->rowForId(session->sessionId);
    if (row >= 0) {
        const QModelIndex visible_index = _search_model->mapFromSource(
            _model->index(row, 0));
        QSignalBlocker blocker(_session_view->selectionModel());
        if (visible_index.isValid()) {
            _session_view->setCurrentIndex(visible_index);
        } else {
            _session_view->clearSelection();
        }
    }
    if (changed) {
        QSignalBlocker blocker(_message_edit);
        _message_edit->setPlainText(_drafts.value(session->sessionId));
    }
    _message_edit->setEnabled(_message_controller != nullptr);
    _member_button->setEnabled(true);
    _history_button->setEnabled(_message_history_controller != nullptr);
    if (_message_controller != nullptr) {
        _message_controller->selectSession(session->sessionId);
    }
    refreshMessages(session->sessionId);
    refreshSendState(session->sessionId);
    refreshVoiceDraft();
} // refreshSelection：按稳定 ID 切换聊天标题、双草稿和最近消息状态

void SessionPage::refreshMessages(const QString& sessionId) {
    if (_controller == nullptr || _message_controller == nullptr
        || _controller->selectedSession() == nullptr) {
        return;
    }
    const QString selected_id = _controller->selectedSessionId();
    if (!sessionId.isEmpty() && sessionId != selected_id) {
        return;
    }
    auto* scroll = _message_view->verticalScrollBar();
    const bool initial = _message_model->rowCount() == 0;
    const bool at_bottom = scroll->value() >= scroll->maximum() - 2;
    const QString user_id = _profile_controller != nullptr
        && _profile_controller->state() == ProfileController::State::Ready
        ? _profile_controller->profile().userId : QString{};
    _message_model->setMessages(
        _message_controller->visibleMessages(selected_id), user_id);
    _message_status->setText(_message_controller->loadMessage(selected_id));
    RefreshStateStyle(
        _message_status,
        _message_controller->loadState(selected_id)
            == MessageController::LoadState::Failed);
    if (initial || at_bottom) {
        _message_view->scrollToBottom();
    }
    _message_controller->markVisible(selected_id);
} // refreshMessages：交付当前会话权威文字、图片与文件消息并在适当条件下保持底部

void SessionPage::refreshSendState(const QString& sessionId) {
    if (_controller == nullptr || _controller->selectedSession() == nullptr
        || _message_controller == nullptr) {
        _send_button->setEnabled(false);
        _image_button->setEnabled(false);
        _file_button->setEnabled(false);
        _voice_button->setEnabled(false);
        _voice_send_button->setEnabled(false);
        return;
    }
    const QString selected_id = _controller->selectedSessionId();
    if (!sessionId.isEmpty() && sessionId != selected_id) {
        return;
    }
    const auto state = _message_controller->sendState(selected_id);
    const int state_value = static_cast<int>(state);
    const int previous = _last_send_states.value(selected_id, -1);
    _last_send_states[selected_id] = state_value;
    const QString send_status = _message_controller->sendMessage(selected_id);
    const QString load_status = _message_controller->loadMessage(selected_id);
    _message_status->setText(send_status.isEmpty() ? load_status : send_status);
    RefreshStateStyle(_message_status,
                      state == MessageController::SendState::Failed);
    _send_button->setEnabled(
        _message_controller->canSend(selected_id)
        && !_message_edit->toPlainText().trimmed().isEmpty());
    const bool can_send_attachment = _message_controller->canSend(selected_id);
    _image_button->setEnabled(can_send_attachment);
    _file_button->setEnabled(can_send_attachment);
    const bool recording = _voice_controller != nullptr
        && _voice_controller->draftState()
            == VoiceController::DraftState::Recording;
    _voice_button->setEnabled(_voice_controller != nullptr
                              && (recording || can_send_attachment));
    _voice_send_button->setEnabled(
        can_send_attachment && _voice_controller != nullptr
        && _voice_controller->draftState()
            == VoiceController::DraftState::Ready);
    if (state == MessageController::SendState::Synced
        && previous != state_value) {
        _message_view->scrollToBottom();
    }
} // refreshSendState：统一映射四类消息提交状态及按钮可用性

void SessionPage::refreshCreateAvailability() {
    const bool profile_ready = _profile_controller != nullptr
        && _profile_controller->state() == ProfileController::State::Ready;
    const bool friends_ready = _friend_controller != nullptr
        && _friend_controller->listState() == FriendController::ListState::Ready;
    const bool enough_friends = friends_ready
        && _friend_controller->friends().size() >= 2;
    const bool idle = _controller != nullptr
        && _controller->createState()
            != SessionController::CreateState::Submitting;
    _create_button->setEnabled(profile_ready && enough_friends && idle);
    _create_button->setToolTip(!profile_ready
        ? QStringLiteral("请先等待个人资料加载")
        : !enough_friends
            ? QStringLiteral("创建群聊至少需要 2 位好友") : QString{});
} // refreshCreateAvailability：仅在本人资料就绪且有至少两位好友时开放建群入口

void SessionPage::openCreateGroup() {
    if (!_create_button->isEnabled() || _controller == nullptr
        || _friend_controller == nullptr || _profile_controller == nullptr) {
        return;
    }
    _controller->resetCreateState();
    auto* dialog = new CreateGroupDialog(
        _controller, _friend_controller->friends(),
        _profile_controller->profile().userId, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
} // openCreateGroup：用当前好友快照和本人稳定 ID 打开全局建群对话框

void SessionPage::openMessageHistory() {
    const auto* session = _controller == nullptr
        ? nullptr : _controller->selectedSession();
    if (_message_history_controller == nullptr || session == nullptr) {
        return;
    }
    if (_history_dialog != nullptr) {
        if (_history_dialog->isVisible()
            && _history_dialog->boundChatSessionId() == session->sessionId) {
            _history_dialog->show();
            _history_dialog->raise();
            _history_dialog->activateWindow();
            return;
        }
        _history_dialog->close();
        _history_dialog = nullptr;
    }
    _history_dialog = new MessageHistoryDialog(
        _message_history_controller, session->sessionId, session->name,
        _attachment_controller, _voice_controller, this);
    _history_dialog->setAttribute(Qt::WA_DeleteOnClose);
    _history_dialog->show();
    _history_dialog->raise();
    _history_dialog->activateWindow();
} // openMessageHistory：为当前稳定会话打开或激活唯一非模态历史查询窗口

void SessionPage::showMembers() {
    if (_controller == nullptr || _controller->selectedSession() == nullptr) {
        return;
    }
    const QString session_id = _controller->selectedSessionId();
    if (_controller->memberState(session_id)
        == SessionController::MemberState::Idle) {
        _controller->retryMembers(session_id);
    }
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QStringLiteral("会话成员"));
    dialog->setMinimumSize(420, 360);
    auto* layout = new QVBoxLayout(dialog);
    auto* status = new QLabel(_controller->memberMessage(session_id), dialog);
    auto* list = new QListWidget(dialog);
    auto* retry = new QPushButton(QStringLiteral("重新加载成员"), dialog);
    auto refresh = [this, session_id, status, list, retry]() {
        if (_controller == nullptr) {
            return;
        }
        status->setText(_controller->memberMessage(session_id));
        list->clear();
        for (const auto& user : _controller->members(session_id)) {
            list->addItem(QStringLiteral("%1  ·  %2")
                              .arg(user.nickname, user.userId));
        }
        retry->setEnabled(_controller->memberState(session_id)
            != SessionController::MemberState::Loading);
    }; // refresh：刷新成员对话框状态、列表和重试可用性
    connect(_controller, &SessionController::membersChanged,
            dialog, [refresh, session_id](const QString& changedSessionId) {
                if (changedSessionId == session_id) {
                    refresh();
                }
            });
    connect(retry, &QPushButton::clicked, dialog,
            [this, session_id]() {
                if (_controller != nullptr) {
                    _controller->retryMembers(session_id);
                }
            });
    layout->addWidget(status);
    layout->addWidget(list, 1);
    layout->addWidget(retry, 0, Qt::AlignRight);
    refresh();
    dialog->open();
} // showMembers：在独立对话框中展示当前会话成员与重试入口

void SessionPage::submitDraft() {
    if (_controller == nullptr || _message_controller == nullptr
        || _controller->selectedSessionId().isEmpty()) {
        return;
    }
    _message_controller->sendText(
        _controller->selectedSessionId(), _message_edit->toPlainText());
} // submitDraft：把当前会话草稿交给单会话串行消息状态机

void SessionPage::selectAndSendImage() {
    if (_controller == nullptr || _message_controller == nullptr
        || _controller->selectedSessionId().isEmpty()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择图片"), QString{},
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp *.webp);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    LocalAttachment attachment;
    QString error;
    if (!loadImageAttachment(path, &attachment, &error)) {
        showAttachmentMessage(error, true);
        return;
    }
    if (!_message_controller->sendImage(
            _controller->selectedSessionId(), std::move(attachment.content))) {
        showAttachmentMessage(QStringLiteral("当前会话暂不能发送图片"), true);
    }
} // selectAndSendImage：选择并预检 8 MiB/16 MP 图片后交给统一发送状态机

void SessionPage::selectAndSendFile() {
    if (_controller == nullptr || _message_controller == nullptr
        || _controller->selectedSessionId().isEmpty()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择文件"), QString{},
        QStringLiteral("所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    LocalAttachment attachment;
    QString error;
    if (!loadFileAttachment(path, &attachment, &error)) {
        showAttachmentMessage(error, true);
        return;
    }
    if (!_message_controller->sendFile(
            _controller->selectedSessionId(), std::move(attachment.fileName),
            std::move(attachment.content))) {
        showAttachmentMessage(QStringLiteral("当前会话暂不能发送文件"), true);
    }
} // selectAndSendFile：选择允许零字节的 12 MiB 内文件并交给统一发送状态机

void SessionPage::toggleVoiceRecording() {
    if (_voice_controller == nullptr || _controller == nullptr
        || _controller->selectedSessionId().isEmpty()) {
        return;
    }
    _voice_controller->toggleRecording();
} // toggleVoiceRecording：把录音按钮点击映射为开始或停止形成草稿

void SessionPage::refreshVoiceDraft() {
    if (_voice_controller == nullptr) {
        _voice_draft_panel->hide();
        _voice_button->setEnabled(false);
        return;
    }
    const auto state = _voice_controller->draftState();
    const bool recording = state == VoiceController::DraftState::Recording;
    const bool failed = state == VoiceController::DraftState::Failed;
    _voice_button->setText(recording
        ? QStringLiteral("停止并生成草稿") : QStringLiteral("录音"));
    _voice_button->setAccessibleName(recording
        ? QStringLiteral("停止录音并生成草稿") : QStringLiteral("开始录音"));
    _voice_button->setToolTip(recording
        ? QStringLiteral("录音进行中，点击后停止并生成可试听草稿")
        : QStringLiteral("点击开始录制最长 60 秒的语音"));
    _voice_button->setProperty("recording", recording);
    _voice_button->style()->unpolish(_voice_button);
    _voice_button->style()->polish(_voice_button);
    _voice_draft_panel->setVisible(state != VoiceController::DraftState::Idle);
    _voice_draft_label->setText(_voice_controller->draftMessage());
    RefreshStateStyle(_voice_draft_label, failed);
    const bool ready = state == VoiceController::DraftState::Ready;
    _voice_preview_button->setVisible(ready);
    _voice_send_button->setVisible(ready);
    _voice_cancel_button->setVisible(state != VoiceController::DraftState::Idle);
    _voice_cancel_button->setText(failed
        ? QStringLiteral("清除提示") : QStringLiteral("取消录音"));
    refreshSendState();
} // refreshVoiceDraft：展示录制、失败或可试听发送草稿并同步按钮状态

void SessionPage::previewVoiceDraft() {
    if (_voice_controller != nullptr) {
        _voice_controller->previewDraft();
    }
} // previewVoiceDraft：试听或停止当前会话的固定 PCM 草稿

void SessionPage::sendVoiceDraft() {
    if (_voice_controller == nullptr || _message_controller == nullptr
        || _controller == nullptr) {
        return;
    }
    if (!_message_controller->sendSpeech(
            _controller->selectedSessionId(),
            _voice_controller->draftContent())) {
        showAttachmentMessage(QStringLiteral("当前会话暂不能发送语音"), true);
    }
} // sendVoiceDraft：把可试听草稿交给单会话权威语音发送状态机

void SessionPage::cancelVoiceDraft() {
    if (_voice_controller != nullptr) {
        _voice_controller->cancelDraft();
    }
} // cancelVoiceDraft：停止录音或试听并丢弃当前会话语音草稿

void SessionPage::activateMessage(const QModelIndex& index) {
    const auto* message = _message_model->messageAt(index.row());
    if (message == nullptr || (message->kind != ChatMessageKind::Image
                               && message->kind != ChatMessageKind::File
                               && message->kind != ChatMessageKind::Speech)) {
        return;
    }
    QByteArray content;
    const bool ready = _message_model->resolvedAttachmentAt(
        index.row(), &content);
    if (message->kind == ChatMessageKind::Speech) {
        if (ready && _voice_controller != nullptr) {
            _voice_controller->togglePlayback(message->messageId,
                                              std::move(content));
        } else if (_attachment_controller != nullptr
                   && !message->fileId.isEmpty()) {
            _pending_voice_actions.insert(message->fileId, 1);
            _attachment_controller->request(message->fileId);
        }
        return;
    }
    if (message->kind == ChatMessageKind::Image) {
        if (ready) {
            auto* dialog = new ImagePreviewDialog(
                std::move(content), QStringLiteral("image-%1")
                    .arg(message->messageId), this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->show();
            return;
        }
        if (_attachment_controller != nullptr && !message->fileId.isEmpty()) {
            _pending_image_previews.insert(message->fileId);
            _attachment_controller->request(message->fileId, message->fileSize);
        }
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存文件"),
        safeSuggestedFileName(message->fileName, QStringLiteral("attachment")),
        QStringLiteral("所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    if (ready) {
        saveFileContent(path, content);
    } else if (_attachment_controller != nullptr && !message->fileId.isEmpty()) {
        _pending_file_saves.insert(message->fileId, path);
        _attachment_controller->request(message->fileId, message->fileSize);
    }
} // activateMessage：点击图片预览、文件保存或语音加载播放

void SessionPage::showVoiceContextMenu(const QPoint& position) {
    const QModelIndex index = _message_view->indexAt(position);
    const auto* message = _message_model->messageAt(index.row());
    if (message == nullptr || message->kind != ChatMessageKind::Speech) {
        return;
    }
    QMenu menu(this);
    auto* recognize = menu.addAction(QStringLiteral("转文字"));
    if (menu.exec(_message_view->viewport()->mapToGlobal(position))
        == recognize) {
        recognizeVoiceMessage(index);
    }
} // showVoiceContextMenu：为语音气泡提供明确的手动转文字入口

void SessionPage::recognizeVoiceMessage(const QModelIndex& index) {
    const auto* message = _message_model->messageAt(index.row());
    if (message == nullptr || message->kind != ChatMessageKind::Speech
        || _voice_controller == nullptr) {
        return;
    }
    QByteArray content;
    if (_message_model->resolvedAttachmentAt(index.row(), &content)) {
        _voice_controller->recognize(message->messageId, std::move(content));
    } else if (_attachment_controller != nullptr
               && !message->fileId.isEmpty()) {
        _pending_voice_actions.insert(message->fileId, 2);
        _attachment_controller->request(message->fileId);
    }
} // recognizeVoiceMessage：确保正文就绪后手动提交指定消息的模拟识别

void SessionPage::completeAttachmentAction(const QString& fileId) {
    if (_attachment_controller == nullptr) {
        return;
    }
    const auto state = _attachment_controller->state(fileId);
    if (state == AttachmentController::State::Failed) {
        _pending_image_previews.remove(fileId);
        _pending_file_saves.remove(fileId);
        _pending_voice_actions.remove(fileId);
        showAttachmentMessage(_attachment_controller->message(fileId), true);
        return;
    }
    if (state != AttachmentController::State::Ready) {
        return;
    }
    const QByteArray content = _attachment_controller->content(fileId);
    if (_pending_image_previews.remove(fileId)) {
        auto* dialog = new ImagePreviewDialog(
            content, QStringLiteral("image-%1").arg(fileId), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
    }
    const auto save = _pending_file_saves.find(fileId);
    if (save != _pending_file_saves.end()) {
        const QString path = save.value();
        _pending_file_saves.erase(save);
        saveFileContent(path, content);
    }
    const int voice_action = _pending_voice_actions.take(fileId);
    if (voice_action != 0) {
        performVoiceAction(fileId, voice_action);
    }
} // completeAttachmentAction：在当前页面消费已就绪下载并拒绝失败后的待执行动作

void SessionPage::performVoiceAction(const QString& fileId, int action) {
    if (_voice_controller == nullptr || _attachment_controller == nullptr) {
        return;
    }
    for (int row = 0; row < _message_model->rowCount(); ++row) {
        const auto* message = _message_model->messageAt(row);
        if (message == nullptr || message->kind != ChatMessageKind::Speech
            || message->fileId != fileId) {
            continue;
        }
        const QByteArray content = _attachment_controller->content(fileId);
        if (action == 1) {
            _voice_controller->togglePlayback(message->messageId, content);
        } else if (action == 2) {
            _voice_controller->recognize(message->messageId, content);
        }
        return;
    }
} // performVoiceAction：附件就绪后恢复原先的播放或手动识别意图

void SessionPage::showAttachmentMessage(QString message, bool error) {
    _message_status->setText(std::move(message));
    RefreshStateStyle(_message_status, error);
} // showAttachmentMessage：把附件选择、下载或保存反馈展示在会话状态区

void SessionPage::saveFileContent(const QString& path,
                                  const QByteArray& content) {
    QString error;
    const bool saved = saveAttachmentAtomically(path, content, &error);
    showAttachmentMessage(saved ? QStringLiteral("文件已保存") : error,
                          !saved);
} // saveFileContent：原子保存正文并把成功或失败反馈交付当前会话

} // namespace im::qt
