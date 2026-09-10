#include "im/qt/friend_controller.h"

#include <QPointer>
#include <QTimer>

#include <iterator>
#include <utility>

namespace im::qt {
namespace {

void ReplaceFriend(QList<FriendUser>* users, FriendUser user) {
    if (users == nullptr) {
        return;
    }
    for (auto& current : *users) {
        if (current.userId == user.userId) {
            current = std::move(user);
            return;
        }
    }
    users->push_back(std::move(user));
} // ReplaceFriend：按用户 ID 幂等替换或追加好友资料

void RemoveFriend(QList<FriendUser>* users, const QString& userId) {
    if (users == nullptr) {
        return;
    }
    users->removeIf([&userId](const FriendUser& user) {
        return user.userId == userId;
    });
} // RemoveFriend：按用户 ID 从本地好友列表删除全部重复项

void ReplacePending(QList<PendingFriendApplication>* applications,
                    PendingFriendApplication application) {
    if (applications == nullptr) {
        return;
    }
    for (auto& current : *applications) {
        if (current.eventId == application.eventId) {
            current = std::move(application);
            return;
        }
    }
    applications->push_back(std::move(application));
} // ReplacePending：按事件 ID 幂等替换或追加待处理申请

void RemovePending(QList<PendingFriendApplication>* applications,
                   const QString& eventId) {
    if (applications == nullptr) {
        return;
    }
    applications->removeIf(
        [&eventId](const PendingFriendApplication& application) {
            return application.eventId == eventId;
        });
} // RemovePending：按事件 ID 从待处理列表删除全部重复项

} // namespace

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
} // friends：返回当前账号合并通知后的好友快照

FriendController::ListState FriendController::pendingState() const {
    return _pending_state;
} // pendingState：返回待处理好友申请列表当前状态

const QString& FriendController::pendingMessage() const {
    return _pending_message;
} // pendingMessage：返回待处理好友申请状态提示

const QList<PendingFriendApplication>&
FriendController::pendingApplications() const {
    return _pending_applications;
} // pendingApplications：返回以事件 ID 去重的待处理申请快照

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

FriendController::MutationState FriendController::processState(
    const QString& eventId) const {
    return _processes.value(eventId).state;
} // processState：返回指定待处理申请的同意或拒绝状态

QString FriendController::processMessage(const QString& eventId) const {
    return _processes.value(eventId).message;
} // processMessage：返回指定待处理申请的操作反馈

FriendController::MutationState FriendController::removalState(
    const QString& userId) const {
    return _removals.value(userId).state;
} // removalState：返回指定好友的删除状态

QString FriendController::removalMessage(const QString& userId) const {
    return _removals.value(userId).message;
} // removalMessage：返回指定好友的删除操作反馈

const QString& FriendController::eventMessage() const {
    return _event_message;
} // eventMessage：返回最近一次好友实时事件的用户反馈

bool FriendController::isFriend(const QString& userId) const {
    return findFriend(userId) != nullptr;
} // isFriend：按稳定用户 ID 判断目标是否已在好友列表

void FriendController::start(const QString& sessionId) {
    if (sessionId.isEmpty()) {
        clear();
        _list_state = ListState::Failed;
        _pending_state = ListState::Failed;
        _list_message = QStringLiteral("登录状态无效，无法加载好友");
        _pending_message = QStringLiteral("登录状态无效，无法加载好友申请");
        emit friendsChanged();
        emit pendingApplicationsChanged();
        return;
    }
    if (_session_id == sessionId && _list_state != ListState::Idle) {
        return;
    }
    clear();
    _session_id = sessionId;
    loadFriends();
    loadPendingApplications();
} // start：切换到有效 Session 并并行加载好友和待处理申请

void FriendController::retryFriends() {
    if (_session_id.isEmpty() || _list_state == ListState::Loading) {
        return;
    }
    loadFriends();
} // retryFriends：保留当前 Session 并重新获取权威好友列表

void FriendController::retryPendingApplications() {
    if (_session_id.isEmpty() || _pending_state == ListState::Loading) {
        return;
    }
    loadPendingApplications();
} // retryPendingApplications：保留当前 Session 并重新获取权威申请列表

void FriendController::clear() {
    ++_account_generation;
    ++_list_generation;
    ++_pending_generation;
    ++_search_generation;
    _search_timer->stop();
    _session_id.clear();
    _list_state = ListState::Idle;
    _list_message.clear();
    _friends.clear();
    _pending_state = ListState::Idle;
    _pending_message.clear();
    _pending_applications.clear();
    _search_state = SearchState::Idle;
    _search_message = QStringLiteral("输入手机号、用户 ID 或昵称搜索");
    _search_text.clear();
    _search_results.clear();
    _applications.clear();
    _processes.clear();
    _removals.clear();
    _friend_additions.clear();
    _friend_tombstones.clear();
    _pending_additions.clear();
    _pending_tombstones.clear();
    _state_revision = 0;
    _event_message.clear();
    emit friendsChanged();
    emit pendingApplicationsChanged();
    emit searchChanged();
    emit eventMessageChanged();
} // clear：作废全部回调并清除跨账号快照、覆盖层和操作反馈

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
    if (normalized == _search_text && _search_state != SearchState::Failed) {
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
    if (_service == nullptr || _session_id.isEmpty() || userId.isEmpty()
        || isFriend(userId) || !isSearchCandidate(userId)
        || state == MutationState::Submitting
        || state == MutationState::Succeeded) {
        return false;
    }
    _applications[userId] = {
        MutationState::Submitting, QStringLiteral("正在发送好友申请…")};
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

bool FriendController::processApplication(const QString& eventId, bool agree) {
    const auto* found = findPending(eventId);
    if (_service == nullptr || _session_id.isEmpty() || found == nullptr
        || processState(eventId) == MutationState::Submitting) {
        return false;
    }
    const PendingFriendApplication application = *found;
    _processes[eventId] = {
        MutationState::Submitting,
        agree ? QStringLiteral("正在同意申请…")
              : QStringLiteral("正在拒绝申请…")};
    emit processStateChanged(eventId);
    const quint64 account_generation = _account_generation;
    QPointer<FriendController> self(this);
    _service->processFriendApplication(
        _session_id, eventId, application.sender.userId, agree,
        [self, account_generation, application, agree](
            FriendMutationResult result) mutable {
            if (self != nullptr) {
                self->completeProcess(account_generation, application, agree,
                                      std::move(result));
            }
        });
    return true;
} // processApplication：按事件 ID 提交同意或拒绝且禁止同事件并发操作

bool FriendController::removeFriend(const QString& userId) {
    const auto* found = findFriend(userId);
    if (_service == nullptr || _session_id.isEmpty() || found == nullptr
        || removalState(userId) == MutationState::Submitting) {
        return false;
    }
    const FriendUser user = *found;
    _removals[userId] = {
        MutationState::Submitting, QStringLiteral("正在删除好友…")};
    emit removalStateChanged(userId);
    const quint64 account_generation = _account_generation;
    QPointer<FriendController> self(this);
    _service->removeFriend(
        _session_id, userId,
        [self, account_generation, user](FriendMutationResult result) mutable {
            if (self != nullptr) {
                self->completeRemoval(account_generation, user,
                                      std::move(result));
            }
        });
    return true;
} // removeFriend：只为当前好友提交一次删除并保留失败重试能力

bool FriendController::applyIncomingApplication(
    PendingFriendApplication application) {
    if (_session_id.isEmpty() || application.eventId.isEmpty()
        || application.sender.userId.isEmpty()
        || application.sender.nickname.isEmpty()) {
        return false;
    }
    if (_pending_tombstones.contains(application.eventId)) {
        return true;
    }
    const QString nickname = application.sender.nickname;
    upsertPending(std::move(application));
    setEventMessage(QStringLiteral("收到 %1 的好友申请").arg(nickname));
    return true;
} // applyIncomingApplication：按事件 ID 幂等合并申请且不复活已处理事件

bool FriendController::applyApplicationProcessed(QString eventId,
                                                  bool agree,
                                                  FriendUser processor) {
    if (_session_id.isEmpty() || eventId.isEmpty()
        || processor.userId.isEmpty() || processor.nickname.isEmpty()) {
        return false;
    }
    const QString user_id = processor.userId;
    const QString nickname = processor.nickname;
    if (agree) {
        upsertFriend(std::move(processor));
    }
    _applications[user_id] = {
        agree ? MutationState::Succeeded : MutationState::Failed,
        agree ? QStringLiteral("对方已同意好友申请")
              : QStringLiteral("对方已拒绝好友申请")};
    emit applicationStateChanged(user_id);
    setEventMessage(
        agree ? QStringLiteral("%1 已同意你的好友申请").arg(nickname)
              : QStringLiteral("%1 已拒绝你的好友申请").arg(nickname));
    return true;
} // applyApplicationProcessed：合并对方处理结果并在同意时立即加入好友

bool FriendController::applyFriendRemoved(const QString& userId) {
    if (_session_id.isEmpty() || userId.isEmpty()) {
        return false;
    }
    eraseFriend(userId);
    setEventMessage(QStringLiteral("一位好友已解除与你的好友关系"));
    return true;
} // applyFriendRemoved：按用户 ID 幂等合并远端删除通知

void FriendController::loadFriends() {
    if (_service == nullptr) {
        _list_state = ListState::Failed;
        _list_message = QStringLiteral("好友服务尚未接入");
        emit friendsChanged();
        return;
    }
    const quint64 generation = ++_list_generation;
    const quint64 baseline_revision = _state_revision;
    _list_state = ListState::Loading;
    _list_message = QStringLiteral("正在加载好友…");
    emit friendsChanged();
    QPointer<FriendController> self(this);
    _service->fetchFriends(
        _session_id,
        [self, generation, baseline_revision](FriendListResult result) mutable {
            if (self != nullptr) {
                self->completeFriends(generation, baseline_revision,
                                      std::move(result));
            }
        });
} // loadFriends：记录请求起始修订并发起带代际保护的好友快照请求

void FriendController::loadPendingApplications() {
    if (_service == nullptr) {
        _pending_state = ListState::Failed;
        _pending_message = QStringLiteral("好友服务尚未接入");
        emit pendingApplicationsChanged();
        return;
    }
    const quint64 generation = ++_pending_generation;
    const quint64 baseline_revision = _state_revision;
    _pending_state = ListState::Loading;
    _pending_message = QStringLiteral("正在加载好友申请…");
    emit pendingApplicationsChanged();
    QPointer<FriendController> self(this);
    _service->fetchPendingApplications(
        _session_id,
        [self, generation, baseline_revision](
            PendingFriendListResult result) mutable {
            if (self != nullptr) {
                self->completePendingApplications(
                    generation, baseline_revision, std::move(result));
            }
        });
} // loadPendingApplications：记录请求起始修订并加载待处理申请快照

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
        [self, generation, callback_key](FriendListResult result) mutable {
            if (self != nullptr) {
                self->completeSearch(generation, callback_key,
                                     std::move(result));
            }
        });
} // dispatchSearch：发送当前代际搜索并清除不再匹配的旧结果

void FriendController::completeFriends(quint64 generation,
                                       quint64 baselineRevision,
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
        for (auto it = _friend_tombstones.cbegin();
             it != _friend_tombstones.cend(); ++it) {
            if (it.value() > baselineRevision) {
                RemoveFriend(&_friends, it.key());
            }
        }
        for (auto it = _friend_additions.cbegin();
             it != _friend_additions.cend(); ++it) {
            if (it.value().revision > baselineRevision) {
                ReplaceFriend(&_friends, it.value().user);
            }
        }
        _list_state = ListState::Ready;
        _list_message = _friends.isEmpty()
            ? QStringLiteral("还没有好友，可以先搜索并发送申请")
            : QStringLiteral("共 %1 位好友").arg(_friends.size());
        for (auto it = _friend_tombstones.begin();
             it != _friend_tombstones.end();) {
            it = it.value() <= baselineRevision
                ? _friend_tombstones.erase(it) : std::next(it);
        }
        for (auto it = _friend_additions.begin();
             it != _friend_additions.end();) {
            it = it.value().revision <= baselineRevision
                ? _friend_additions.erase(it) : std::next(it);
        }
    }
    emit friendsChanged();
} // completeFriends：把请求期间的通知增量和删除墓碑合并到权威快照

void FriendController::completePendingApplications(
    quint64 generation,
    quint64 baselineRevision,
    PendingFriendListResult result) {
    if (generation != _pending_generation || _session_id.isEmpty()) {
        return;
    }
    if (!result.isOk()) {
        _pending_state = ListState::Failed;
        _pending_message = result.error.message.isEmpty()
            ? QStringLiteral("好友申请加载失败") : result.error.message;
    } else {
        _pending_applications = std::move(result.applications);
        for (auto it = _pending_tombstones.cbegin();
             it != _pending_tombstones.cend(); ++it) {
            if (it.value() > baselineRevision) {
                RemovePending(&_pending_applications, it.key());
            }
        }
        for (auto it = _pending_additions.cbegin();
             it != _pending_additions.cend(); ++it) {
            if (it.value().revision > baselineRevision) {
                ReplacePending(&_pending_applications,
                               it.value().application);
            }
        }
        _pending_state = ListState::Ready;
        _pending_message = _pending_applications.isEmpty()
            ? QStringLiteral("暂无新的好友申请")
            : QStringLiteral("有 %1 条好友申请待处理")
                  .arg(_pending_applications.size());
        for (auto it = _pending_tombstones.begin();
             it != _pending_tombstones.end();) {
            it = it.value() <= baselineRevision
                ? _pending_tombstones.erase(it) : std::next(it);
        }
        for (auto it = _pending_additions.begin();
             it != _pending_additions.end();) {
            it = it.value().revision <= baselineRevision
                ? _pending_additions.erase(it) : std::next(it);
        }
    }
    emit pendingApplicationsChanged();
} // completePendingApplications：合并请求期间的申请增量与处理墓碑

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
        || applicationState(userId) != MutationState::Submitting) {
        return;
    }
    if (result.isOk()) {
        _applications[userId] = {
            MutationState::Succeeded, QStringLiteral("好友申请已发送")};
    } else {
        _applications[userId] = {
            MutationState::Failed,
            result.error.message.isEmpty()
                ? QStringLiteral("好友申请发送失败") : result.error.message};
    }
    emit applicationStateChanged(userId);
} // completeApplication：按账号代际应用服务器确认并保留失败重试能力

void FriendController::completeProcess(
    quint64 accountGeneration,
    PendingFriendApplication application,
    bool agree,
    FriendMutationResult result) {
    const QString event_id = application.eventId;
    if (accountGeneration != _account_generation || _session_id.isEmpty()
        || processState(event_id) != MutationState::Submitting) {
        return;
    }
    if (!result.isOk()) {
        _processes[event_id] = {
            MutationState::Failed,
            result.error.message.isEmpty()
                ? QStringLiteral("好友申请处理失败") : result.error.message};
        emit processStateChanged(event_id);
        return;
    }
    _processes[event_id] = {
        MutationState::Succeeded,
        agree ? QStringLiteral("已同意好友申请")
              : QStringLiteral("已拒绝好友申请")};
    erasePending(event_id);
    if (agree) {
        upsertFriend(application.sender);
    }
    setEventMessage(
        agree ? QStringLiteral("已添加 %1 为好友")
                    .arg(application.sender.nickname)
              : QStringLiteral("已拒绝 %1 的好友申请")
                    .arg(application.sender.nickname));
    emit processStateChanged(event_id);
} // completeProcess：仅在业务成功后移除申请并按同意结果加入好友

void FriendController::completeRemoval(quint64 accountGeneration,
                                       FriendUser user,
                                       FriendMutationResult result) {
    if (accountGeneration != _account_generation || _session_id.isEmpty()
        || removalState(user.userId) != MutationState::Submitting) {
        return;
    }
    if (!result.isOk()) {
        _removals[user.userId] = {
            MutationState::Failed,
            result.error.message.isEmpty()
                ? QStringLiteral("删除好友失败") : result.error.message};
        emit removalStateChanged(user.userId);
        return;
    }
    _removals[user.userId] = {
        MutationState::Succeeded, QStringLiteral("好友已删除")};
    eraseFriend(user.userId);
    setEventMessage(QStringLiteral("已删除好友 %1").arg(user.nickname));
    emit removalStateChanged(user.userId);
} // completeRemoval：仅在业务成功后删除本地好友并留下快照墓碑

void FriendController::upsertFriend(FriendUser user) {
    const QString user_id = user.userId;
    const quint64 revision = ++_state_revision;
    _friend_tombstones.remove(user_id);
    _friend_additions[user_id] = {user, revision};
    ReplaceFriend(&_friends, std::move(user));
    _list_state = ListState::Ready;
    _list_message = QStringLiteral("共 %1 位好友").arg(_friends.size());
    emit friendsChanged();
} // upsertFriend：记录好友增量并立即幂等更新可见列表

void FriendController::eraseFriend(const QString& userId) {
    const quint64 revision = ++_state_revision;
    _friend_additions.remove(userId);
    _friend_tombstones[userId] = revision;
    RemoveFriend(&_friends, userId);
    _list_state = ListState::Ready;
    _list_message = _friends.isEmpty()
        ? QStringLiteral("还没有好友，可以先搜索并发送申请")
        : QStringLiteral("共 %1 位好友").arg(_friends.size());
    emit friendsChanged();
} // eraseFriend：记录删除墓碑并立即从可见好友列表移除目标

void FriendController::upsertPending(
    PendingFriendApplication application) {
    const QString event_id = application.eventId;
    const quint64 revision = ++_state_revision;
    _pending_tombstones.remove(event_id);
    _pending_additions[event_id] = {application, revision};
    ReplacePending(&_pending_applications, std::move(application));
    _pending_state = ListState::Ready;
    _pending_message = QStringLiteral("有 %1 条好友申请待处理")
        .arg(_pending_applications.size());
    emit pendingApplicationsChanged();
} // upsertPending：记录申请增量并立即按事件 ID 更新可见列表

void FriendController::erasePending(const QString& eventId) {
    const quint64 revision = ++_state_revision;
    _pending_additions.remove(eventId);
    _pending_tombstones[eventId] = revision;
    RemovePending(&_pending_applications, eventId);
    _pending_state = ListState::Ready;
    _pending_message = _pending_applications.isEmpty()
        ? QStringLiteral("暂无新的好友申请")
        : QStringLiteral("有 %1 条好友申请待处理")
              .arg(_pending_applications.size());
    emit pendingApplicationsChanged();
} // erasePending：记录处理墓碑并立即从可见申请列表移除事件

void FriendController::setEventMessage(QString message) {
    if (_event_message == message) {
        return;
    }
    _event_message = std::move(message);
    emit eventMessageChanged();
} // setEventMessage：更新最近好友事件提示并避免重复刷新

const PendingFriendApplication* FriendController::findPending(
    const QString& eventId) const {
    for (const auto& application : _pending_applications) {
        if (application.eventId == eventId) {
            return &application;
        }
    }
    return nullptr;
} // findPending：按事件 ID 查找当前待处理申请

const FriendUser* FriendController::findFriend(
    const QString& userId) const {
    for (const auto& user : _friends) {
        if (user.userId == userId) {
            return &user;
        }
    }
    return nullptr;
} // findFriend：按用户 ID 查找当前好友资料

bool FriendController::isSearchCandidate(const QString& userId) const {
    for (const auto& user : _search_results) {
        if (user.userId == userId) {
            return true;
        }
    }
    return false;
} // isSearchCandidate：限制申请目标必须来自当前成功搜索结果

} // namespace im::qt
