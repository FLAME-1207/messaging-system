#include "im/qt/profile_controller.h"
#include "im/qt/profile_edit_dialog.h"
#include "im/qt/profile_service.h"

#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>

#include <utility>

namespace {

class ImmediateProfileService final : public im::qt::ProfileService {
public:
    ImmediateProfileService() {
        _profile.userId = QStringLiteral("user-7");
        _profile.nickname = QStringLiteral("alice_7");
        _profile.description = QStringLiteral("旧签名");
        _profile.phone = QStringLiteral("13800138000");
    } // ImmediateProfileService：初始化可同步修改和读取的对话框测试资料

    void fetchCurrentProfile(QString,
                             im::qt::ProfileCallback callback) override {
        callback({{}, _profile});
    } // fetchCurrentProfile：同步返回最近一次成功修改后的权威资料

    void requestProfilePhoneCode(
        QString phone, im::qt::PhoneCodeCallback callback) override {
        _last_phone = std::move(phone);
        callback({{}, QStringLiteral("dialog-code-id")});
    } // requestProfilePhoneCode：同步签发不含明文的测试验证码凭证 ID

    void setNickname(QString,
                     QString nickname,
                     im::qt::ProfileMutationCallback callback) override {
        _profile.nickname = std::move(nickname);
        callback({});
    } // setNickname：同步保存昵称并返回成功

    void setDescription(QString,
                        QString description,
                        im::qt::ProfileMutationCallback callback) override {
        _profile.description = std::move(description);
        _last_description = _profile.description;
        callback({});
    } // setDescription：同步保存包括空值在内的签名并返回成功

    void setAvatar(QString,
                   QByteArray avatar,
                   im::qt::ProfileMutationCallback callback) override {
        _profile.avatar = std::move(avatar);
        _last_avatar = _profile.avatar;
        callback({});
    } // setAvatar：同步保存对话框提交的原始头像字节

    void setPhone(QString,
                  QString phone,
                  QString verifyCodeId,
                  QString verifyCode,
                  im::qt::ProfileMutationCallback callback) override {
        _profile.phone = phone;
        _last_phone = std::move(phone);
        _last_code_id = std::move(verifyCodeId);
        _last_code = std::move(verifyCode);
        callback({});
    } // setPhone：同步保存手机号和换绑凭证字段并返回成功

    [[nodiscard]] const QString& lastDescription() const {
        return _last_description;
    } // lastDescription：返回对话框最近提交的签名

    [[nodiscard]] const QByteArray& lastAvatar() const {
        return _last_avatar;
    } // lastAvatar：返回对话框最近提交的原始头像字节

    [[nodiscard]] const QString& lastPhone() const {
        return _last_phone;
    } // lastPhone：返回验证码或换绑最近使用的手机号

    [[nodiscard]] const QString& lastCodeId() const {
        return _last_code_id;
    } // lastCodeId：返回手机号换绑提交的非敏感凭证 ID

private:
    im::qt::UserProfile _profile;
    QString _last_description;
    QByteArray _last_avatar;
    QString _last_phone;
    QString _last_code_id;
    QString _last_code;
};

class ProfileEditDialogTest final : public QObject {
    Q_OBJECT

private slots:
    void createsFieldsAndAllowsClearingDescription();
    void hidesPreviousFeedbackWhenDialogReopens();
    void validatesAndUploadsDecodableAvatarFile();
    void bindsPhoneCodeAndSubmitsRebind();
};

void ProfileEditDialogTest::createsFieldsAndAllowsClearingDescription() {
    ImmediateProfileService service;
    im::qt::ProfileController controller(&service);
    controller.load(QStringLiteral("session-7"));
    im::qt::ProfileEditDialog dialog(&controller);
    dialog.show();

    auto* nickname = dialog.findChild<QLineEdit*>(
        QStringLiteral("profileNicknameEdit"));
    auto* description = dialog.findChild<QTextEdit*>(
        QStringLiteral("profileDescriptionEdit"));
    auto* saveDescription = dialog.findChild<QPushButton*>(
        QStringLiteral("profileDescriptionButton"));
    QVERIFY(nickname && description && saveDescription);
    QCOMPARE(nickname->text(), QStringLiteral("alice_7"));
    QCOMPARE(description->toPlainText(), QStringLiteral("旧签名"));

    description->clear();
    QTest::mouseClick(saveDescription, Qt::LeftButton);
    QCOMPARE(service.lastDescription(), QString{});
    QCOMPARE(controller.profile().description, QString{});
} // createsFieldsAndAllowsClearingDescription：验证单对话框展示当前资料且 2A 空签名可提交

void ProfileEditDialogTest::hidesPreviousFeedbackWhenDialogReopens() {
    ImmediateProfileService service;
    im::qt::ProfileController controller(&service);
    controller.load(QStringLiteral("session-7"));

    {
        im::qt::ProfileEditDialog firstDialog(&controller);
        auto* nickname = firstDialog.findChild<QLineEdit*>(
            QStringLiteral("profileNicknameEdit"));
        auto* saveNickname = firstDialog.findChild<QPushButton*>(
            QStringLiteral("profileNicknameButton"));
        auto* nicknameStatus = firstDialog.findChild<QLabel*>(
            QStringLiteral("profileNicknameStatus"));
        QVERIFY(nickname && saveNickname && nicknameStatus);
        nickname->setText(QStringLiteral("alice_new"));
        QTest::mouseClick(saveNickname, Qt::LeftButton);
        QCOMPARE(nicknameStatus->text(), QStringLiteral("修改成功，资料已刷新"));
    }

    im::qt::ProfileEditDialog reopenedDialog(&controller);
    auto* nicknameStatus = reopenedDialog.findChild<QLabel*>(
        QStringLiteral("profileNicknameStatus"));
    auto* descriptionStatus = reopenedDialog.findChild<QLabel*>(
        QStringLiteral("profileDescriptionStatus"));
    auto* phoneStatus = reopenedDialog.findChild<QLabel*>(
        QStringLiteral("profilePhoneStatus"));
    QVERIFY(nicknameStatus && descriptionStatus && phoneStatus);
    QVERIFY(nicknameStatus->text().isEmpty());
    QVERIFY(descriptionStatus->text().isEmpty());
    QVERIFY(phoneStatus->text().isEmpty());
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice_new"));
} // hidesPreviousFeedbackWhenDialogReopens：验证重新打开对话框不展示旧结果且保留已修改资料

void ProfileEditDialogTest::validatesAndUploadsDecodableAvatarFile() {
    ImmediateProfileService service;
    im::qt::ProfileController controller(&service);
    controller.load(QStringLiteral("session-7"));
    im::qt::ProfileEditDialog dialog(&controller);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    QVERIFY(!dialog.loadAvatarFile(
        directory.filePath(QStringLiteral("missing.png"))));
    const QString path = directory.filePath(QStringLiteral("avatar.png"));
    QImage image(4, 4, QImage::Format_ARGB32);
    image.fill(Qt::blue);
    QVERIFY(image.save(path, "PNG"));
    QVERIFY(dialog.loadAvatarFile(path));
    auto* upload = dialog.findChild<QPushButton*>(
        QStringLiteral("profileAvatarUploadButton"));
    QVERIFY(upload && upload->isEnabled());

    QTest::mouseClick(upload, Qt::LeftButton);
    QVERIFY(!service.lastAvatar().isEmpty());
    QImage roundTrip;
    QVERIFY(roundTrip.loadFromData(service.lastAvatar()));
    QVERIFY(dialog.loadAvatarFile(path));
    QVERIFY(upload->isEnabled());
} // validatesAndUploadsDecodableAvatarFile：验证缺失文件失败且可解码图片原样进入上传链路

void ProfileEditDialogTest::bindsPhoneCodeAndSubmitsRebind() {
    ImmediateProfileService service;
    im::qt::ProfileController controller(&service);
    controller.load(QStringLiteral("session-7"));
    im::qt::ProfileEditDialog dialog(&controller);
    dialog.show();

    auto* phone = dialog.findChild<QLineEdit*>(QStringLiteral("profilePhoneEdit"));
    auto* code = dialog.findChild<QLineEdit*>(
        QStringLiteral("profileVerifyCodeEdit"));
    auto* requestCode = dialog.findChild<QPushButton*>(
        QStringLiteral("profilePhoneCodeButton"));
    auto* submit = dialog.findChild<QPushButton*>(
        QStringLiteral("profilePhoneButton"));
    QVERIFY(phone && code && requestCode && submit);

    phone->setText(QStringLiteral("13900139000"));
    QTest::mouseClick(requestCode, Qt::LeftButton);
    QCOMPARE(requestCode->text(), QStringLiteral("60 秒"));
    QVERIFY(!requestCode->isEnabled());
    code->setText(QStringLiteral("4827"));
    QTest::mouseClick(submit, Qt::LeftButton);

    QCOMPARE(service.lastPhone(), QStringLiteral("13900139000"));
    QCOMPARE(service.lastCodeId(), QStringLiteral("dialog-code-id"));
    QCOMPARE(controller.profile().phone, QStringLiteral("13900139000"));
    QVERIFY(code->text().isEmpty());
} // bindsPhoneCodeAndSubmitsRebind：验证手机号凭证绑定、冷却显示和成功换绑清理

} // namespace

QTEST_MAIN(ProfileEditDialogTest)

#include "profile_edit_dialog_test.moc"
