#pragma once

#include <QByteArray>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QWidget>

class QEvent;
class QLabel;
class QListView;
class QLineEdit;
class QModelIndex;
class QPushButton;
class QSortFilterProxyModel;
class QTextEdit;

namespace im::qt {

class ChatSessionListModel;
class AttachmentController;
class FriendController;
class MessageController;
class MessageHistoryController;
class MessageHistoryDialog;
class MessageListModel;
class ProfileController;
class SessionController;
class VoiceController;

class SessionPage final : public QWidget {
    Q_OBJECT

public:
    SessionPage(SessionController* controller,
                FriendController* friendController,
                ProfileController* profileController,
                MessageController* messageController = nullptr,
                MessageHistoryController* messageHistoryController = nullptr,
                AttachmentController* attachmentController = nullptr,
                VoiceController* voiceController = nullptr,
                QWidget* parent = nullptr);

    [[nodiscard]] bool hasUnsavedWork() const;
    void clearAccountState();
    void refreshSelectedMessages();

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void refreshSessions();
    void refreshSelection();
    void refreshMessages(const QString& sessionId = {});
    void refreshSendState(const QString& sessionId = {});
    void refreshCreateAvailability();
    void openCreateGroup();
    void openMessageHistory();
    void showMembers();
    void submitDraft();
    void selectAndSendImage();
    void selectAndSendFile();
    void toggleVoiceRecording();
    void refreshVoiceDraft();
    void previewVoiceDraft();
    void sendVoiceDraft();
    void cancelVoiceDraft();
    void activateMessage(const QModelIndex& index);
    void showVoiceContextMenu(const QPoint& position);
    void recognizeVoiceMessage(const QModelIndex& index);
    void performVoiceAction(const QString& fileId, int action);
    void completeAttachmentAction(const QString& fileId);
    void showAttachmentMessage(QString message, bool error);
    void saveFileContent(const QString& path, const QByteArray& content);

    SessionController* _controller;
    FriendController* _friend_controller;
    ProfileController* _profile_controller;
    MessageController* _message_controller;
    MessageHistoryController* _message_history_controller;
    AttachmentController* _attachment_controller;
    VoiceController* _voice_controller;
    ChatSessionListModel* _model;
    QSortFilterProxyModel* _search_model;
    MessageListModel* _message_model;
    QLabel* _status_label;
    QLabel* _event_label;
    QPushButton* _retry_button;
    QPushButton* _create_button;
    QLineEdit* _session_search;
    QListView* _session_view;
    QLabel* _detail_title;
    QLabel* _detail_kind;
    QLabel* _detail_id;
    QLabel* _detail_peer;
    QLabel* _message_status;
    QListView* _message_view;
    QTextEdit* _message_edit;
    QPushButton* _send_button;
    QPushButton* _image_button;
    QPushButton* _file_button;
    QPushButton* _voice_button;
    QWidget* _voice_draft_panel;
    QLabel* _voice_draft_label;
    QPushButton* _voice_preview_button;
    QPushButton* _voice_send_button;
    QPushButton* _voice_cancel_button;
    QPushButton* _member_button;
    QPushButton* _history_button;
    QString _displayed_session_id;
    QHash<QString, QString> _drafts;
    QHash<QString, int> _last_send_states;
    QSet<QString> _pending_image_previews;
    QHash<QString, QString> _pending_file_saves;
    QHash<QString, int> _pending_voice_actions;
    QPointer<MessageHistoryDialog> _history_dialog;
};

} // namespace im::qt
