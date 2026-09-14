#pragma once

#include <QDialog>
#include <QString>

class QCloseEvent;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QListView;
class QPushButton;
class QRadioButton;
class QStackedWidget;

namespace im::qt {

class MessageHistoryController;
class MessageListModel;

class MessageHistoryDialog final : public QDialog {
    Q_OBJECT

public:
    MessageHistoryDialog(MessageHistoryController* controller,
                         QString chatSessionId,
                         QString chatTitle,
                         QWidget* parent = nullptr);

    [[nodiscard]] const QString& boundChatSessionId() const;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void refreshMode();
    void refreshState();
    void submitQuery();

    MessageHistoryController* _controller;
    QString _chat_session_id;
    QLabel* _status_label;
    QRadioButton* _keyword_mode;
    QRadioButton* _hour_mode;
    QStackedWidget* _forms;
    QLineEdit* _keyword_edit;
    QDateTimeEdit* _start_hour_edit;
    QDateTimeEdit* _end_hour_edit;
    QListView* _result_view;
    MessageListModel* _result_model;
    QPushButton* _query_button;
    QPushButton* _retry_button;
    bool _closing = false;
};

} // namespace im::qt
