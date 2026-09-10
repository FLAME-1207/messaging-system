#include "im/qt/friend_controller.h"

#include <QPointer>
#include <QTimer>

#include <utility>

namespace im::qt {

FriendController::FriendController(FriendService* service, QObject* parent)
    : QObject(parent),
      _service(service),
      _search_timer(new QTimer(this)) {
    _search_timer->setSingleShot(true);
    _search_timer->setInterval(300);
    connect(_search_timer, &QTimer::timeout, this, [this]() {
        dispatchSearch(_search_generation, _search_text);
    });
} // FriendController：保存好友服务并建立三百毫秒搜索防抖计时器

FriendController::ListState FriendController::listState() const {
    return _list_state;
} // listState：返回好友列表当前状态

const QString& FriendController::listMessage() const {
    return _list_message;
} // listMessage：返回好友列表状态提示

const QList<FriendUser>& FriendController::friends() const {
    return _friends;
} // friends：返回当前账号的权威好友快照

FriendController::SearchState FriendController::searchState() const {
    return _search_state;
} // searchState：返回当前搜索状态

const QString& FriendController::searchMessage() const {
    return _search_message;
} // searchMessage：返回搜索空态、进度或错误提示

const QString& FriendController::searchText() const {
    return _search_text;
} // searchText：返回去除首尾空白后的当前关键词

const QList<FriendUser>& FriendController::searchResults() const {
    return _search_results;
} // searchResults：返回只属于最新关键词的候选用户列表

FriendController::ApplicationState FriendController::applicationState(
    const QString& userId) const {
    return _applications.value(userId).state;
} // applicationState：返回指定候选用户的申请提交状态

QString FriendController::applicationMessage(const QString& userId) const {
    return _applications.value(userId).message;
} // applicationMessage：返回指定候选用户的申请反馈

bool FriendController::isFriend(const QString& userId) const {
    for (const auto& user : _friends) {
        if (user.userId == userId) {
            return true;
        }
    }
    return false;
} // isFriend：按稳定用户 ID 判断目标是否已在好友列表

void FriendController::start(const QString& sessionId) {
    if (sessionId.isEmpty()) {
        clear();
        _list_state = ListState::Failed;
        _list_message = QStringLiteral("登录状态无效，无法加载好友");
        emit friendsChanged();
        return;
    }
    if (_session_id == sessionId && _list_state != ListState::Idle) {
        return;
    }
    clear();
    _session_id = sessionId;
    loadFriends();
} // start：切换到有效 Session 并开始首次好友列表加载

void FriendController::retryFriends() {
    if (_session_id.isEmpty() || _list_state == ListState::Loading) {
        return;
    }
    loadFriends();
} // retryFriends：保留当前 Session 并重试好友列表请求

void FriendController::clear() {
    ++_account_generation;
    ++_list_generation;
    ++_search_generation;
    _search_timer->stop();
    _session_id.clear();
    _list_state = ListState::Idle;
    _list_message.clear();
    _friends.clear();
    _search_state = SearchState::Idle;
    _search_message = QStringLiteral("输入手机号、用户 ID 或昵称搜索");
    _search_text.clear();
    _search_results.clear();
    _applications.clear();
    emit friendsChanged();
    emit searchChanged();
} // clear：作废全部回调并清除跨账号好友、搜索和申请状态

void FriendController::clearSearch() {
    ++_search_generation;
    _search_timer->stop();
    _search_state = SearchState::Idle;
    _search_message = QStringLiteral("输入手机号、用户 ID 或昵称搜索");
    _search_text.clear();
    _search_results.clear();
    emit searchChanged();
} // clearSearch：作废旧搜索并恢复对话框初始状态

void FriendController::setSearchText(const QString& text) {
    const QString normalized = text.trimmed();
    if (normalized == _search_text
        && _search_state != SearchState::Failed) {
        return;
    }
    ++_search_generation;
    _search_timer->stop();
    _search_text = normalized;
    _search_results.clear();
    if (_search_text.isEmpty()) {
        _search_state = SearchState::Idle;
        _search_message = QStringLiteral("输入手机号、用户 ID 或昵称搜索");
    } else if (_session_id.isEmpty()) {
        _search_state = SearchState::Failed;
        _search_message = QStringLiteral("登录状态无效，无法搜索用户");
    } else {
        _search_state = SearchState::Debouncing;
        _search_message = QStringLiteral("准备搜索…");
        _search_timer->start();
    }
    emit searchChanged();
} // setSearchText：规范化关键词并重启防抖或展示明确空态

void FriendController::searchNow() {
    _search_timer->stop();
    if (_search_text.isEmpty() || _session_id.isEmpty()) {
        return;
    }
    const quint64 generation = ++_search_generation;
    dispatchSearch(generation, _search_text);
} // searchNow：作废旧请求并立即搜索当前非空关键词

bool FriendController::sendApplication(const QString& userId) {
    const auto state = applicationState(userId);
    if (_service == nullptr || _session_id.isEmpty()
        || userId.isEmpty() || isFriend(userId)
        || !isSearchCandidate(userId)
        || state == ApplicationState::Submitting
        || state == ApplicationState::Succeeded) {
        return false;
    }
    _applications[userId] = {
        ApplicationState::Submitting, QStringLiteral("正在发送好友申请…")};
    emit applicationStateChanged(userId);
    const quint64 account_generation = _account_generation;
    QPointer<FriendController> self(this);
    _service->sendFriendApplication(
        _session_id, userId,
        [self, account_generation, userId](FriendMutationResult result) mutable {
            if (self != nullptr) {
                self->completeApplication(account_generation, userId,
                                          std::move(result));
            }
        });
    return true;
} // sendApplication：仅为当前候选用户提交一次申请并等待服务器确认

void FriendController::loadFriends() {
    if (_service == nullptr) {
        _list_state = ListState::Failed;
        _list_message = QStringLiteral("好友服务尚未接入");
        emit friendsChanged();
        return;
    }
    const quint64 generation = ++_list_generation;
    _list_state = ListState::Loading;
    _list_message = QStringLiteral("正在加载好友…");
    emit friendsChanged();
    QPointer<FriendController> self(this);
    _service->fetchFriends(
        _session_id,
        [self, generation](FriendListResult result) mutable {
            if (self != nullptr) {
                self->completeFriends(generation, std::move(result));
            }
        });
} // loadFriends：发起带代际保护的好友列表请求

void FriendController::dispatchSearch(quint64 generation, QString key) {
    if (_service == nullptr || generation != _search_generation
        || key.isEmpty() || key != _search_text) {
        return;
    }
    _search_state = SearchState::Loading;
    _search_message = QStringLiteral("正在搜索…");
    _search_results.clear();
    emit searchChanged();
    QPointer<FriendController> self(this);
    const QString callback_key = key;
    _service->searchUsers(
        _session_id, key,
        [self, generation, callback_key](
            FriendListResult result) mutable {
            if (self != nullptr) {
                self->completeSearch(generation, callback_key,
                                     std::move(result));
            }
        });
} // dispatchSearch：发送当前代际搜索并清除不再匹配的旧结果

void FriendController::completeFriends(quint64 generation,
                                       FriendListResult result) {
    if (generation != _list_generation || _session_id.isEmpty()) {
        return;
    }
    if (!result.isOk()) {
        _list_state = ListState::Failed;
        _list_message = result.error.message.isEmpty()
            ? QStringLiteral("好友列表加载失败") : result.error.message;
    } else {
        _friends = std::move(result.users);
        _list_state = ListState::Ready;
        _list_message = _friends.isEmpty()
            ? QStringLiteral("还没有好友，可以先搜索并发送申请")
            : QStringLiteral("共 %1 位好友").arg(_friends.size());
    }
    emit friendsChanged();
} // completeFriends：仅接纳当前 Session 的列表结果并区分空态与失败

void FriendController::completeSearch(quint64 generation,
                                      QString key,
                                      FriendListResult result) {
    if (generation != _search_generation || key != _search_text
        || _session_id.isEmpty()) {
        return;
    }
    if (!result.isOk()) {
        _search_state = SearchState::Failed;
        _search_message = result.error.message.isEmpty()
            ? QStringLiteral("用户搜索失败") : result.error.message;
        _search_results.clear();
    } else {
        _search_state = SearchState::Ready;
        _search_results = std::move(result.users);
        _search_message = _search_results.isEmpty()
            ? QStringLiteral("未找到符合条件的用户")
            : QStringLiteral("找到 %1 位用户，点击查看详情")
                  .arg(_search_results.size());
    }
    emit searchChanged();
} // completeSearch：只应用最新关键词响应并区分成功空结果与故障

void FriendController::completeApplication(
    quint64 accountGeneration,
    QString userId,
    FriendMutationResult result) {
    if (accountGeneration != _account_generation || _session_id.isEmpty()
        || applicationState(userId) != ApplicationState::Submitting) {
        return;
    }
    if (result.isOk()) {
        _applications[userId] = {
            ApplicationState::Succeeded, QStringLiteral("好友申请已发送")};
    } else {
        _applications[userId] = {
            ApplicationState::Failed,
            result.error.message.isEmpty()
                ? QStringLiteral("好友申请发送失败") : result.error.message};
    }
    emit applicationStateChanged(userId);
} // completeApplication：按账号代际应用服务器确认并保留失败重试能力

bool FriendController::isSearchCandidate(const QString& userId) const {
    for (const auto& user : _search_results) {
        if (user.userId == userId) {
            return true;
        }
    }
    return false;
} // isSearchCandidate：限制申请目标必须来自当前成功搜索结果

} // namespace im::qt
