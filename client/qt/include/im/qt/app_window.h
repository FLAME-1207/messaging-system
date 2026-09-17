#pragma once

#include <QMainWindow>
#include <QUrl>

class QLabel;
class QCloseEvent;
class QDialog;
class QPushButton;
class QStackedWidget;
class QTabWidget;
class QWidget;

namespace im::qt {

class AppConfig;
class AttachmentController;
class AuthController;
class FriendController;
class FriendNotificationRouter;
class FriendPage;
class HttpTransport;
class MessageController;
class MessageHistoryController;
class MessageNotificationRouter;
class ProfileController;
class PrivacyLogger;
class RealtimeController;
class SessionController;
class SessionNotificationRouter;
class SessionPage;
class VoiceController;

class AppWindow final : public QMainWindow {
    Q_OBJECT

public:
    enum class Page {
        Auth = 0,
        Overview = 1,
    };

    AppWindow(const AppConfig& config,
              AuthController* authController,
              RealtimeController* realtimeController = nullptr,
              ProfileController* profileController = nullptr,
              FriendController* friendController = nullptr,
              FriendNotificationRouter* friendNotificationRouter = nullptr,
              SessionController* sessionController = nullptr,
              SessionNotificationRouter* sessionNotificationRouter = nullptr,
              MessageController* messageController = nullptr,
              MessageNotificationRouter* messageNotificationRouter = nullptr,
              MessageHistoryController* messageHistoryController = nullptr,
              AttachmentController* attachmentController = nullptr,
              VoiceController* voiceController = nullptr,
              HttpTransport* httpTransport = nullptr,
              PrivacyLogger* privacyLogger = nullptr,
              QWidget* parent = nullptr);

    int pageCount() const;
    int currentPageIndex() const;
    bool showPage(Page page);

private:
    void closeEvent(QCloseEvent* event) override;
    QWidget* createOverviewPage(const AppConfig& config);
    QWidget* createProfileCard(QWidget* parent);
    QWidget* createEndpointRow(
        QWidget* parent,
        const QString& name,
        const QString& value,
        const QString& value_object_name);
    void refreshRealtimeStatus();
    void refreshProfile();
    void loadDataWhenReady();
    void openProfileEditor();
    void requestLogout();
    void requestFullSync();
    void endAccount(QString reason, bool showLogin, bool sessionInvalid);
    [[nodiscard]] bool confirmDiscardIfNeeded(const QString& action);
    void restorePreferences();
    void savePreferences() const;

    AuthController* _auth_controller;
    RealtimeController* _realtime_controller;
    ProfileController* _profile_controller;
    FriendController* _friend_controller;
    FriendNotificationRouter* _friend_notification_router;
    SessionController* _session_controller;
    SessionNotificationRouter* _session_notification_router;
    MessageController* _message_controller;
    MessageNotificationRouter* _message_notification_router;
    MessageHistoryController* _message_history_controller;
    AttachmentController* _attachment_controller;
    VoiceController* _voice_controller;
    HttpTransport* _http_transport;
    PrivacyLogger* _privacy_logger;
    QUrl _websocket_url;
    QStackedWidget* _pages{};
    QDialog* _profile_dialog{};
    QPushButton* _profile_nav_button{};
    QPushButton* _chat_nav_button{};
    QPushButton* _friend_nav_button{};
    QLabel* _connection_indicator{};
    QLabel* _realtime_status_label{};
    QPushButton* _realtime_retry_button{};
    QLabel* _profile_avatar_label{};
    QLabel* _profile_user_id_label{};
    QLabel* _profile_nickname_label{};
    QLabel* _profile_description_label{};
    QLabel* _profile_phone_label{};
    QLabel* _profile_status_label{};
    QPushButton* _profile_retry_button{};
    QPushButton* _profile_edit_button{};
    QPushButton* _logout_button{};
    QPushButton* _full_sync_button{};
    QTabWidget* _workspace_tabs{};
    SessionPage* _session_page{};
    FriendPage* _friend_page{};
};

} // namespace im::qt
