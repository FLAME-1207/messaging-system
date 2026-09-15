#pragma once

#include "im/qt/auth_service.h"

#include <QObject>
#include <QString>

class QTimer;

namespace im::qt {

class AuthController final : public QObject {
    Q_OBJECT

public:
    enum class Mode {
        Login,
        Register,
    };

    enum class Method {
        Username,
        Phone,
    };

    explicit AuthController(AuthService* service, QObject* parent = nullptr);

    [[nodiscard]] Mode mode() const;
    [[nodiscard]] Method method() const;
    [[nodiscard]] bool isBusy() const;
    [[nodiscard]] bool isRequestingPhoneCode() const;
    [[nodiscard]] int phoneCodeCooldown() const;
    [[nodiscard]] bool hasPhoneCredential() const;
    [[nodiscard]] const QString& issuedPhone() const;
    [[nodiscard]] const QString& message() const;
    [[nodiscard]] bool messageIsError() const;
    [[nodiscard]] const QString& sessionId() const;

    void toggleMode();
    void toggleMethod();
    void updatePhoneNumber(const QString& phone);
    void requestPhoneCode(const QString& phone);
    void invalidateSession(QString message);
    void signOut();
    void submit(const QString& nickname,
                const QString& password,
                const QString& confirmation = {});
    void submitPhone(const QString& phone, const QString& verifyCode);

signals:
    void stateChanged();
    void registrationSucceeded();
    void authenticated(const QString& sessionId);

private:
    enum class Operation {
        None,
        RequestingCode,
        Submitting,
    };

    [[nodiscard]] static bool isNicknameValid(const QString& nickname);
    [[nodiscard]] static bool isPasswordValid(const QString& password);
    [[nodiscard]] static bool isPhoneValid(const QString& phone);
    [[nodiscard]] static bool isVerifyCodeValid(const QString& verifyCode);
    void setValidationError(QString message);
    void clearPhoneCredential(bool clearCooldown);
    void finishPhoneCodeRequest(PhoneCodeResult result,
                                const QString& requestedPhone,
                                quint64 generation);
    void finishRequest(AuthResult result,
                       Mode submittedMode,
                       Method submittedMethod,
                       quint64 generation);

    AuthService* _service;
    Mode _mode = Mode::Login;
    Method _method = Method::Username;
    Operation _operation = Operation::None;
    QTimer* _cooldown_timer;
    int _phone_code_cooldown = 0;
    quint64 _request_generation = 0;
    QString _current_phone;
    QString _issued_phone;
    QString _verify_code_id;
    QString _message;
    bool _message_is_error = false;
    QString _session_id;
};

} // namespace im::qt
