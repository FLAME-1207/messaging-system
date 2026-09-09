#pragma once

#include <QByteArray>
#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QTextEdit;

namespace im::qt {

class ProfileController;

class ProfileEditDialog final : public QDialog {
    Q_OBJECT

public:
    explicit ProfileEditDialog(ProfileController* controller,
                               QWidget* parent = nullptr);

    bool loadAvatarFile(const QString& path);

private:
    void refreshUi();
    void showLocalAvatarMessage(QString message, bool error);

    ProfileController* _controller;
    QLineEdit* _nickname_edit{};
    QTextEdit* _description_edit{};
    QLabel* _avatar_preview{};
    QLabel* _nickname_status{};
    QLabel* _description_status{};
    QLabel* _avatar_status{};
    QLabel* _phone_status{};
    QPushButton* _nickname_button{};
    QPushButton* _description_button{};
    QPushButton* _avatar_select_button{};
    QPushButton* _avatar_upload_button{};
    QLineEdit* _phone_edit{};
    QLineEdit* _verify_code_edit{};
    QPushButton* _phone_code_button{};
    QPushButton* _phone_button{};
    QByteArray _avatar_bytes;
    bool _avatar_submission_pending = false;
    bool _has_local_edit_action = false;
};

} // namespace im::qt
