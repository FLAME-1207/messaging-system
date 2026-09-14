#pragma once

#include <QHash>
#include <QPointer>
#include <QWidget>

class QEvent;
class QLabel;
class QListView;
class QPushButton;
class QTextEdit;

namespace im::qt {

class ChatSessionListModel;
class FriendController;
class MessageController;
class MessageHistoryController;
class MessageHistoryDialog;
class MessageListModel;
class ProfileController;
class SessionController;

class SessionPage final : public QWidget {
    Q_OBJECT

public:
    SessionPage(SessionController* controller,
                FriendController* friendController,
                ProfileController* profileController,
                MessageController* messageController = nullptr,
                MessageHistoryController* messageHistoryController = nullptr,
                QWidget* parent = nullptr);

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

    SessionController* _controller;
    FriendController* _friend_controller;
    ProfileController* _profile_controller;
    MessageController* _message_controller;
    MessageHistoryController* _message_history_controller;
    ChatSessionListModel* _model;
    MessageListModel* _message_model;
    QLabel* _status_label;
    QLabel* _event_label;
    QPushButton* _retry_button;
    QPushButton* _create_button;
    QListView* _session_view;
    QLabel* _detail_title;
    QLabel* _detail_kind;
    QLabel* _detail_id;
    QLabel* _detail_peer;
    QLabel* _message_status;
    QListView* _message_view;
    QTextEdit* _message_edit;
    QPushButton* _send_button;
    QPushButton* _member_button;
    QPushButton* _history_button;
    QString _displayed_session_id;
    QHash<QString, QString> _drafts;
    QHash<QString, int> _last_send_states;
    QPointer<MessageHistoryDialog> _history_dialog;
};

} // namespace im::qt
