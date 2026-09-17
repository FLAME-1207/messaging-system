#include "im/qt/chat_session_list_model.h"

#include <QColor>
#include <QPainter>
#include <QPixmap>

#include <utility>

namespace im::qt {
namespace {

QPixmap SessionAvatar(const ChatSessionSummary& session) {
    QPixmap pixmap;
    if (!session.avatar.isEmpty() && pixmap.loadFromData(session.avatar)) {
        return pixmap.scaled(52, 52, Qt::KeepAspectRatioByExpanding,
                             Qt::SmoothTransformation);
    }
    pixmap = QPixmap(52, 52);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#dce6f1")));
    painter.drawEllipse(pixmap.rect());
    painter.setPen(QColor(QStringLiteral("#52657a")));
    QFont font = painter.font();
    font.setPixelSize(20);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter,
                     session.kind == ChatSessionKind::Single
                         ? QStringLiteral("人") : QStringLiteral("群"));
    return pixmap;
} // SessionAvatar：解码会话头像并为单聊或群聊绘制本地回退图标

} // namespace

ChatSessionListModel::ChatSessionListModel(QObject* parent)
    : QAbstractListModel(parent) {
} // ChatSessionListModel：初始化只读会话列表模型

int ChatSessionListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : _sessions.size();
} // rowCount：返回顶层会话行数

QVariant ChatSessionListModel::data(const QModelIndex& index,
                                    int role) const {
    if (!index.isValid() || index.row() < 0
        || index.row() >= _sessions.size()) {
        return {};
    }
    const auto& session = _sessions.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return session.unreadCount > 0
            ? QStringLiteral("%1  (%2)\n%3")
                  .arg(session.name)
                  .arg(session.unreadCount)
                  .arg(session.previewText)
            : QStringLiteral("%1\n%2").arg(session.name, session.previewText);
    case Qt::ToolTipRole:
        return QStringLiteral("%1\n%2")
            .arg(session.name, session.previewText);
    case Qt::DecorationRole:
        return SessionAvatar(session);
    case Qt::UserRole:
        return session.sessionId;
    case Qt::UserRole + 1:
        return session.previewText;
    case Qt::UserRole + 2:
        return session.unreadCount;
    case Qt::UserRole + 3:
        return session.latestTimestamp;
    case Qt::UserRole + 4:
        return session.name;
    default:
        return {};
    }
} // data：向视图提供会话名、头像、摘要和稳定 ID

void ChatSessionListModel::setSessions(
    QList<ChatSessionSummary> sessions) {
    beginResetModel();
    _sessions = std::move(sessions);
    endResetModel();
} // setSessions：原子替换会话快照并通知视图刷新

const ChatSessionSummary* ChatSessionListModel::sessionAt(int row) const {
    return row < 0 || row >= _sessions.size() ? nullptr : &_sessions.at(row);
} // sessionAt：安全返回指定行的会话对象

int ChatSessionListModel::rowForId(const QString& sessionId) const {
    for (int row = 0; row < _sessions.size(); ++row) {
        if (_sessions.at(row).sessionId == sessionId) {
            return row;
        }
    }
    return -1;
} // rowForId：按稳定会话 ID 定位模型行

} // namespace im::qt
