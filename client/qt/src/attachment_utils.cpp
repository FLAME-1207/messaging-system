#include "im/qt/attachment_utils.h"

#include "im/qt/attachment_policy.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>

#include <utility>

namespace im::qt {
namespace {

bool Fail(QString message, QString* errorMessage) {
    if (errorMessage != nullptr) {
        *errorMessage = std::move(message);
    }
    return false;
} // Fail：向附件工具调用方交付本地校验或文件错误

bool ReadBoundedFile(const QString& path,
                     qint64 maximumBytes,
                     bool allowEmpty,
                     QByteArray* content,
                     QString* errorMessage) {
    if (content == nullptr || path.isEmpty()) {
        return Fail(QStringLiteral("文件路径无效"), errorMessage);
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return Fail(QStringLiteral("无法读取所选文件：%1").arg(file.errorString()),
                    errorMessage);
    }
    const qint64 expected = file.size();
    if (expected < 0 || expected > maximumBytes
        || (!allowEmpty && expected == 0)) {
        return Fail(allowEmpty
            ? QStringLiteral("文件不能超过 %1 MiB")
                  .arg(maximumBytes / 1024 / 1024)
            : QStringLiteral("图片必须非空且不超过 %1 MiB")
                  .arg(maximumBytes / 1024 / 1024),
            errorMessage);
    }
    QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError || bytes.size() != expected) {
        return Fail(QStringLiteral("读取文件时发生错误或正文不完整"),
                    errorMessage);
    }
    *content = std::move(bytes);
    return true;
} // ReadBoundedFile：在整块读取前检查大小并拒绝短读或读取错误

bool ValidateImage(const QByteArray& content,
                   QSize* imageSize,
                   QByteArray* format,
                   QString* errorMessage) {
    QBuffer buffer;
    buffer.setData(content);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return Fail(QStringLiteral("无法检查图片正文"), errorMessage);
    }
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    if (!reader.canRead()) {
        return Fail(QStringLiteral("所选文件不是 Qt 可解码图片"), errorMessage);
    }
    const QSize size = reader.size();
    if (!size.isValid() || size.width() <= 0 || size.height() <= 0
        || static_cast<qint64>(size.width()) * size.height()
            > kMaximumImagePixels) {
        return Fail(QStringLiteral("图片尺寸无效或超过 16 MP"), errorMessage);
    }
    if (imageSize != nullptr) {
        *imageSize = size;
    }
    if (format != nullptr) {
        *format = reader.format().toLower();
    }
    return true;
} // ValidateImage：按真实格式、正尺寸与 16 MP 上限预检图片

} // namespace

bool loadImageAttachment(const QString& path,
                         LocalAttachment* attachment,
                         QString* errorMessage) {
    if (attachment == nullptr) {
        return Fail(QStringLiteral("图片接收对象无效"), errorMessage);
    }
    LocalAttachment loaded;
    if (!ReadBoundedFile(path, kMaximumImageBytes, false,
                         &loaded.content, errorMessage)
        || !ValidateImage(loaded.content, &loaded.imageSize, nullptr,
                          errorMessage)) {
        return false;
    }
    loaded.fileName = safeSuggestedFileName(
        QFileInfo(path).fileName(), QStringLiteral("image"));
    *attachment = std::move(loaded);
    return true;
} // loadImageAttachment：读取非空 8 MiB 内且不超过 16 MP 的可解码图片

bool loadFileAttachment(const QString& path,
                        LocalAttachment* attachment,
                        QString* errorMessage) {
    if (attachment == nullptr) {
        return Fail(QStringLiteral("文件接收对象无效"), errorMessage);
    }
    LocalAttachment loaded;
    loaded.fileName = safeSuggestedFileName(
        QFileInfo(path).fileName(), QString{});
    if (loaded.fileName.isEmpty()
        || loaded.fileName.size() > kMaximumAttachmentFileNameLength) {
        return Fail(QStringLiteral("文件名必须为 1～255 个字符"), errorMessage);
    }
    if (!ReadBoundedFile(path, kMaximumFileBytes, true,
                         &loaded.content, errorMessage)) {
        return false;
    }
    *attachment = std::move(loaded);
    return true;
} // loadFileAttachment：读取允许零字节且不超过 12 MiB 的安全基础文件名

bool decodeImagePreview(const QByteArray& content,
                        const QSize& maximumSize,
                        QImage* image,
                        QString* errorMessage) {
    if (image == nullptr || !maximumSize.isValid()) {
        return Fail(QStringLiteral("图片预览参数无效"), errorMessage);
    }
    QSize source_size;
    if (!ValidateImage(content, &source_size, nullptr, errorMessage)) {
        return false;
    }
    QBuffer buffer;
    buffer.setData(content);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return Fail(QStringLiteral("无法读取图片预览正文"), errorMessage);
    }
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    const QSize scaled = source_size.scaled(maximumSize, Qt::KeepAspectRatio);
    if (scaled.width() < source_size.width()
        || scaled.height() < source_size.height()) {
        reader.setScaledSize(scaled);
    }
    QImage decoded = reader.read();
    if (decoded.isNull()) {
        return Fail(QStringLiteral("图片解码失败：%1").arg(reader.errorString()),
                    errorMessage);
    }
    *image = std::move(decoded);
    return true;
} // decodeImagePreview：预检像素后按最大展示尺寸解码图片以限制内存

QString safeSuggestedFileName(const QString& name, const QString& fallback) {
    QString safe = QFileInfo(name).fileName();
    safe.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1f<>:\"/\\\\|?*]")),
                 QStringLiteral("_"));
    safe = safe.trimmed();
    if (safe == QStringLiteral(".") || safe == QStringLiteral("..")) {
        safe.clear();
    }
    if (safe.isEmpty()) {
        safe = fallback;
    }
    return safe.left(kMaximumAttachmentFileNameLength);
} // safeSuggestedFileName：移除路径和 Windows 非法字符并限制建议名称长度

QString suggestedImageFileName(const QString& name,
                               const QByteArray& content) {
    QString safe = safeSuggestedFileName(name, QStringLiteral("image"));
    if (!QFileInfo(safe).suffix().isEmpty()) {
        return safe;
    }
    QBuffer buffer;
    buffer.setData(content);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return safe;
    }
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    QByteArray format = reader.format().toLower();
    if (format == QByteArrayLiteral("jpeg")) {
        format = QByteArrayLiteral("jpg");
    }
    if (format.isEmpty()
        || !QRegularExpression(QStringLiteral("^[a-z0-9]+$"))
                .match(QString::fromLatin1(format)).hasMatch()) {
        return safe;
    }
    const int maximum_base_length = kMaximumAttachmentFileNameLength
        - format.size() - 1;
    return QStringLiteral("%1.%2")
        .arg(safe.left(maximum_base_length), QString::fromLatin1(format));
} // suggestedImageFileName：按图片真实格式为无扩展名的安全建议名称补充后缀

QString friendlyFileSize(qint64 bytes) {
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 KiB").arg(bytes / 1024.0, 0, 'f', 1);
    }
    return QStringLiteral("%1 MiB").arg(bytes / 1024.0 / 1024.0, 0, 'f', 1);
} // friendlyFileSize：把非负文件字节数格式化为易读单位

bool saveAttachmentAtomically(const QString& path,
                              const QByteArray& content,
                              QString* errorMessage) {
    if (path.isEmpty()) {
        return Fail(QStringLiteral("保存路径无效"), errorMessage);
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return Fail(QStringLiteral("无法打开保存位置：%1").arg(file.errorString()),
                    errorMessage);
    }
    if (file.write(content) != content.size()) {
        file.cancelWriting();
        return Fail(QStringLiteral("附件写入不完整：%1").arg(file.errorString()),
                    errorMessage);
    }
    if (!file.commit()) {
        return Fail(QStringLiteral("附件原子提交失败：%1").arg(file.errorString()),
                    errorMessage);
    }
    return true;
} // saveAttachmentAtomically：完整写入临时文件后原子替换用户确认的目标

} // namespace im::qt
