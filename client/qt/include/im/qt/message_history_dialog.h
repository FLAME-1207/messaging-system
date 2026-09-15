#pragma once

#include <QByteArray>
#include <QDialog>
#include <QHash>
#include <QSet>
#include <QString>

class QCloseEvent;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QListView;
class QModelIndex;
class QPushButton;
class QRadioButton;
class QStackedWidget;

namespace im::qt {

class MessageHistoryController;
class MessageListModel;
class AttachmentController;
class VoiceController;

class MessageHistoryDialog final : public QDialog {
    Q_OBJECT

public:
    MessageHistoryDialog(MessageHistoryController* controller,
                         QString chatSessionId,
                         QString chatTitle,
                         AttachmentController* attachmentController = nullptr,
                         VoiceController* voiceController = nullptr,
                         QWidget* parent = nullptr);

    [[nodiscard]] const QString& boundChatSessionId() const;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void refreshMode();
    void refreshState();
    void submitQuery();
    void activateMessage(const QModelIndex& index);
    void showVoiceContextMenu(const QPoint& position);
    void recognizeVoiceMessage(const QModelIndex& index);
    void performVoiceAction(const QString& fileId, int action);
    void completeAttachmentAction(const QString& fileId);
    void showAttachmentMessage(QString message, bool error);
    void saveFileContent(const QString& path, const QByteArray& content);

    MessageHistoryController* _controller;
    AttachmentController* _attachment_controller;
    VoiceController* _voice_controller;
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
    QSet<QString> _pending_image_previews;
    QHash<QString, QString> _pending_file_saves;
    QHash<QString, int> _pending_voice_actions;
    bool _closing = false;
};

} // namespace im::qt
