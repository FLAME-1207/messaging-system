#pragma once

#include "im/qt/session_service.h"

#include <QAbstractListModel>

namespace im::qt {

class ChatSessionListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    explicit ChatSessionListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index,
                  int role = Qt::DisplayRole) const override;
    void setSessions(QList<ChatSessionSummary> sessions);
    [[nodiscard]] const ChatSessionSummary* sessionAt(int row) const;
    [[nodiscard]] int rowForId(const QString& sessionId) const;

private:
    QList<ChatSessionSummary> _sessions;
};

} // namespace im::qt
