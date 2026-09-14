#pragma once

#include "im/qt/attachment_service.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

namespace im::qt {

class AttachmentController final : public QObject {
    Q_OBJECT

public:
    enum class State { Idle, Loading, Ready, Failed };

    explicit AttachmentController(AttachmentService* service,
                                  QObject* parent = nullptr);

    void start(QString sessionId);
    void clear();
    bool request(QString fileId, qint64 expectedSize = -1);
    [[nodiscard]] State state(const QString& fileId) const;
    [[nodiscard]] QString message(const QString& fileId) const;
    [[nodiscard]] bool hasContent(const QString& fileId) const;
    [[nodiscard]] QByteArray content(const QString& fileId) const;

signals:
    void attachmentChanged(const QString& fileId);

private:
    struct Entry {
        State state = State::Idle;
        QString message;
        QByteArray content;
        qint64 expectedSize = -1;
        quint64 revision = 0;
    };

    void complete(quint64 generation,
                  quint64 revision,
                  QString fileId,
                  FileDownloadResult result);

    AttachmentService* _service;
    QString _session_id;
    quint64 _generation = 0;
    QHash<QString, Entry> _entries;
};

} // namespace im::qt
