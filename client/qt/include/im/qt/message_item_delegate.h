#pragma once

#include <QStyledItemDelegate>

namespace im::qt {

class MessageItemDelegate final : public QStyledItemDelegate {
public:
    explicit MessageItemDelegate(QObject* parent = nullptr);

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;
};

} // namespace im::qt
