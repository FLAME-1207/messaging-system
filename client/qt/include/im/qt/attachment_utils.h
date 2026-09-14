#pragma once

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

namespace im::qt {

struct LocalAttachment {
    QByteArray content;
    QString fileName;
    QSize imageSize;
};

[[nodiscard]] bool loadImageAttachment(const QString& path,
                                       LocalAttachment* attachment,
                                       QString* errorMessage);
[[nodiscard]] bool loadFileAttachment(const QString& path,
                                      LocalAttachment* attachment,
                                      QString* errorMessage);
[[nodiscard]] bool decodeImagePreview(const QByteArray& content,
                                      const QSize& maximumSize,
                                      QImage* image,
                                      QString* errorMessage = nullptr);
[[nodiscard]] QString safeSuggestedFileName(const QString& name,
                                            const QString& fallback);
[[nodiscard]] QString suggestedImageFileName(const QString& name,
                                             const QByteArray& content);
[[nodiscard]] QString friendlyFileSize(qint64 bytes);
[[nodiscard]] bool saveAttachmentAtomically(const QString& path,
                                            const QByteArray& content,
                                            QString* errorMessage);

} // namespace im::qt
