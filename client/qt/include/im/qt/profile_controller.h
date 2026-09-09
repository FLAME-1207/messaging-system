#pragma once

#include "im/qt/profile_service.h"

#include <QObject>
#include <QString>

#include <functional>

class QTimer;

namespace im::qt {

class ProfileController final : public QObject {
    Q_OBJECT

public:
    enum class State {
        Idle,
        Loading,
        Ready,
        Failed,
    };

    enum class EditOperation {
        None,
        Nickname,
        Description,
        Avatar,
        PhoneCode,
        Phone,
    };

    enum class EditState {
        Idle,
        Submitting,
        Succeeded,
        Failed,
    };

    explicit ProfileController(ProfileService* service,
                               QObject* parent = nullptr);

    [[nodiscard]] State state() const;
    [[nodiscard]] const QString& statusText() const;
    [[nodiscard]] const UserProfile& profile() const;
    [[nodiscard]] bool canRetry() const;
    [[nodiscard]] EditOperation editOperation() const;
    [[nodiscard]] EditState editState() const;
    [[nodiscard]] bool isEditBusy() const;
    [[nodiscard]] const QString& editMessage() const;
    [[nodiscard]] bool editMessageIsError() const;
    [[nodiscard]] int phoneCodeCooldown() const;
    [[nodiscard]] bool hasPhoneCredential() const;
    [[nodiscard]] const QString& issuedPhone() const;

    void load(const QString& sessionId);
    void retry();
    void clear();
    void submitNickname(const QString& nickname);
    void submitDescription(const QString& description);
    void submitAvatar(QByteArray avatar);
    void updatePhoneNumber(const QString& phone);
    void requestPhoneCode(const QString& phone);
    void submitPhone(const QString& phone, const QString& verifyCode);

signals:
    void stateChanged();
    void editStateChanged();

private:
    using ProfilePatch = std::function<void(UserProfile&)>;

    [[nodiscard]] static bool isNicknameValid(const QString& nickname);
    [[nodiscard]] static bool isPhoneValid(const QString& phone);
    [[nodiscard]] static bool isVerifyCodeValid(const QString& verifyCode);
    [[nodiscard]] static bool isDescriptionValid(const QString& description);
    bool beginEdit(EditOperation operation, QString message,
                   quint64* generation);
    void complete(quint64 generation, ProfileResult result);
    void finishMutation(quint64 generation,
                        EditOperation operation,
                        ProfileMutationResult result,
                        QString successMessage,
                        ProfilePatch patch);
    void finishPhoneCodeRequest(quint64 generation,
                                QString requestedPhone,
                                PhoneCodeResult result);
    void refreshAfterMutation();
    void completeRefresh(quint64 generation, ProfileResult result);
    void setState(State state, QString statusText);
    void setEditFailure(EditOperation operation, QString message);
    void clearPhoneCredential(bool clearCooldown);

    ProfileService* _service;
    State _state = State::Idle;
    QString _status_text;
    QString _session_id;
    UserProfile _profile;
    quint64 _generation = 0;
    bool _refresh_failed = false;
    EditOperation _edit_operation = EditOperation::None;
    EditState _edit_state = EditState::Idle;
    QString _edit_message;
    bool _edit_message_is_error = false;
    quint64 _edit_generation = 0;
    QTimer* _cooldown_timer;
    int _phone_code_cooldown = 0;
    QString _current_phone;
    QString _issued_phone;
    QString _verify_code_id;
};

} // namespace im::qt
