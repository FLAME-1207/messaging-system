#include "im/qt/attachment_policy.h"
#include "im/qt/attachment_utils.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

namespace {

bool WriteBytes(const QString& path, const QByteArray& content) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly)
        && file.write(content) == content.size();
} // WriteBytes：为本地附件工具测试写入指定二进制样本

QByteArray PngBytes(int width = 2, int height = 2) {
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(Qt::green);
    QByteArray content;
    QBuffer buffer(&content);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return {};
    }
    return content;
} // PngBytes：在内存中生成可解码的 PNG 测试图片

class AttachmentUtilsTest final : public QObject {
    Q_OBJECT

private slots:
    void loadsAndScalesValidImage();
    void rejectsInvalidImageAndOversizedFile();
    void acceptsZeroByteFileAndSavesAtomically();
    void sanitizesSuggestedNamesAndFormatsSizes();
};

void AttachmentUtilsTest::loadsAndScalesValidImage() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("sample.png"));
    const QByteArray source = PngBytes(20, 10);
    QVERIFY(!source.isEmpty());
    QVERIFY(WriteBytes(path, source));
    im::qt::LocalAttachment attachment;
    QString error;

    QVERIFY(im::qt::loadImageAttachment(path, &attachment, &error));
    QCOMPARE(attachment.content, source);
    QCOMPARE(attachment.fileName, QStringLiteral("sample.png"));
    QCOMPARE(attachment.imageSize, QSize(20, 10));
    QImage preview;
    QVERIFY(im::qt::decodeImagePreview(
        source, QSize(8, 8), &preview, &error));
    QCOMPARE(preview.size(), QSize(8, 4));
} // loadsAndScalesValidImage：验证图片读取、尺寸预检和等比受限解码

void AttachmentUtilsTest::rejectsInvalidImageAndOversizedFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString invalid_path = directory.filePath(QStringLiteral("bad.png"));
    QVERIFY(WriteBytes(invalid_path, QByteArrayLiteral("not-an-image")));
    im::qt::LocalAttachment attachment;
    QString error;
    QVERIFY(!im::qt::loadImageAttachment(
        invalid_path, &attachment, &error));
    QVERIFY(error.contains(QStringLiteral("解码")));

    const QString large_path = directory.filePath(QStringLiteral("large.bin"));
    QFile large(large_path);
    QVERIFY(large.open(QIODevice::WriteOnly));
    QVERIFY(large.resize(im::qt::kMaximumFileBytes + 1));
    large.close();
    QVERIFY(!im::qt::loadFileAttachment(large_path, &attachment, &error));
    QVERIFY(error.contains(QStringLiteral("12")));
} // rejectsInvalidImageAndOversizedFile：验证坏图片及超过 12 MiB 的文件在读取前失败

void AttachmentUtilsTest::acceptsZeroByteFileAndSavesAtomically() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source_path = directory.filePath(QStringLiteral("empty.txt"));
    QVERIFY(WriteBytes(source_path, {}));
    im::qt::LocalAttachment attachment;
    QString error;

    QVERIFY(im::qt::loadFileAttachment(source_path, &attachment, &error));
    QCOMPARE(attachment.fileName, QStringLiteral("empty.txt"));
    QVERIFY(attachment.content.isEmpty());
    const QString target_path = directory.filePath(QStringLiteral("saved.txt"));
    QVERIFY(im::qt::saveAttachmentAtomically(
        target_path, QByteArrayLiteral("saved"), &error));
    QFile target(target_path);
    QVERIFY(target.open(QIODevice::ReadOnly));
    QCOMPARE(target.readAll(), QByteArrayLiteral("saved"));
} // acceptsZeroByteFileAndSavesAtomically：验证零字节输入合法且目标内容通过 QSaveFile 提交

void AttachmentUtilsTest::sanitizesSuggestedNamesAndFormatsSizes() {
    QCOMPARE(im::qt::safeSuggestedFileName(
                 QStringLiteral("../a:b?.txt"), QStringLiteral("fallback")),
             QStringLiteral("a_b_.txt"));
    QCOMPARE(im::qt::safeSuggestedFileName(
                 QStringLiteral(".."), QStringLiteral("fallback")),
             QStringLiteral("fallback"));
    QCOMPARE(im::qt::suggestedImageFileName(
                 QStringLiteral("image-message"), PngBytes()),
             QStringLiteral("image-message.png"));
    QCOMPARE(im::qt::suggestedImageFileName(
                 QStringLiteral("already.png"), PngBytes()),
             QStringLiteral("already.png"));
    QCOMPARE(im::qt::friendlyFileSize(0), QStringLiteral("0 B"));
    QCOMPARE(im::qt::friendlyFileSize(1536), QStringLiteral("1.5 KiB"));
} // sanitizesSuggestedNamesAndFormatsSizes：验证安全名称、图片后缀和展示大小

} // namespace

QTEST_MAIN(AttachmentUtilsTest)

#include "attachment_utils_test.moc"
