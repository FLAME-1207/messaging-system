#pragma once

#include "im/qt/message_service.h"

#include <QDateTime>
#include <QObject>
#include <QString>

namespace im::qt {

class MessageHistoryController final : public QObject {
    Q_OBJECT

public:
    enum class Mode { Keyword, HourRange };
    enum class State { Idle, Loading, Ready, Empty, Failed };

    explicit MessageHistoryController(MessageService* service,
                                      QObject* parent = nullptr);

    [[nodiscard]] Mode mode() const;
    [[nodiscard]] State state() const;
    [[nodiscard]] const QString& stateMessage() const;
    [[nodiscard]] const QString& chatSessionId() const;
    [[nodiscard]] const QString& chatTitle() const;
    [[nodiscard]] const QString& currentUserId() const;
    [[nodiscard]] const QList<ChatMessage>& messages() const;
    [[nodiscard]] bool canRetry() const;

    void start(QString sessionId);
    void setCurrentUserId(QString userId);
    bool bindSession(QString chatSessionId, QString chatTitle);
    void releaseSession(const QString& chatSessionId);
    void clear();
    bool searchKeyword(QString keyword);
    bool searchHours(QDateTime startHour, QDateTime endHour);
    bool retry();

signals:
    void stateChanged();

private:
    static QDateTime startOfHour(QDateTime value);
    static QDateTime endOfHour(QDateTime value);
    void beginQuery(Mode mode);
    void completeQuery(quint64 generation,
                       quint64 revision,
                       QString chatSessionId,
                       MessageQueryResult result);
    bool failValidation(QString message);

    MessageService* _service;
    QString _session_id;
    QString _current_user_id;
    QString _chat_session_id;
    QString _chat_title;
    Mode _mode = Mode::Keyword;
    State _state = State::Idle;
    QString _state_message = QStringLiteral("输入关键词或选择时间范围");
    QList<ChatMessage> _messages;
    QString _last_keyword;
    QDateTime _last_start_hour;
    QDateTime _last_end_hour;
    quint64 _generation = 0;
    quint64 _query_revision = 0;
    bool _retry_available = false;
};

} // namespace im::qt
