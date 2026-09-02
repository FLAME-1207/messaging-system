#pragma once

#include <QMainWindow>

class QLabel;
class QStackedWidget;
class QWidget;

namespace im::qt {

class AppConfig;
class AuthController;

class AppWindow final : public QMainWindow {
    Q_OBJECT

public:
    enum class Page {
        Auth = 0,
        Overview = 1,
    };

    AppWindow(const AppConfig& config,
              AuthController* authController,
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

    QStackedWidget* _pages{};
};

} // namespace im::qt
