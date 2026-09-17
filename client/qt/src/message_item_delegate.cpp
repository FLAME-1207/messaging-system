#include "im/qt/message_item_delegate.h"

#include "im/qt/attachment_controller.h"
#include "im/qt/attachment_utils.h"
#include "im/qt/message_list_model.h"
#include "im/qt/voice_controller.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDateTime>
#include <QPainter>
#include <QPalette>
#include <QStyleOptionViewItem>
#include <QTextDocument>

#include <algorithm>

namespace im::qt {
namespace {

QString VoiceBubbleText(const QModelIndex& index) {
    const bool ready = index.data(
        MessageListModel::AttachmentReadyRole).toBool();
    const auto attachment_state = static_cast<AttachmentController::State>(
        index.data(MessageListModel::AttachmentStateRole).toInt());
    const auto playback_state = static_cast<VoiceController::PlaybackState>(
        index.data(MessageListModel::VoicePlaybackStateRole).toInt());
    const auto recognition_state =
        static_cast<VoiceController::RecognitionState>(
            index.data(MessageListModel::VoiceRecognitionStateRole).toInt());
    QString action = playback_state == VoiceController::PlaybackState::Playing
        ? QStringLiteral("■ 点击停止")
        : ready ? QStringLiteral("▶ 点击播放")
        : attachment_state == AttachmentController::State::Loading
            ? QStringLiteral("正在加载语音…")
            : attachment_state == AttachmentController::State::Failed
                ? QStringLiteral("加载失败，点击重试")
                : QStringLiteral("点击加载并播放");
    QString text = QStringLiteral("语音 · %1\n%2 · 右键转文字")
        .arg(index.data(MessageListModel::VoiceDurationRole).toString(), action);
    const QString playback_message = index.data(
        MessageListModel::VoicePlaybackMessageRole).toString();
    if (!playback_message.isEmpty()) {
        text += QStringLiteral("\n%1").arg(playback_message);
    }
    if (recognition_state == VoiceController::RecognitionState::Ready) {
        text += QStringLiteral("\n转写：%1").arg(index.data(
            MessageListModel::VoiceRecognitionTextRole).toString());
    } else if (recognition_state != VoiceController::RecognitionState::Idle) {
        text += QStringLiteral("\n%1").arg(index.data(
            MessageListModel::VoiceRecognitionMessageRole).toString());
    }
    return text;
} // VoiceBubbleText：组合语音时长、加载播放动作和逐消息识别反馈

} // namespace

MessageItemDelegate::MessageItemDelegate(QObject* parent)
    : QStyledItemDelegate(parent) {
} // MessageItemDelegate：初始化文字、图片、文件与语音气泡绘制委托

void MessageItemDelegate::paint(QPainter* painter,
                                const QStyleOptionViewItem& option,
                                const QModelIndex& index) const {
    painter->save();
    const bool own = index.data(MessageListModel::OwnMessageRole).toBool();
    const QString sender = index.data(MessageListModel::SenderNameRole).toString();
    const auto kind = static_cast<ChatMessageKind>(
        index.data(MessageListModel::KindRole).toInt());
    QString text = index.data(MessageListModel::TextRole).toString();
    if (kind == ChatMessageKind::Speech) {
        text = VoiceBubbleText(index);
    } else if (kind == ChatMessageKind::File) {
        const qint64 size = index.data(MessageListModel::FileSizeRole).toLongLong();
        const bool ready = index.data(
            MessageListModel::AttachmentReadyRole).toBool();
        const auto state = static_cast<AttachmentController::State>(
            index.data(MessageListModel::AttachmentStateRole).toInt());
        QString action = ready ? QStringLiteral("点击另存为")
            : state == AttachmentController::State::Loading
                ? QStringLiteral("正在下载…")
                : state == AttachmentController::State::Failed
                    ? QStringLiteral("下载失败，点击重试")
                    : QStringLiteral("点击下载并保存");
        text = QStringLiteral("[文件] %1\n%2 · %3")
            .arg(index.data(MessageListModel::FileNameRole).toString(),
                 friendlyFileSize(size), action);
    }
    const qint64 timestamp = index.data(MessageListModel::TimestampRole).toLongLong();
    const QString meta = QStringLiteral("%1  %2")
        .arg(sender,
             QDateTime::fromSecsSinceEpoch(timestamp)
                 .toString(QStringLiteral("HH:mm")));

    const int horizontal_margin = 14;
    const int maximum_width = std::max(
        80, std::min(480, option.rect.width() * 2 / 3));
    if (kind == ChatMessageKind::Image) {
        const QImage image = index.data(
            MessageListModel::ImagePreviewRole).value<QImage>();
        const bool ready = index.data(
            MessageListModel::AttachmentReadyRole).toBool();
        const auto state = static_cast<AttachmentController::State>(
            index.data(MessageListModel::AttachmentStateRole).toInt());
        const QSize content_size = image.isNull()
            ? QSize(190, 76) : image.size();
        const int bubble_width = content_size.width() + 20;
        const int bubble_height = content_size.height() + 20;
        const int bubble_x = own
            ? option.rect.right() - horizontal_margin - bubble_width
            : option.rect.left() + horizontal_margin;
        const QRect bubble(bubble_x, option.rect.top() + 24,
                           bubble_width, bubble_height);
        const QRect meta_rect(bubble_x, option.rect.top(), bubble_width, 20);
        painter->setPen(QColor(QStringLiteral("#a0a0a0")));
        painter->drawText(meta_rect,
                          (own ? Qt::AlignRight : Qt::AlignLeft)
                              | Qt::AlignVCenter,
                          meta);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(own ? QStringLiteral("#32c69a")
                                     : QStringLiteral("#373737")));
        painter->drawRoundedRect(bubble, 10, 10);
        if (!image.isNull()) {
            painter->drawImage(bubble.adjusted(10, 10, -10, -10), image);
        } else {
            const QString placeholder = ready
                ? QStringLiteral("图片无法预览")
                : state == AttachmentController::State::Loading
                    ? QStringLiteral("正在加载图片…")
                    : state == AttachmentController::State::Failed
                        ? QStringLiteral("图片加载失败，点击重试")
                        : QStringLiteral("[图片] 点击加载");
            painter->setPen(QColor(own ? QStringLiteral("#102a22")
                                     : QStringLiteral("#f2f2f2")));
            painter->drawText(bubble.adjusted(12, 8, -12, -8),
                              Qt::AlignCenter | Qt::TextWordWrap,
                              placeholder);
        }
        painter->restore();
        return;
    }
    QTextDocument document;
    document.setDefaultFont(option.font);
    document.setPlainText(text);
    document.setTextWidth(maximum_width - 24);
    const QSizeF text_size = document.size();
    const int bubble_width = std::min(
        maximum_width, std::max(92, static_cast<int>(document.idealWidth()) + 25));
    const int bubble_height = std::max(
        42, static_cast<int>(text_size.height()) + 18);
    const int bubble_x = own
        ? option.rect.right() - horizontal_margin - bubble_width
        : option.rect.left() + horizontal_margin;
    const QRect bubble(bubble_x, option.rect.top() + 24,
                       bubble_width, bubble_height);
    const QRect meta_rect(bubble_x, option.rect.top(), bubble_width, 20);

    painter->setPen(QColor(QStringLiteral("#a0a0a0")));
    painter->drawText(meta_rect,
                      (own ? Qt::AlignRight : Qt::AlignLeft)
                          | Qt::AlignVCenter,
                      meta);
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(own ? QStringLiteral("#32c69a")
                                 : QStringLiteral("#373737")));
    painter->drawRoundedRect(bubble, 10, 10);
    document.setTextWidth(bubble_width - 24);
    painter->translate(bubble.left() + 12, bubble.top() + 9);
    QAbstractTextDocumentLayout::PaintContext text_context;
    const QColor text_color(own ? QStringLiteral("#102a22")
                                : QStringLiteral("#f2f2f2"));
    text_context.palette.setColor(QPalette::Text, text_color);
    text_context.palette.setColor(QPalette::WindowText, text_color);
    text_context.clip = QRectF(0, 0, bubble_width - 24, bubble_height - 18);
    document.documentLayout()->draw(painter, text_context);
    painter->restore();
} // paint：按发送方向绘制深色聊天区中的薄荷绿与深灰高对比消息气泡

QSize MessageItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                    const QModelIndex& index) const {
    const auto kind = static_cast<ChatMessageKind>(
        index.data(MessageListModel::KindRole).toInt());
    if (kind == ChatMessageKind::Image) {
        const QImage image = index.data(
            MessageListModel::ImagePreviewRole).value<QImage>();
        return QSize(option.rect.width(),
                     (image.isNull() ? 76 : image.height()) + 64);
    }
    QString text = index.data(MessageListModel::TextRole).toString();
    if (kind == ChatMessageKind::Speech) {
        text = VoiceBubbleText(index);
    } else if (kind == ChatMessageKind::File) {
        text += QStringLiteral("\n%1 · 点击下载并保存").arg(
            friendlyFileSize(index.data(
                MessageListModel::FileSizeRole).toLongLong()));
    }
    QTextDocument document;
    document.setDefaultFont(option.font);
    document.setPlainText(text);
    document.setTextWidth(std::max(156, option.rect.width() * 2 / 3 - 24));
    return QSize(option.rect.width(),
                 std::max(78, static_cast<int>(document.size().height()) + 52));
} // sizeHint：按文字、文件、语音说明或图片缩略图预留消息高度

} // namespace im::qt
