#include "im/qt/friend_controller.h"
#include "im/qt/audio_device_service.h"
#include "im/qt/message_controller.h"
#include "im/qt/message_history_controller.h"
#include "im/qt/message_item_delegate.h"
#include "im/qt/message_list_model.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_page.h"
#include "im/qt/voice_controller.h"
#include "im/qt/voice_policy.h"

#include <QApplication>
#include <QImage>
#include <QDialog>
#include <QFile>
#include <QListView>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QScopeGuard>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QTextEdit>

#include <utility>

namespace {

class SessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString, im::qt::SessionListCallback callback) override {
        _callback = std::move(callback);
    } // fetchSessions：保留界面测试会话快照回调
    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：文字界面测试不创建群聊
    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：文字界面测试不完成成员查询
    im::qt::SessionListCallback _callback;
};

class MessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString, int,
                     im::qt::RecentMessagesCallback callback) override {
        _recent = std::move(callback);
    } // fetchRecent：保留界面测试最近消息回调
    void fetchHistory(QString, QString, qint64, qint64,
                      im::qt::MessageQueryCallback) override {
    } // fetchHistory：文字界面测试不执行历史查询
    void searchMessages(QString, QString, QString,
                        im::qt::MessageQueryCallback) override {
    } // searchMessages：文字界面测试不执行关键词搜索
    void sendText(QString, QString, QString text,
                  im::qt::SendTextCallback callback) override {
        _sent = std::move(text);
        _send = std::move(callback);
    } // sendText：记录界面提交正文并保留回调
    void sendImage(QString, QString, QByteArray content,
                   im::qt::SendTextCallback callback) override {
        _attachment = std::move(content);
        _send = std::move(callback);
    } // sendImage：记录界面提交图片并保留回调
    void sendFile(QString, QString, QString fileName, QByteArray content,
                  im::qt::SendTextCallback callback) override {
        _file_name = std::move(fileName);
        _attachment = std::move(content);
        _send = std::move(callback);
    } // sendFile：记录界面提交文件并保留回调
    void sendSpeech(QString, QString, QByteArray content,
                    im::qt::SendTextCallback callback) override {
        _attachment = std::move(content);
        _send = std::move(callback);
    } // sendSpeech：记录界面提交语音并保留回调
    im::qt::RecentMessagesCallback _recent;
    im::qt::SendTextCallback _send;
    QString _sent;
    QString _file_name;
    QByteArray _attachment;
};

class NullFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：文字界面测试不加载好友
    void searchUsers(QString, QString, im::qt::FriendListCallback) override {
    } // searchUsers：文字界面测试不搜索用户
    void sendFriendApplication(QString, QString,
                               im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：文字界面测试不申请好友
    void fetchPendingApplications(QString,
        im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：文字界面测试不加载申请
    void processFriendApplication(QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：文字界面测试不处理申请
    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：文字界面测试不删除好友
};

class NullProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString, im::qt::ProfileCallback) override {
    } // fetchCurrentProfile：文字界面测试不加载资料
    void requestProfilePhoneCode(QString, im::qt::PhoneCodeCallback) override {
    } // requestProfilePhoneCode：文字界面测试不申请验证码
    void setNickname(QString, QString, im::qt::ProfileMutationCallback) override {
    } // setNickname：文字界面测试不修改昵称
    void setDescription(QString, QString,
                        im::qt::ProfileMutationCallback) override {
    } // setDescription：文字界面测试不修改签名
    void setAvatar(QString, QByteArray,
                   im::qt::ProfileMutationCallback) override {
    } // setAvatar：文字界面测试不修改头像
    void setPhone(QString, QString, QString, QString,
                  im::qt::ProfileMutationCallback) override {
    } // setPhone：文字界面测试不修改手机号
};

class AudioService final : public im::qt::AudioDeviceService {
public:
    bool startRecording(QString*) override {
        _recording = true;
        return true;
    } // startRecording：模拟界面点击后进入录音状态
    im::qt::AudioCaptureResult stopRecording() override {
        _recording = false;
        return {_content, {}};
    } // stopRecording：向界面交付合法固定 PCM 草稿
    void cancelRecording() override {
        _recording = false;
    } // cancelRecording：模拟界面取消录音
    bool play(QByteArray content, QString*) override {
        _played = std::move(content);
        return true;
    } // play：记录界面试听或气泡播放正文
    void stopPlayback() override {
    } // stopPlayback：界面测试无需控制真实扬声器

    QByteArray _content = QByteArray(im::qt::kMinimumVoiceBytes, '\0');
    QByteArray _played;
    bool _recording = false;
};

class SpeechService final : public im::qt::SpeechService {
public:
    void recognize(QString, QByteArray,
                   im::qt::SpeechRecognitionCallback callback) override {
        _callback = std::move(callback);
    } // recognize：保留界面右键识别的可控回调

    im::qt::SpeechRecognitionCallback _callback;
};

class MessageUiTest final : public QObject {
    Q_OBJECT

private slots:
    void exposesChatWorkspaceAndSubmitsWithEnter();
    void recordsPreviewsAndSubmitsVoiceDraft();
    void rendersContrastingBubblesUnderDarkPalette();
    void rendersFileCardAndImagePlaceholderWithLightText();
    void rendersVoiceCardWithLightText();
};

void MessageUiTest::exposesChatWorkspaceAndSubmitsWithEnter() {
    SessionService session_service;
    MessageService message_service;
    NullFriendService friend_service;
    NullProfileService profile_service;
    im::qt::SessionController sessions(&session_service);
    im::qt::MessageController messages(&message_service, &sessions, {0});
    im::qt::MessageHistoryController history(&message_service);
    im::qt::FriendController friends(&friend_service);
    im::qt::ProfileController profile(&profile_service);
    sessions.start(QStringLiteral("account"));
    im::qt::SessionListResult list;
    im::qt::ChatSessionSummary chat;
    chat.sessionId = QStringLiteral("chat");
    chat.name = QStringLiteral("Alice");
    list.sessions.push_back(chat);
    session_service._callback(std::move(list));
    messages.start(QStringLiteral("sid"));
    history.start(QStringLiteral("sid"));
    messages.setCurrentUserId(QStringLiteral("self"));
    im::qt::SessionPage page(
        &sessions, &friends, &profile, &messages, &history);
    page.show();
    QCoreApplication::processEvents();

    auto* view = page.findChild<QListView*>(QStringLiteral("messageList"));
    auto* editor = page.findChild<QTextEdit*>(QStringLiteral("messageComposer"));
    auto* send = page.findChild<QPushButton*>(QStringLiteral("messageSendButton"));
    auto* history_button = page.findChild<QPushButton*>(
        QStringLiteral("messageHistoryEntryButton"));
    auto* image_button = page.findChild<QPushButton*>(
        QStringLiteral("messageImageButton"));
    auto* file_button = page.findChild<QPushButton*>(
        QStringLiteral("messageFileButton"));
    QVERIFY(view != nullptr);
    QVERIFY(editor != nullptr);
    QVERIFY(send != nullptr);
    QVERIFY(history_button != nullptr);
    QVERIFY(image_button != nullptr);
    QVERIFY(file_button != nullptr);
    QVERIFY(history_button->isEnabled());
    QVERIFY(image_button->isEnabled());
    QVERIFY(file_button->isEnabled());
    QVERIFY(qobject_cast<im::qt::MessageListModel*>(view->model()) != nullptr);
    im::qt::RecentMessagesResult recent;
    message_service._recent(std::move(recent));
    editor->setFocus();
    editor->setPlainText(QStringLiteral("你好"));
    QTest::keyClick(editor, Qt::Key_Return);
    QCOMPARE(message_service._sent, QStringLiteral("你好"));
    QVERIFY(!send->isEnabled());
    QVERIFY(!image_button->isEnabled());
    QVERIFY(!file_button->isEnabled());
    QTest::mouseClick(history_button, Qt::LeftButton);
    auto* history_dialog = page.findChild<QDialog*>(
        QStringLiteral("messageHistoryDialog"));
    QVERIFY(history_dialog != nullptr);
    QVERIFY(history_dialog->isVisible());
    QVERIFY(!history_dialog->isModal());
    history_dialog->close();
} // exposesChatWorkspaceAndSubmitsWithEnter：验证聊天控件、消息模型和 Enter 串行发送

void MessageUiTest::recordsPreviewsAndSubmitsVoiceDraft() {
    const QPalette original_palette = QApplication::palette();
    const QString original_style_sheet = qApp->styleSheet();
    const auto restore_appearance = qScopeGuard(
        [original_palette, original_style_sheet]() {
            qApp->setStyleSheet(original_style_sheet);
            QApplication::setPalette(original_palette);
        });
    QPalette dark_palette = original_palette;
    dark_palette.setColor(QPalette::ButtonText, Qt::white);
    dark_palette.setColor(QPalette::WindowText, Qt::white);
    QApplication::setPalette(dark_palette);
    QFile style_file(QStringLiteral(":/styles/app.qss"));
    QVERIFY(style_file.open(QIODevice::ReadOnly));
    qApp->setStyleSheet(QString::fromUtf8(style_file.readAll()));

    SessionService session_service;
    MessageService message_service;
    NullFriendService friend_service;
    NullProfileService profile_service;
    AudioService audio_service;
    SpeechService speech_service;
    im::qt::SessionController sessions(&session_service);
    im::qt::MessageController messages(&message_service, &sessions, {0});
    im::qt::MessageHistoryController history(&message_service);
    im::qt::FriendController friends(&friend_service);
    im::qt::ProfileController profile(&profile_service);
    im::qt::VoiceController voice(&audio_service, &speech_service);
    sessions.start(QStringLiteral("account"));
    im::qt::SessionListResult list;
    im::qt::ChatSessionSummary chat;
    chat.sessionId = QStringLiteral("chat");
    chat.name = QStringLiteral("Alice");
    list.sessions.push_back(chat);
    session_service._callback(std::move(list));
    messages.start(QStringLiteral("sid"));
    history.start(QStringLiteral("sid"));
    voice.start(QStringLiteral("sid"));
    messages.setCurrentUserId(QStringLiteral("self"));
    im::qt::SessionPage page(&sessions, &friends, &profile, &messages,
                             &history, nullptr, &voice);
    page.show();
    QCoreApplication::processEvents();

    auto* record = page.findChild<QPushButton*>(
        QStringLiteral("messageVoiceButton"));
    auto* panel = page.findChild<QWidget*>(QStringLiteral("voiceDraftPanel"));
    auto* preview = page.findChild<QPushButton*>(
        QStringLiteral("voicePreviewButton"));
    auto* send = page.findChild<QPushButton*>(QStringLiteral("voiceSendButton"));
    auto* cancel = page.findChild<QPushButton*>(
        QStringLiteral("voiceCancelButton"));
    QVERIFY(record != nullptr);
    QVERIFY(panel != nullptr);
    QVERIFY(preview != nullptr);
    QVERIFY(send != nullptr);
    QVERIFY(cancel != nullptr);
    QVERIFY(record->isEnabled());

    audio_service._content.clear();
    QTest::mouseClick(record, Qt::LeftButton);
    QTest::mouseClick(record, Qt::LeftButton);
    QCOMPARE(voice.draftState(), im::qt::VoiceController::DraftState::Failed);
    QVERIFY(panel->isVisible());
    QCOMPARE(cancel->text(), QStringLiteral("清除提示"));
    QVERIFY(record->isVisible());
    QTest::mouseClick(cancel, Qt::LeftButton);
    QCOMPARE(voice.draftState(), im::qt::VoiceController::DraftState::Idle);
    QVERIFY(!panel->isVisible());

    audio_service._content = QByteArray(im::qt::kMinimumVoiceBytes, '\0');
    QTest::mouseClick(record, Qt::LeftButton);
    QVERIFY(audio_service._recording);
    QCOMPARE(record->text(), QStringLiteral("停止并生成草稿"));
    QVERIFY(record->property("recording").toBool());
    QVERIFY(panel->isVisible());
    QTest::mouseMove(record);
    QCoreApplication::processEvents();
    QVERIFY(record->isVisible());
    QCOMPARE(record->text(), QStringLiteral("停止并生成草稿"));
    QTest::mouseClick(record, Qt::LeftButton);
    QVERIFY(panel->isVisible());
    QVERIFY(preview->isVisible());
    QVERIFY(send->isEnabled());
    QTest::mouseClick(preview, Qt::LeftButton);
    QCOMPARE(audio_service._played, audio_service._content);
    QTest::mouseClick(send, Qt::LeftButton);
    QCOMPARE(message_service._attachment, audio_service._content);
    QCOMPARE(voice.draftState(), im::qt::VoiceController::DraftState::Ready);
    message_service._send(im::qt::SendTextResult{});
    QCOMPARE(voice.draftState(), im::qt::VoiceController::DraftState::Idle);
    QVERIFY(!panel->isVisible());
} // recordsPreviewsAndSubmitsVoiceDraft：验证录音按钮、草稿试听确认与 HTTP 接受后清理界面闭环

void MessageUiTest::rendersContrastingBubblesUnderDarkPalette() {
    const QPalette original_palette = QApplication::palette();
    QPalette dark_palette = original_palette;
    dark_palette.setColor(QPalette::Text, Qt::white);
    dark_palette.setColor(QPalette::WindowText, Qt::white);
    QApplication::setPalette(dark_palette);

    im::qt::ChatMessage message;
    message.messageId = QStringLiteral("message");
    message.sessionId = QStringLiteral("chat");
    message.timestamp = 1;
    message.senderId = QStringLiteral("sender");
    message.senderName = QStringLiteral("Alice");
    message.text = QStringLiteral("MMMMMMMM");
    im::qt::MessageListModel model;
    im::qt::MessageItemDelegate delegate;
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, 420, 90);
    option.font = QApplication::font();

    for (const bool own : {false, true}) {
        model.setMessages({message}, own ? QStringLiteral("sender")
                                         : QStringLiteral("self"));
        QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(QStringLiteral("#202020")));
        QPainter painter(&image);
        delegate.paint(&painter, option, model.index(0, 0));
        painter.end();

        const QColor expected_bubble(
            own ? QStringLiteral("#32c69a") : QStringLiteral("#373737"));
        int bubble_left = -1;
        int bubble_right = -1;
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, 62) == expected_bubble) {
                if (bubble_left < 0) {
                    bubble_left = x;
                }
                bubble_right = x;
            }
        }
        QVERIFY(bubble_left >= 0);
        QVERIFY(bubble_right - bubble_left < 250);
        QVERIFY(bubble_right - bubble_left >= 90);

        int readable_pixel_count = 0;
        for (int y = 32; y < 58; ++y) {
            for (int x = bubble_left + 10; x < bubble_right - 10; ++x) {
                const QColor color = image.pixelColor(x, y);
                if (own ? (color.red() < 55 && color.green() < 55
                           && color.blue() < 55)
                        : (color.red() > 210 && color.green() > 210
                           && color.blue() > 210)) {
                    ++readable_pixel_count;
                }
            }
        }
        QVERIFY2(readable_pixel_count > 12,
                 "both bubble directions need readable foreground contrast");
    }

    QApplication::setPalette(original_palette);
} // rendersContrastingBubblesUnderDarkPalette：验证己方绿气泡与对方灰气泡各有足够正文对比

void MessageUiTest::rendersFileCardAndImagePlaceholderWithLightText() {
    im::qt::ChatMessage message;
    message.messageId = QStringLiteral("attachment");
    message.sessionId = QStringLiteral("chat");
    message.timestamp = 1;
    message.senderId = QStringLiteral("sender");
    message.senderName = QStringLiteral("Alice");
    im::qt::MessageListModel model;
    im::qt::MessageItemDelegate delegate;
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, 480, 120);
    option.font = QApplication::font();

    for (const auto kind : {im::qt::ChatMessageKind::File,
                            im::qt::ChatMessageKind::Image}) {
        message.kind = kind;
        message.fileName = kind == im::qt::ChatMessageKind::File
            ? QStringLiteral("report.txt") : QString{};
        message.fileSize = kind == im::qt::ChatMessageKind::File ? 42 : -1;
        message.hasAttachmentContent = false;
        model.setMessages({message}, QStringLiteral("self"));
        QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(QStringLiteral("#202020")));
        QPainter painter(&image);
        delegate.paint(&painter, option, model.index(0, 0));
        painter.end();

        int light_pixel_count = 0;
        for (int y = 30; y < 105; ++y) {
            for (int x = 20; x < 300; ++x) {
                const QColor color = image.pixelColor(x, y);
                if (color.red() > 210 && color.green() > 210
                    && color.blue() > 210) {
                    ++light_pixel_count;
                }
            }
        }
        QVERIFY2(light_pixel_count > 12,
                 "incoming attachment text must remain light and readable");
    }
} // rendersFileCardAndImagePlaceholderWithLightText：验证深灰附件气泡中的文件与图片提示可读

void MessageUiTest::rendersVoiceCardWithLightText() {
    im::qt::ChatMessage message;
    message.messageId = QStringLiteral("speech");
    message.sessionId = QStringLiteral("chat");
    message.timestamp = 1;
    message.senderId = QStringLiteral("sender");
    message.senderName = QStringLiteral("Alice");
    message.kind = im::qt::ChatMessageKind::Speech;
    message.hasAttachmentContent = true;
    message.attachmentContent = QByteArray(im::qt::kMinimumVoiceBytes, '\0');
    im::qt::MessageListModel model;
    im::qt::MessageItemDelegate delegate;
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, 480, 150);
    option.font = QApplication::font();
    model.setMessages({message}, QStringLiteral("self"));
    QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(QStringLiteral("#202020")));
    QPainter painter(&image);
    delegate.paint(&painter, option, model.index(0, 0));
    painter.end();

    int light_pixel_count = 0;
    for (int y = 30; y < 130; ++y) {
        for (int x = 20; x < 360; ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.red() > 210 && color.green() > 210
                && color.blue() > 210) {
                ++light_pixel_count;
            }
        }
    }
    QVERIFY2(light_pixel_count > 20,
             "incoming voice duration and action hints must stay readable");
} // rendersVoiceCardWithLightText：验证深灰语音气泡中的时长、播放与转写提示可读

} // namespace

QTEST_MAIN(MessageUiTest)

#include "message_ui_test.moc"
