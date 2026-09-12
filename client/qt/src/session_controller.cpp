#include "im/qt/session_controller.h"

#include <QSet>

#include <algorithm>
#include <utility>

namespace im::qt {

SessionController::SessionController(SessionService* service,
                                     QObject* parent)
    : QObject(parent), _service(service) {
} // SessionController：保存可替换会话服务并初始化会话状态机

SessionController::ListState SessionController::listState() const {
    return _list_state;
} // listState：返回会话列表当前四态

const QString& SessionController::listMessage() const {
    return _list_message;
} // listMessage：返回会话列表当前反馈文本

const QList<ChatSessionSummary>& SessionController::sessions() const {
    return _sessions;
} // sessions：返回按稳定会话 ID 合并后的列表

const QString& SessionController::selectedSessionId() const {
    return _selected_session_id;
} // selectedSessionId：返回当前选中会话的稳定 ID

const ChatSessionSummary* SessionController::selectedSession() const {
    const int index = indexOfSession(_selected_session_id);
    return index < 0 ? nullptr : &_sessions.at(index);
} // selectedSession：通过稳定 ID 查找当前选中会话

SessionController::CreateState SessionController::createState() const {
    return _create_state;
} // createState：返回群聊创建操作状态

const QString& SessionController::createMessage() const {
    return _create_message;
} // createMessage：返回群聊创建操作反馈

SessionController::MemberState SessionController::memberState(
    const QString& sessionId) const {
    const auto iterator = _member_entries.constFind(sessionId);
    return iterator == _member_entries.cend()
        ? MemberState::Idle : iterator->state;
} // memberState：返回指定会话的成员加载状态

QString SessionController::memberMessage(const QString& sessionId) const {
    const auto iterator = _member_entries.constFind(sessionId);
    return iterator == _member_entries.cend() ? QString{} : iterator->message;
} // memberMessage：返回指定会话的成员加载反馈

QList<FriendUser> SessionController::members(const QString& sessionId) const {
    const auto iterator = _member_entries.constFind(sessionId);
    return iterator == _member_entries.cend()
        ? QList<FriendUser>{} : iterator->users;
} // members：返回指定会话的去重成员快照

const QString& SessionController::eventMessage() const {
    return _event_message;
} // eventMessage：返回最近一次会话事件反馈

bool SessionController::hasSession(const QString& sessionId) const {
    return indexOfSession(sessionId) >= 0;
} // hasSession：判断稳定会话 ID 是否存在于当前账号快照

void SessionController::start(const QString& sessionId) {
    clear();
    if (_service == nullptr || sessionId.isEmpty()) {
        _list_state = ListState::Failed;
        _list_message = QStringLiteral("会话服务或 Session 不可用");
        emit sessionsChanged();
        return;
    }
    _session_id = sessionId;
    loadSessions();
} // start：切换账号代际并启动首次会话快照加载

void SessionController::retrySessions() {
    if (_session_id.isEmpty()) {
        return;
    }
    if (_list_state == ListState::Loading) {
        _reload_requested = true;
    } else {
        loadSessions();
    }
} // retrySessions：在未加载时重新请求权威会话快照

void SessionController::clear() {
    ++_generation;
    ++_list_revision;
    ++_create_revision;
    _session_id.clear();
    _list_state = ListState::Idle;
    _list_message.clear();
    _sessions.clear();
    _selected_session_id.clear();
    _state_revision = 0;
    _session_additions.clear();
    _session_addition_order.clear();
    _create_state = CreateState::Idle;
    _create_message.clear();
    _member_entries.clear();
    _event_message.clear();
    _reload_requested = false;
    emit sessionsChanged();
    emit selectionChanged();
    emit createStateChanged();
    emit eventMessageChanged();
} // clear：作废旧账号回调并清空会话、成员和反馈状态

void SessionController::resetCreateState() {
    if (_create_state == CreateState::Submitting) {
        return;
    }
    _create_state = CreateState::Idle;
    _create_message.clear();
    emit createStateChanged();
} // resetCreateState：在新建对话框打开前清理上一次创建反馈

bool SessionController::selectSession(const QString& sessionId) {
    if (sessionId.isEmpty() || indexOfSession(sessionId) < 0) {
        return false;
    }
    if (_selected_session_id != sessionId) {
        _selected_session_id = sessionId;
        emit selectionChanged();
    }
    if (memberState(sessionId) == MemberState::Idle) {
        loadMembers(sessionId);
    }
    return true;
} // selectSession：按稳定 ID 选中会话并惰性加载成员

void SessionController::retryMembers(const QString& sessionId) {
    if (!_session_id.isEmpty() && indexOfSession(sessionId) >= 0
        && memberState(sessionId) != MemberState::Loading) {
        loadMembers(sessionId);
    }
} // retryMembers：重新加载指定会话的成员快照

bool SessionController::createGroup(QString groupName,
                                    QList<QString> selectedFriendIds,
                                    QString currentUserId) {
    groupName = groupName.trimmed();
    if (_service == nullptr || _session_id.isEmpty()
        || _create_state == CreateState::Submitting) {
        return false;
    }
    if (groupName.isEmpty() || groupName.toUcs4().size() > 32) {
        _create_state = CreateState::Failed;
        _create_message = QStringLiteral("群聊名称需为 1～32 个 Unicode 字符");
        emit createStateChanged();
        return false;
    }
    currentUserId = currentUserId.trimmed();
    QSet<QString> unique_friends;
    QList<QString> member_ids;
    for (QString id : selectedFriendIds) {
        id = id.trimmed();
        if (!id.isEmpty() && id != currentUserId
            && !unique_friends.contains(id)) {
            unique_friends.insert(id);
            member_ids.push_back(std::move(id));
        }
    }
    if (currentUserId.isEmpty() || unique_friends.size() < 2) {
        _create_state = CreateState::Failed;
        _create_message = currentUserId.isEmpty()
            ? QStringLiteral("当前用户资料尚未就绪")
            : QStringLiteral("创建群聊至少选择 2 位不同好友");
        emit createStateChanged();
        return false;
    }
    member_ids.push_back(currentUserId);
    _create_state = CreateState::Submitting;
    _create_message = QStringLiteral("正在创建群聊…");
    const quint64 generation = _generation;
    const quint64 revision = ++_create_revision;
    emit createStateChanged();
    _service->createGroup(
        _session_id, std::move(groupName), std::move(member_ids),
        [this, generation, revision](SessionCreateResult result) {
            completeCreate(generation, revision, std::move(result));
        });
    return true;
} // createGroup：校验群名和好友、自动去重加入当前用户后提交创建

bool SessionController::applySessionCreated(ChatSessionSummary session) {
    if (_session_id.isEmpty() || session.sessionId.isEmpty()
        || session.name.isEmpty()) {
        return false;
    }
    const QString session_id = session.sessionId;
    const bool is_new = indexOfSession(session_id) < 0;
    const quint64 state_revision = ++_state_revision;
    if (!_session_additions.contains(session_id)) {
        _session_addition_order.push_back(session_id);
        _session_additions.insert(
            session_id, SessionOverlay{session, state_revision});
    } else {
        auto& overlay = _session_additions[session_id];
        overlay.session = mergeSession(std::move(overlay.session), session);
        overlay.revision = state_revision;
    }
    upsertSession(std::move(session), is_new);
    if (_list_state != ListState::Loading) {
        _list_state = ListState::Ready;
        _list_message = QStringLiteral("共 %1 个会话").arg(_sessions.size());
    }
    const bool select_first = _selected_session_id.isEmpty();
    if (select_first) {
        _selected_session_id = session_id;
    }
    emit sessionsChanged();
    if (select_first) {
        emit selectionChanged();
        if (memberState(session_id) == MemberState::Idle) {
            loadMembers(session_id);
        }
    }
    if (is_new) {
        setEventMessage(QStringLiteral("收到新会话：%1")
                            .arg(_session_additions.value(session_id).session.name));
    }
    return true;
} // applySessionCreated：按会话 ID 幂等合并 HTTP 或实时创建结果

bool SessionController::applyMessageActivity(const QString& sessionId,
                                             QString messageId,
                                             QString previewText,
                                             qint64 timestamp,
                                             int unreadDelta) {
    const int index = indexOfSession(sessionId);
    if (index < 0 || messageId.isEmpty() || timestamp <= 0) {
        return false;
    }
    auto session = _sessions.takeAt(index);
    const bool newer = isActivityNewer(timestamp, messageId, session);
    if (newer) {
        session.latestTimestamp = timestamp;
        session.latestMessageId = std::move(messageId);
        session.previewText = std::move(previewText);
    }
    session.unreadCount = std::max(0, session.unreadCount + unreadDelta);
    if (newer) {
        _sessions.push_front(std::move(session));
    } else {
        _sessions.insert(index, std::move(session));
    }
    emit sessionsChanged();
    return true;
} // applyMessageActivity：按稳定顺序键更新摘要、未读并将最新活动会话置顶

bool SessionController::clearUnread(const QString& sessionId) {
    const int index = indexOfSession(sessionId);
    if (index < 0 || _sessions.at(index).unreadCount == 0) {
        return index >= 0;
    }
    _sessions[index].unreadCount = 0;
    emit sessionsChanged();
    return true;
} // clearUnread：在消息已交付界面后清零指定会话未读数

void SessionController::loadSessions() {
    if (_service == nullptr || _session_id.isEmpty()) {
        return;
    }
    _list_state = ListState::Loading;
    _list_message = QStringLiteral("正在加载会话…");
    const quint64 generation = _generation;
    const quint64 revision = ++_list_revision;
    const quint64 baseline_revision = _state_revision;
    emit sessionsChanged();
    _service->fetchSessions(
        _session_id,
        [this, generation, revision, baseline_revision](SessionListResult result) {
            completeSessions(generation, revision, baseline_revision,
                             std::move(result));
        });
} // loadSessions：发出带账号代际和请求版本的会话快照请求

void SessionController::completeSessions(quint64 generation,
                                         quint64 revision,
                                         quint64 baselineRevision,
                                         SessionListResult result) {
    if (generation != _generation || revision != _list_revision) {
        return;
    }
    if (!result.isOk()) {
        _list_state = ListState::Failed;
        _list_message = result.error.message.isEmpty()
            ? QStringLiteral("会话列表加载失败") : result.error.message;
        emit sessionsChanged();
        if (_reload_requested) {
            _reload_requested = false;
            loadSessions();
        }
        return;
    }
    QList<ChatSessionSummary> merged = std::move(result.sessions);
    for (auto& incoming : merged) {
        const int old_index = indexOfSession(incoming.sessionId);
        if (old_index < 0) {
            continue;
        }
        const auto& current = _sessions.at(old_index);
        incoming.unreadCount = current.unreadCount;
        if (isActivityNewer(current.latestTimestamp,
                            current.latestMessageId, incoming)) {
            incoming.latestTimestamp = current.latestTimestamp;
            incoming.latestMessageId = current.latestMessageId;
            incoming.previewText = current.previewText;
        }
    }
    QList<QString> consumed_ids;
    for (const QString& id : _session_addition_order) {
        const auto addition = _session_additions.constFind(id);
        if (addition == _session_additions.cend()) {
            continue;
        }
        auto current = std::find_if(
            merged.begin(), merged.end(), [&id](const auto& session) {
                return session.sessionId == id;
            });
        if (addition->revision <= baselineRevision
            || current != merged.end()) {
            consumed_ids.push_back(id);
        } else {
            merged.push_front(addition->session);
        }
    }
    for (const QString& id : consumed_ids) {
        _session_additions.remove(id);
        _session_addition_order.removeAll(id);
    }
    std::stable_sort(
        merged.begin(), merged.end(),
        [](const auto& left, const auto& right) {
            if (left.latestTimestamp != right.latestTimestamp) {
                return left.latestTimestamp > right.latestTimestamp;
            }
            if (left.latestTimestamp == 0) {
                return false;
            }
            return left.latestMessageId > right.latestMessageId;
        });
    _sessions = std::move(merged);
    _list_state = ListState::Ready;
    _list_message = _sessions.isEmpty()
        ? QStringLiteral("还没有会话")
        : QStringLiteral("共 %1 个会话").arg(_sessions.size());
    if (indexOfSession(_selected_session_id) < 0) {
        _selected_session_id = _sessions.isEmpty()
            ? QString{} : _sessions.constFirst().sessionId;
        emit selectionChanged();
    }
    emit sessionsChanged();
    if (!_selected_session_id.isEmpty()
        && memberState(_selected_session_id) == MemberState::Idle) {
        loadMembers(_selected_session_id);
    }
    if (_reload_requested) {
        _reload_requested = false;
        loadSessions();
    }
} // completeSessions：忽略过期回调并将权威快照与在途新会话合并

void SessionController::loadMembers(const QString& sessionId) {
    if (_service == nullptr || _session_id.isEmpty()
        || indexOfSession(sessionId) < 0) {
        return;
    }
    auto& entry = _member_entries[sessionId];
    entry.state = MemberState::Loading;
    entry.message = QStringLiteral("正在加载会话成员…");
    const quint64 revision = ++entry.revision;
    const quint64 generation = _generation;
    emit membersChanged(sessionId);
    _service->fetchMembers(
        _session_id, sessionId,
        [this, generation, revision, sessionId](SessionMemberResult result) {
            completeMembers(generation, revision, sessionId,
                            std::move(result));
        });
} // loadMembers：为指定会话发出可作废的成员快照请求

void SessionController::completeMembers(quint64 generation,
                                        quint64 revision,
                                        QString sessionId,
                                        SessionMemberResult result) {
    auto iterator = _member_entries.find(sessionId);
    if (generation != _generation || iterator == _member_entries.end()
        || revision != iterator->revision) {
        return;
    }
    if (!result.isOk()) {
        iterator->state = MemberState::Failed;
        iterator->message = result.error.message.isEmpty()
            ? QStringLiteral("会话成员加载失败") : result.error.message;
    } else {
        iterator->state = MemberState::Ready;
        iterator->users = std::move(result.members);
        iterator->message = iterator->users.isEmpty()
            ? QStringLiteral("暂无成员")
            : QStringLiteral("共 %1 位成员")
                  .arg(iterator->users.size());
    }
    emit membersChanged(sessionId);
} // completeMembers：按账号与会话请求版本交付成员结果

void SessionController::completeCreate(quint64 generation,
                                       quint64 revision,
                                       SessionCreateResult result) {
    if (generation != _generation || revision != _create_revision) {
        return;
    }
    if (!result.isOk()) {
        _create_state = CreateState::Failed;
        _create_message = result.error.message.isEmpty()
            ? QStringLiteral("群聊创建失败") : result.error.message;
        emit createStateChanged();
        return;
    }
    const QString name = result.session.name;
    const QString id = result.session.sessionId;
    applySessionCreated(std::move(result.session));
    _create_state = CreateState::Succeeded;
    _create_message = QStringLiteral("群聊“%1”已创建").arg(name);
    setEventMessage(_create_message);
    emit createStateChanged();
    selectSession(id);
} // completeCreate：在 HTTP 成功后立即幂等插入会话并选中新群聊

void SessionController::upsertSession(ChatSessionSummary session,
                                      bool newestFirst) {
    const int index = indexOfSession(session.sessionId);
    if (index >= 0) {
        _sessions[index] = mergeSession(std::move(_sessions[index]), session);
        return;
    }
    if (newestFirst) {
        _sessions.push_front(std::move(session));
    } else {
        _sessions.push_back(std::move(session));
    }
} // upsertSession：按稳定会话 ID 更新或插入唯一会话

int SessionController::indexOfSession(const QString& sessionId) const {
    for (int index = 0; index < _sessions.size(); ++index) {
        if (_sessions.at(index).sessionId == sessionId) {
            return index;
        }
    }
    return -1;
} // indexOfSession：通过稳定会话 ID 定位列表索引

ChatSessionSummary SessionController::mergeSession(
    ChatSessionSummary current,
    const ChatSessionSummary& incoming) {
    if (!incoming.name.isEmpty()) {
        current.name = incoming.name;
    }
    current.kind = incoming.kind;
    if (!incoming.singlePeerId.isEmpty()) {
        current.singlePeerId = incoming.singlePeerId;
    }
    if (!incoming.avatar.isEmpty()) {
        current.avatar = incoming.avatar;
    }
    if (isActivityNewer(incoming.latestTimestamp,
                        incoming.latestMessageId, current)) {
        current.latestTimestamp = incoming.latestTimestamp;
        current.latestMessageId = incoming.latestMessageId;
        if (!incoming.previewText.isEmpty()) {
            current.previewText = incoming.previewText;
        }
    } else if (current.latestMessageId.isEmpty()
               && !incoming.previewText.isEmpty()) {
        current.previewText = incoming.previewText;
    }
    current.unreadCount = std::max(current.unreadCount, incoming.unreadCount);
    return current;
} // mergeSession：以新会话的有效字段补全同 ID 会话

bool SessionController::isActivityNewer(
    qint64 timestamp,
    const QString& messageId,
    const ChatSessionSummary& session) {
    return timestamp > session.latestTimestamp
        || (timestamp == session.latestTimestamp
            && messageId > session.latestMessageId);
} // isActivityNewer：使用时间戳和消息 ID 判断活动是否更新

void SessionController::setEventMessage(QString message) {
    if (_event_message == message) {
        return;
    }
    _event_message = std::move(message);
    emit eventMessageChanged();
} // setEventMessage：更新会话页最近事件提示

} // namespace im::qt
