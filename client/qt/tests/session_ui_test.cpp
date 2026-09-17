#include "im/qt/chat_session_list_model.h"
#include "im/qt/create_group_dialog.h"
#include "im/qt/friend_controller.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_page.h"

#include <QApplication>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPalette>
#include <QPushButton>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QTextEdit>

namespace {

class NullSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString,
                       im::qt::SessionListCallback) override {
    } // fetchSessions：为纯界面测试保留不完成的会话请求

    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：为纯界面测试保留不完成的建群请求

    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：为纯界面测试保留不完成的成员请求
};

class NullFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：为建群界面测试保留好友请求
    void searchUsers(QString, QString, im::qt::FriendListCallback) override {
    } // searchUsers：建群界面测试不使用搜索
    void sendFriendApplication(QString, QString,
                               im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：建群界面测试不使用好友申请
    void fetchPendingApplications(
        QString, im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：建群界面测试不使用待处理申请
    void processFriendApplication(
        QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：建群界面测试不处理好友申请
    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：建群界面测试不删除好友
};

class NullProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString, im::qt::ProfileCallback) override {
    } // fetchCurrentProfile：为建群界面测试保留资料请求
    void requestProfilePhoneCode(QString, im::qt::PhoneCodeCallback) override {
    } // requestProfilePhoneCode：建群界面测试不请求验证码
    void setNickname(QString, QString,
                     im::qt::ProfileMutationCallback) override {
    } // setNickname：建群界面测试不修改昵称
    void setDescription(QString, QString,
                        im::qt::ProfileMutationCallback) override {
    } // setDescription：建群界面测试不修改签名
    void setAvatar(QString, QByteArray,
                   im::qt::ProfileMutationCallback) override {
    } // setAvatar：建群界面测试不修改头像
    void setPhone(QString, QString, QString, QString,
                  im::qt::ProfileMutationCallback) override {
    } // setPhone：建群界面测试不修改手机号
};

im::qt::ChatSessionSummary Chat(QString id, QString name) {
    im::qt::ChatSessionSummary session;
    session.sessionId = std::move(id);
    session.name = std::move(name);
    session.previewText = QStringLiteral("暂无消息");
    return session;
} // Chat：构造会话模型测试项

class SessionUiTest final : public QObject {
    Q_OBJECT

private slots:
    void modelFindsSessionsByStableId();
    void pageAndDialogExposeExpectedObjectTree();
    void searchKeepsStableSessionSelection();
    void groupFormLabelsRemainReadableWithDarkSystemPalette();
    void uncheckedGroupMemberIndicatorRemainsVisible();
    void clearsUnsentAccountDrafts();
};

void SessionUiTest::modelFindsSessionsByStableId() {
    im::qt::ChatSessionListModel model;
    model.setSessions({Chat(QStringLiteral("one"), QStringLiteral("会话一")),
                       Chat(QStringLiteral("two"), QStringLiteral("会话二"))});
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.rowForId(QStringLiteral("two")), 1);
    QCOMPARE(model.data(model.index(0), Qt::UserRole).toString(),
             QStringLiteral("one"));
    QCOMPARE(model.data(model.index(0), Qt::UserRole + 4).toString(),
             QStringLiteral("会话一"));
    QVERIFY(model.sessionAt(-1) == nullptr);
} // modelFindsSessionsByStableId：验证会话模型按稳定 ID 定位并安全处理越界

void SessionUiTest::pageAndDialogExposeExpectedObjectTree() {
    NullSessionService session_service;
    NullFriendService friend_service;
    NullProfileService profile_service;
    im::qt::SessionController session_controller(&session_service);
    im::qt::FriendController friend_controller(&friend_service);
    im::qt::ProfileController profile_controller(&profile_service);
    im::qt::SessionPage page(&session_controller, &friend_controller,
                             &profile_controller);
    QList<im::qt::FriendUser> friends;
    im::qt::FriendUser first;
    first.userId = QStringLiteral("f1");
    first.nickname = QStringLiteral("A");
    friends.push_back(first);
    im::qt::FriendUser second;
    second.userId = QStringLiteral("f2");
    second.nickname = QStringLiteral("B");
    friends.push_back(second);
    im::qt::CreateGroupDialog dialog(
        &session_controller, friends, QStringLiteral("self"));

    QVERIFY(page.findChild<QListView*>(QStringLiteral("chatSessionList")));
    QVERIFY(page.findChild<QLineEdit*>(QStringLiteral("sessionSearchEdit")));
    QVERIFY(page.findChild<QWidget*>(QStringLiteral("sessionListPane")));
    QVERIFY(page.findChild<QWidget*>(QStringLiteral("sessionDetail")));
    QVERIFY(page.findChild<QPushButton*>(
        QStringLiteral("createGroupEntryButton")));
    auto* refresh = page.findChild<QPushButton*>(
        QStringLiteral("sessionRetryButton"));
    QVERIFY(refresh != nullptr);
    QCOMPARE(refresh->text(), QStringLiteral("刷新会话"));
    auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("groupNameEdit"));
    auto* members = dialog.findChild<QListWidget*>(
        QStringLiteral("groupMemberList"));
    QVERIFY(name != nullptr);
    QVERIFY(members != nullptr);
    QCOMPARE(name->text(), QStringLiteral("新的群聊"));
    QCOMPARE(members->count(), 2);
} // pageAndDialogExposeExpectedObjectTree：验证 1A 双栏页与 2A 建群对话框的关键控件

void SessionUiTest::searchKeepsStableSessionSelection() {
    NullSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("test-session"));
    im::qt::SessionPage page(&controller, nullptr, nullptr);
    QVERIFY(controller.applySessionCreated(
        Chat(QStringLiteral("one"), QStringLiteral("会话一"))));
    QVERIFY(controller.applySessionCreated(
        Chat(QStringLiteral("two"), QStringLiteral("会话二"))));
    page.resize(1000, 680);
    page.show();
    QApplication::processEvents();

    auto* search = page.findChild<QLineEdit*>(
        QStringLiteral("sessionSearchEdit"));
    auto* view = page.findChild<QListView*>(
        QStringLiteral("chatSessionList"));
    QVERIFY(search != nullptr);
    QVERIFY(view != nullptr);
    QCOMPARE(view->model()->rowCount(), 2);
    search->setText(QStringLiteral("会话二"));
    QCOMPARE(view->model()->rowCount(), 1);
    const QModelIndex match = view->model()->index(0, 0);
    QCOMPARE(match.data(Qt::UserRole).toString(), QStringLiteral("two"));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                      view->visualRect(match).center());
    QCOMPARE(controller.selectedSessionId(), QStringLiteral("two"));

    search->setText(QStringLiteral("不存在"));
    QCOMPARE(view->model()->rowCount(), 0);
    QCOMPARE(controller.selectedSessionId(), QStringLiteral("two"));
    search->clear();
    QCOMPARE(view->model()->rowCount(), 2);
    QCOMPARE(view->currentIndex().data(Qt::UserRole).toString(),
             QStringLiteral("two"));
} // searchKeepsStableSessionSelection：验证会话本地筛选不会点击错行或清除已选聊天

void SessionUiTest::groupFormLabelsRemainReadableWithDarkSystemPalette() {
    const QPalette original_palette = QApplication::palette();
    const QString original_style_sheet = qApp->styleSheet();
    QPalette dark_palette = original_palette;
    dark_palette.setColor(QPalette::WindowText,
                          QColor(QStringLiteral("#f5f7fa")));
    QApplication::setPalette(dark_palette);

    QFile style_file(QStringLiteral(":/styles/app.qss"));
    QVERIFY(style_file.open(QIODevice::ReadOnly | QIODevice::Text));
    qApp->setStyleSheet(QString::fromUtf8(style_file.readAll()));

    NullSessionService service;
    im::qt::SessionController controller(&service);
    im::qt::CreateGroupDialog dialog(
        &controller, {}, QStringLiteral("self"));
    dialog.show();
    QCoreApplication::processEvents();

    const auto form_labels = dialog.findChildren<QLabel*>(
        QStringLiteral("groupFormLabel"));
    QCOMPARE(form_labels.size(), 2);
    for (const auto* label : form_labels) {
        QCOMPARE(label->palette().color(QPalette::WindowText),
                 QColor(QStringLiteral("#687487")));
    }

    qApp->setStyleSheet(original_style_sheet);
    QApplication::setPalette(original_palette);
} // groupFormLabelsRemainReadableWithDarkSystemPalette：验证深色系统调色板下建群字段提示仍与浅色背景保持对比

void SessionUiTest::uncheckedGroupMemberIndicatorRemainsVisible() {
    const QPalette original_palette = QApplication::palette();
    const QString original_style_sheet = qApp->styleSheet();
    QPalette low_contrast_palette = original_palette;
    const QColor list_background(QStringLiteral("#f8fafc"));
    low_contrast_palette.setColor(QPalette::Base, list_background);
    low_contrast_palette.setColor(QPalette::Button, list_background);
    low_contrast_palette.setColor(QPalette::Mid, list_background);
    low_contrast_palette.setColor(QPalette::Dark, list_background);
    low_contrast_palette.setColor(QPalette::Shadow, list_background);
    QApplication::setPalette(low_contrast_palette);

    QFile style_file(QStringLiteral(":/styles/app.qss"));
    QVERIFY(style_file.open(QIODevice::ReadOnly | QIODevice::Text));
    qApp->setStyleSheet(QString::fromUtf8(style_file.readAll()));

    NullSessionService service;
    im::qt::SessionController controller(&service);
    QList<im::qt::FriendUser> friends;
    im::qt::FriendUser first;
    first.userId = QStringLiteral("friend-1");
    first.nickname = QStringLiteral("Alice");
    friends.push_back(first);
    im::qt::CreateGroupDialog dialog(
        &controller, friends, QStringLiteral("self"));
    dialog.show();
    QCoreApplication::processEvents();

    auto* members = dialog.findChild<QListWidget*>(
        QStringLiteral("groupMemberList"));
    QVERIFY(members != nullptr);
    QCOMPARE(members->item(0)->checkState(), Qt::Unchecked);

    QStyleOptionViewItem option;
    option.initFrom(members);
    option.rect = members->visualItemRect(members->item(0));
    option.features |= QStyleOptionViewItem::HasCheckIndicator;
    option.checkState = Qt::Unchecked;
    const QRect indicator_rect = members->style()->subElementRect(
        QStyle::SE_ItemViewItemCheckIndicator, &option, members);
    QVERIFY(indicator_rect.isValid());
    const QImage indicator_image =
        members->viewport()->grab(indicator_rect).toImage();
    int contrasting_pixels = 0;
    for (int y = 0; y < indicator_image.height(); ++y) {
        for (int x = 0; x < indicator_image.width(); ++x) {
            const QColor pixel = indicator_image.pixelColor(x, y);
            if (pixel.alpha() > 0 && pixel.lightness() <= 160) {
                ++contrasting_pixels;
            }
        }
    }
    QVERIFY2(contrasting_pixels >= 24,
             "未勾选成员框必须具有与浅色列表背景清晰区分的深色描边");

    qApp->setStyleSheet(original_style_sheet);
    QApplication::setPalette(original_palette);
} // uncheckedGroupMemberIndicatorRemainsVisible：验证低对比系统调色板下建群未选框仍有清晰描边

void SessionUiTest::clearsUnsentAccountDrafts() {
    im::qt::SessionPage page(nullptr, nullptr, nullptr);
    auto* composer = page.findChild<QTextEdit*>(
        QStringLiteral("messageComposer"));
    QVERIFY(composer != nullptr);
    QVERIFY(!page.hasUnsavedWork());

    composer->setPlainText(QStringLiteral("未发送内容"));
    QVERIFY(page.hasUnsavedWork());
    page.clearAccountState();
    QVERIFY(!page.hasUnsavedWork());
    QVERIFY(composer->toPlainText().isEmpty());
} // clearsUnsentAccountDrafts：验证账号结束会清除未发送文字草稿且不会遗留退出确认条件

} // namespace

QTEST_MAIN(SessionUiTest)

#include "session_ui_test.moc"
