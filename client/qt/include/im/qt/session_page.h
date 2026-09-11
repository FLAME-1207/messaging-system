#pragma once

#include <QWidget>

class QLabel;
class QListView;
class QListWidget;
class QPushButton;

namespace im::qt {

class ChatSessionListModel;
class FriendController;
class ProfileController;
class SessionController;

class SessionPage final : public QWidget {
    Q_OBJECT

public:
    SessionPage(SessionController* controller,
                FriendController* friendController,
                ProfileController* profileController,
                QWidget* parent = nullptr);

private:
    void refreshSessions();
    void refreshSelection();
    void refreshMembers(const QString& sessionId = {});
    void refreshCreateAvailability();
    void openCreateGroup();

    SessionController* _controller;
    FriendController* _friend_controller;
    ProfileController* _profile_controller;
    ChatSessionListModel* _model;
    QLabel* _status_label;
    QLabel* _event_label;
    QPushButton* _retry_button;
    QPushButton* _create_button;
    QListView* _session_view;
    QLabel* _detail_title;
    QLabel* _detail_kind;
    QLabel* _detail_id;
    QLabel* _detail_peer;
    QLabel* _member_status;
    QPushButton* _member_retry_button;
    QListWidget* _member_list;
};

} // namespace im::qt
