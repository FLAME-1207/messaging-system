#include "im/qt/image_preview_dialog.h"

#include "im/qt/attachment_utils.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <utility>

namespace im::qt {

ImagePreviewDialog::ImagePreviewDialog(QByteArray content,
                                       QString suggestedName,
                                       QWidget* parent)
    : QDialog(parent),
      _content(std::move(content)),
      _suggested_name(safeSuggestedFileName(
          suggestedName, QStringLiteral("image"))),
      _image_label(new QLabel(this)),
      _status_label(new QLabel(this)),
      _save_button(new QPushButton(QStringLiteral("另存原图"), this)) {
    setObjectName(QStringLiteral("imagePreviewDialog"));
    setWindowTitle(QStringLiteral("图片预览"));
    setModal(false);
    setWindowModality(Qt::NonModal);
    resize(820, 660);
    setMinimumSize(480, 380);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);
    _image_label->setObjectName(QStringLiteral("imagePreviewContent"));
    _image_label->setAlignment(Qt::AlignCenter);
    _image_label->setMinimumSize(360, 260);
    _status_label->setObjectName(QStringLiteral("imagePreviewStatus"));
    _status_label->setWordWrap(true);
    _save_button->setObjectName(QStringLiteral("imagePreviewSaveButton"));

    QImage image;
    QString error;
    const bool decoded = decodeImagePreview(
        _content, QSize(760, 520), &image, &error);
    if (decoded) {
        _image_label->setPixmap(QPixmap::fromImage(image));
        _status_label->setText(QStringLiteral("原始图片 %1，可选择另存")
                                   .arg(friendlyFileSize(_content.size())));
    } else {
        _image_label->setText(QStringLiteral("图片无法预览"));
        _status_label->setText(error);
        _status_label->setProperty("error", true);
        _save_button->setEnabled(false);
    }

    auto* actions = new QHBoxLayout;
    auto* close = new QPushButton(QStringLiteral("关闭"), this);
    close->setObjectName(QStringLiteral("imagePreviewCloseButton"));
    actions->addStretch();
    actions->addWidget(_save_button);
    actions->addWidget(close);
    root->addWidget(_image_label, 1);
    root->addWidget(_status_label);
    root->addLayout(actions);

    connect(_save_button, &QPushButton::clicked,
            this, &ImagePreviewDialog::saveOriginal);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
} // ImagePreviewDialog：解码受限缩略图并创建非模态原图预览与保存入口

void ImagePreviewDialog::saveOriginal() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存原图"), _suggested_name,
        QStringLiteral("所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    const bool saved = saveAttachmentAtomically(path, _content, &error);
    _status_label->setText(saved ? QStringLiteral("原图已保存") : error);
    _status_label->setProperty("error", !saved);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
} // saveOriginal：让用户确认路径后原子保存原始图片正文

} // namespace im::qt
