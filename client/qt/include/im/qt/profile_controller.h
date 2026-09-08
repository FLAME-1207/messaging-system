#pragma once

#include "im/qt/profile_service.h"

#include <QObject>
#include <QString>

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

    explicit ProfileController(ProfileService* service,
                               QObject* parent = nullptr);

    [[nodiscard]] State state() const;
    [[nodiscard]] const QString& statusText() const;
    [[nodiscard]] const UserProfile& profile() const;
    [[nodiscard]] bool canRetry() const;

    void load(const QString& sessionId);
    void retry();
    void clear();

signals:
    void stateChanged();

private:
    void complete(quint64 generation, ProfileResult result);
    void setState(State state, QString statusText);

    ProfileService* _service;
    State _state = State::Idle;
    QString _status_text;
    QString _session_id;
    UserProfile _profile;
    quint64 _generation = 0;
};

} // namespace im::qt
