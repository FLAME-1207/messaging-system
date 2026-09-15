#include "im/qt/message_history_dialog.h"

#include "im/qt/attachment_controller.h"
#include "im/qt/attachment_utils.h"
#include "im/qt/image_preview_dialog.h"
#include "im/qt/message_history_controller.h"
#include "im/qt/message_item_delegate.h"
#include "im/qt/message_list_model.h"
#include "im/qt/voice_controller.h"

#include <QAbstractItemView>
#include <QCloseEvent>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

namespace im::qt {

MessageHistoryDialog::MessageHistoryDialog(
    MessageHistoryController* controller,
    QString chatSessionId,
    QString chatTitle,
    AttachmentController* attachmentController,
    VoiceController* voiceController,
    QWidget* parent)
    : QDialog(parent),
      _controller(controller),
      _attachment_controller(attachmentController),
      _voice_controller(voiceController),
      _chat_session_id(std::move(chatSessionId)),
      _status_label(new QLabel(this)),
      _keyword_mode(new QRadioButton(QStringLiteral("关键词"), this)),
      _hour_mode(new QRadioButton(QStringLiteral("时间范围"), this)),
      _forms(new QStackedWidget(this)),
      _keyword_edit(new QLineEdit(this)),
      _start_hour_edit(new QDateTimeEdit(this)),
      _end_hour_edit(new QDateTimeEdit(this)),
      _result_view(new QListView(this)),
      _result_model(new MessageListModel(this)),
      _query_button(new QPushButton(QStringLiteral("查询"), this)),
      _retry_button(new QPushButton(QStringLiteral("重试"), this)) {
    setObjectName(QStringLiteral("messageHistoryDialog"));
    setWindowTitle(QStringLiteral("查找消息"));
    setModal(false);
    setWindowModality(Qt::NonModal);
    resize(680, 700);
    setMinimumSize(560, 560);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 20);
    root->setSpacing(12);
    auto* title = new QLabel(
        QStringLiteral("%1 · 历史消息").arg(chatTitle), this);
    title->setObjectName(QStringLiteral("messageHistoryTitle"));
    root->addWidget(title);

    auto* modes = new QHBoxLayout;
    _keyword_mode->setObjectName(QStringLiteral("historyKeywordMode"));
    _hour_mode->setObjectName(QStringLiteral("historyHourMode"));
    _keyword_mode->setChecked(true);
    modes->addWidget(_keyword_mode);
    modes->addWidget(_hour_mode);
    modes->addStretch();
    root->addLayout(modes);

    auto* keyword_page = new QWidget(_forms);
    auto* keyword_layout = new QVBoxLayout(keyword_page);
    keyword_layout->setContentsMargins(0, 0, 0, 0);
    _keyword_edit->setObjectName(QStringLiteral("historyKeywordEdit"));
    _keyword_edit->setPlaceholderText(QStringLiteral("输入文字消息关键词"));
    keyword_layout->addWidget(_keyword_edit);
    _forms->addWidget(keyword_page);

    auto* hour_page = new QWidget(_forms);
    auto* hour_layout = new QFormLayout(hour_page);
    hour_layout->setContentsMargins(0, 0, 0, 0);
    _start_hour_edit->setObjectName(QStringLiteral("historyStartHourEdit"));
    _end_hour_edit->setObjectName(QStringLiteral("historyEndHourEdit"));
    for (auto* editor : {_start_hour_edit, _end_hour_edit}) {
        editor->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH '时'"));
        editor->setCalendarPopup(true);
    }
    QDateTime end_hour = QDateTime::currentDateTime();
    end_hour.setTime(QTime(end_hour.time().hour(), 0, 0));
    _end_hour_edit->setDateTime(end_hour);
    _start_hour_edit->setDateTime(end_hour.addSecs(-23 * 60 * 60));
    hour_layout->addRow(QStringLiteral("开始小时"), _start_hour_edit);
    hour_layout->addRow(QStringLiteral("结束小时"), _end_hour_edit);
    _forms->addWidget(hour_page);
    root->addWidget(_forms);

    _status_label->setObjectName(QStringLiteral("messageHistoryStatus"));
    _status_label->setWordWrap(true);
    root->addWidget(_status_label);
    _result_view->setObjectName(QStringLiteral("messageHistoryResult"));
    _result_model->setAttachmentController(_attachment_controller);
    _result_model->setVoiceController(_voice_controller);
    _result_view->setModel(_result_model);
    _result_view->setItemDelegate(new MessageItemDelegate(_result_view));
    _result_view->setSelectionMode(QAbstractItemView::NoSelection);
    _result_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _result_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    _result_view->setContextMenuPolicy(Qt::CustomContextMenu);
    root->addWidget(_result_view, 1);

    auto* actions = new QHBoxLayout;
    _retry_button->setObjectName(QStringLiteral("messageHistoryRetryButton"));
    _query_button->setObjectName(QStringLiteral("messageHistoryQueryButton"));
    actions->addStretch();
    actions->addWidget(_retry_button);
    actions->addWidget(_query_button);
    root->addLayout(actions);

    connect(_keyword_mode, &QRadioButton::toggled,
            this, &MessageHistoryDialog::refreshMode);
    connect(_query_button, &QPushButton::clicked,
            this, &MessageHistoryDialog::submitQuery);
    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retry();
        }
    });
    connect(_keyword_edit, &QLineEdit::returnPressed,
            this, &MessageHistoryDialog::submitQuery);
    connect(_result_view, &QListView::clicked,
            this, &MessageHistoryDialog::activateMessage);
    connect(_result_view, &QListView::customContextMenuRequested,
            this, &MessageHistoryDialog::showVoiceContextMenu);
    if (_controller != nullptr) {
        connect(_controller, &MessageHistoryController::stateChanged,
                this, &MessageHistoryDialog::refreshState);
        _controller->bindSession(_chat_session_id, std::move(chatTitle));
    }
    if (_attachment_controller != nullptr) {
        connect(_attachment_controller,
                &AttachmentController::attachmentChanged,
                this, &MessageHistoryDialog::completeAttachmentAction);
    }
    refreshMode();
    refreshState();
} // MessageHistoryDialog：创建支持富媒体播放识别的关键词或自然小时非模态结果窗口

const QString& MessageHistoryDialog::boundChatSessionId() const {
    return _chat_session_id;
} // boundChatSessionId：返回窗口打开时绑定且不会随主界面漂移的会话 ID

void MessageHistoryDialog::closeEvent(QCloseEvent* event) {
    if (_closing) {
        QDialog::closeEvent(event);
        return;
    }
    _closing = true;
    if (_controller != nullptr) {
        _controller->releaseSession(_chat_session_id);
    }
    QDialog::closeEvent(event);
} // closeEvent：关闭窗口时作废本会话仍在途的查询回调

void MessageHistoryDialog::refreshMode() {
    _forms->setCurrentIndex(_keyword_mode->isChecked() ? 0 : 1);
    _keyword_edit->setEnabled(_keyword_mode->isChecked());
    _start_hour_edit->setEnabled(_hour_mode->isChecked());
    _end_hour_edit->setEnabled(_hour_mode->isChecked());
} // refreshMode：在关键词输入与自然小时范围表单之间切换

void MessageHistoryDialog::refreshState() {
    if (_controller == nullptr
        || _controller->chatSessionId() != _chat_session_id) {
        _result_model->setMessages({}, {});
        _status_label->setText(QStringLiteral("历史消息服务尚未就绪"));
        _query_button->setEnabled(false);
        _retry_button->hide();
        if (!_closing && _controller != nullptr
            && !_chat_session_id.isEmpty()) {
            close();
        }
        return;
    }
    _status_label->setText(_controller->stateMessage());
    const bool failed = _controller->state()
        == MessageHistoryController::State::Failed;
    _status_label->setProperty("error", failed);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
    _result_model->setMessages(_controller->messages(),
                               _controller->currentUserId());
    const bool loading = _controller->state()
        == MessageHistoryController::State::Loading;
    _query_button->setEnabled(!loading);
    _retry_button->setVisible(failed && _controller->canRetry());
    _retry_button->setEnabled(!loading);
} // refreshState：映射独立查询状态、结果、失败样式与重试入口

void MessageHistoryDialog::submitQuery() {
    if (_controller == nullptr) {
        return;
    }
    if (_keyword_mode->isChecked()) {
        _controller->searchKeyword(_keyword_edit->text());
    } else {
        _controller->searchHours(_start_hour_edit->dateTime(),
                                 _end_hour_edit->dateTime());
    }
} // submitQuery：把当前模式的输入交给历史查询控制器验证并提交

void MessageHistoryDialog::activateMessage(const QModelIndex& index) {
    const auto* message = _result_model->messageAt(index.row());
    if (message == nullptr || (message->kind != ChatMessageKind::Image
                               && message->kind != ChatMessageKind::File
                               && message->kind != ChatMessageKind::Speech)) {
        return;
    }
    QByteArray content;
    const bool ready = _result_model->resolvedAttachmentAt(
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
        } else if (_attachment_controller != nullptr
                   && !message->fileId.isEmpty()) {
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
} // activateMessage：在独立历史结果中预览图片、保存文件或播放语音

void MessageHistoryDialog::showVoiceContextMenu(const QPoint& position) {
    const QModelIndex index = _result_view->indexAt(position);
    const auto* message = _result_model->messageAt(index.row());
    if (message == nullptr || message->kind != ChatMessageKind::Speech) {
        return;
    }
    QMenu menu(this);
    auto* recognize = menu.addAction(QStringLiteral("转文字"));
    if (menu.exec(_result_view->viewport()->mapToGlobal(position))
        == recognize) {
        recognizeVoiceMessage(index);
    }
} // showVoiceContextMenu：为历史语音气泡提供手动转文字菜单

void MessageHistoryDialog::recognizeVoiceMessage(const QModelIndex& index) {
    const auto* message = _result_model->messageAt(index.row());
    if (message == nullptr || message->kind != ChatMessageKind::Speech
        || _voice_controller == nullptr) {
        return;
    }
    QByteArray content;
    if (_result_model->resolvedAttachmentAt(index.row(), &content)) {
        _voice_controller->recognize(message->messageId, std::move(content));
    } else if (_attachment_controller != nullptr
               && !message->fileId.isEmpty()) {
        _pending_voice_actions.insert(message->fileId, 2);
        _attachment_controller->request(message->fileId);
    }
} // recognizeVoiceMessage：加载历史语音正文后提交可重试模拟识别

void MessageHistoryDialog::completeAttachmentAction(const QString& fileId) {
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
} // completeAttachmentAction：消费历史窗口仍在等待的附件预览或保存动作

void MessageHistoryDialog::performVoiceAction(const QString& fileId,
                                              int action) {
    if (_voice_controller == nullptr || _attachment_controller == nullptr) {
        return;
    }
    for (int row = 0; row < _result_model->rowCount(); ++row) {
        const auto* message = _result_model->messageAt(row);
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
} // performVoiceAction：历史附件就绪后恢复播放或手动识别意图

void MessageHistoryDialog::showAttachmentMessage(QString message,
                                                 bool error) {
    _status_label->setText(std::move(message));
    _status_label->setProperty("error", error);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
} // showAttachmentMessage：在历史窗口状态区展示附件动作结果

void MessageHistoryDialog::saveFileContent(const QString& path,
                                           const QByteArray& content) {
    QString error;
    const bool saved = saveAttachmentAtomically(path, content, &error);
    showAttachmentMessage(saved ? QStringLiteral("文件已保存") : error,
                          !saved);
} // saveFileContent：原子保存历史文件正文并展示结果

} // namespace im::qt
