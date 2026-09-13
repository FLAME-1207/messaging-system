#include "im/qt/message_item_delegate.h"

#include "im/qt/message_list_model.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDateTime>
#include <QPainter>
#include <QPalette>
#include <QStyleOptionViewItem>
#include <QTextDocument>

#include <algorithm>

namespace im::qt {

MessageItemDelegate::MessageItemDelegate(QObject* parent)
    : QStyledItemDelegate(parent) {
} // MessageItemDelegate：初始化文字消息气泡绘制委托

void MessageItemDelegate::paint(QPainter* painter,
                                const QStyleOptionViewItem& option,
                                const QModelIndex& index) const {
    painter->save();
    const bool own = index.data(MessageListModel::OwnMessageRole).toBool();
    const QString sender = index.data(MessageListModel::SenderNameRole).toString();
    const QString text = index.data(MessageListModel::TextRole).toString();
    const qint64 timestamp = index.data(MessageListModel::TimestampRole).toLongLong();
    const QString meta = QStringLiteral("%1  %2")
        .arg(sender,
             QDateTime::fromSecsSinceEpoch(timestamp)
                 .toString(QStringLiteral("HH:mm")));

    const int horizontal_margin = 14;
    const int maximum_width = std::max(
        80, std::min(480, option.rect.width() * 2 / 3));
    QTextDocument document;
    document.setDefaultFont(option.font);
    document.setPlainText(text);
    document.setTextWidth(maximum_width - 24);
    const QSizeF text_size = document.size();
    const int bubble_width = std::min(
        maximum_width, std::max(92, static_cast<int>(text_size.width()) + 24));
    const int bubble_height = std::max(
        42, static_cast<int>(text_size.height()) + 18);
    const int bubble_x = own
        ? option.rect.right() - horizontal_margin - bubble_width
        : option.rect.left() + horizontal_margin;
    const QRect bubble(bubble_x, option.rect.top() + 24,
                       bubble_width, bubble_height);
    const QRect meta_rect(bubble_x, option.rect.top(), bubble_width, 20);

    painter->setPen(QColor(QStringLiteral("#687487")));
    painter->drawText(meta_rect,
                      (own ? Qt::AlignRight : Qt::AlignLeft)
                          | Qt::AlignVCenter,
                      meta);
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(own ? QStringLiteral("#95ec69")
                                 : QStringLiteral("#d5f5c6")));
    painter->drawRoundedRect(bubble, 10, 10);
    document.setTextWidth(bubble_width - 24);
    painter->translate(bubble.left() + 12, bubble.top() + 9);
    QAbstractTextDocumentLayout::PaintContext text_context;
    text_context.palette.setColor(QPalette::Text, QColor(Qt::black));
    text_context.palette.setColor(QPalette::WindowText, QColor(Qt::black));
    text_context.clip = QRectF(0, 0, bubble_width - 24, bubble_height - 18);
    document.documentLayout()->draw(painter, text_context);
    painter->restore();
} // paint：按发送方向绘制元信息与自动换行的文字气泡

QSize MessageItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                    const QModelIndex& index) const {
    QTextDocument document;
    document.setDefaultFont(option.font);
    document.setPlainText(index.data(MessageListModel::TextRole).toString());
    document.setTextWidth(std::max(156, option.rect.width() * 2 / 3 - 24));
    return QSize(option.rect.width(),
                 std::max(78, static_cast<int>(document.size().height()) + 52));
} // sizeHint：按正文换行高度为每条消息预留气泡空间

} // namespace im::qt
