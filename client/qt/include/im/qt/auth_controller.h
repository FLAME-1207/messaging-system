#pragma once

#include "im/qt/auth_service.h"

#include <QObject>
#include <QString>

namespace im::qt {

class AuthController final : public QObject {
    Q_OBJECT

public:
    enum class Mode {
        Login,
        Register,
    };

    explicit AuthController(AuthService* service, QObject* parent = nullptr);

    [[nodiscard]] Mode mode() const;
    [[nodiscard]] bool isBusy() const;
    [[nodiscard]] const QString& message() const;
    [[nodiscard]] bool messageIsError() const;
    [[nodiscard]] const QString& sessionId() const;

    void toggleMode();
    void invalidateSession(QString message);
    void submit(const QString& nickname,
                const QString& password,
                const QString& confirmation = {});

signals:
    void stateChanged();
    void registrationSucceeded();
    void authenticated(const QString& sessionId);

private:
    [[nodiscard]] static bool isNicknameValid(const QString& nickname);
    [[nodiscard]] static bool isPasswordValid(const QString& password);
    void setValidationError(QString message);
    void finishRequest(AuthResult result, Mode submittedMode);

    AuthService* _service;
    Mode _mode = Mode::Login;
    bool _busy = false;
    QString _message;
    bool _message_is_error = false;
    QString _session_id;
};

} // namespace im::qt
