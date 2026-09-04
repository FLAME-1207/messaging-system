#pragma once

#include <QMainWindow>
#include <QUrl>

class QLabel;
class QPushButton;
class QStackedWidget;
class QWidget;

namespace im::qt {

class AppConfig;
class AuthController;
class RealtimeController;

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
              QWidget* parent = nullptr);

    int pageCount() const;
    int currentPageIndex() const;
    bool showPage(Page page);

private:
    QWidget* createOverviewPage(const AppConfig& config);
    QWidget* createEndpointRow(
        QWidget* parent,
        const QString& name,
        const QString& value,
        const QString& value_object_name);
    void refreshRealtimeStatus();

    AuthController* _auth_controller;
    RealtimeController* _realtime_controller;
    QUrl _websocket_url;
    QStackedWidget* _pages{};
    QLabel* _realtime_status_label{};
    QPushButton* _realtime_retry_button{};
};

} // namespace im::qt
