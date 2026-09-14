#include "im/qt/message_history_controller.h"

#include <QPointer>
#include <QTime>

#include <utility>

namespace im::qt {

MessageHistoryController::MessageHistoryController(MessageService* service,
                                                   QObject* parent)
    : QObject(parent),
      _service(service) {
} // MessageHistoryController：保存消息服务并初始化独立历史查询状态

MessageHistoryController::Mode MessageHistoryController::mode() const {
    return _mode;
} // mode：返回最近一次提交的查询模式

MessageHistoryController::State MessageHistoryController::state() const {
    return _state;
} // state：返回独立历史查询当前状态

const QString& MessageHistoryController::stateMessage() const {
    return _state_message;
} // stateMessage：返回适合界面展示的查询状态说明

const QString& MessageHistoryController::chatSessionId() const {
    return _chat_session_id;
} // chatSessionId：返回当前历史窗口绑定的稳定会话 ID

const QString& MessageHistoryController::chatTitle() const {
    return _chat_title;
} // chatTitle：返回当前历史窗口绑定的会话标题

const QString& MessageHistoryController::currentUserId() const {
    return _current_user_id;
} // currentUserId：返回用于判定消息气泡方向的当前用户 ID

const QList<ChatMessage>& MessageHistoryController::messages() const {
    return _messages;
} // messages：返回与实时消息集合隔离的当前查询快照

bool MessageHistoryController::canRetry() const {
    return _state == State::Failed && _retry_available;
} // canRetry：判断当前失败是否来自一次已提交且可重复的合法查询

void MessageHistoryController::start(QString sessionId) {
    ++_generation;
    ++_query_revision;
    _session_id = std::move(sessionId);
    _current_user_id.clear();
    _chat_session_id.clear();
    _chat_title.clear();
    _messages.clear();
    _state = State::Idle;
    _state_message = QStringLiteral("输入关键词或选择时间范围");
    _retry_available = false;
    emit stateChanged();
} // start：切换登录 Session 并作废此前账号的查询回调

void MessageHistoryController::setCurrentUserId(QString userId) {
    if (_current_user_id == userId) {
        return;
    }
    _current_user_id = std::move(userId);
    emit stateChanged();
} // setCurrentUserId：更新历史气泡方向所需的当前用户身份

bool MessageHistoryController::bindSession(QString chatSessionId,
                                           QString chatTitle) {
    if (_session_id.isEmpty() || chatSessionId.isEmpty()) {
        return false;
    }
    ++_query_revision;
    _chat_session_id = std::move(chatSessionId);
    _chat_title = std::move(chatTitle);
    _messages.clear();
    _last_keyword.clear();
    _last_start_hour = {};
    _last_end_hour = {};
    _state = State::Idle;
    _state_message = QStringLiteral("输入关键词或选择时间范围");
    _retry_available = false;
    emit stateChanged();
    return true;
} // bindSession：把独立窗口绑定到打开时的会话并清除旧查询快照

void MessageHistoryController::releaseSession(
    const QString& chatSessionId) {
    if (chatSessionId != _chat_session_id) {
        return;
    }
    ++_query_revision;
    _chat_session_id.clear();
    _chat_title.clear();
    _messages.clear();
    _state = State::Idle;
    _state_message = QStringLiteral("输入关键词或选择时间范围");
    _retry_available = false;
    emit stateChanged();
} // releaseSession：关闭绑定窗口并拒绝该会话尚未完成的迟到响应

void MessageHistoryController::clear() {
    ++_generation;
    ++_query_revision;
    _session_id.clear();
    _current_user_id.clear();
    _chat_session_id.clear();
    _chat_title.clear();
    _messages.clear();
    _last_keyword.clear();
    _last_start_hour = {};
    _last_end_hour = {};
    _state = State::Idle;
    _state_message = QStringLiteral("输入关键词或选择时间范围");
    _retry_available = false;
    emit stateChanged();
} // clear：退出账号时清除查询输入、结果和全部回调身份

bool MessageHistoryController::searchKeyword(QString keyword) {
    keyword = keyword.trimmed();
    if (_service == nullptr || _session_id.isEmpty()
        || _chat_session_id.isEmpty()) {
        return failValidation(QStringLiteral("历史消息服务尚未就绪"));
    }
    if (keyword.isEmpty()) {
        return failValidation(QStringLiteral("请输入搜索关键词"));
    }
    _last_keyword = keyword;
    beginQuery(Mode::Keyword);
    const quint64 generation = _generation;
    const quint64 revision = _query_revision;
    const QString chat_session_id = _chat_session_id;
    QPointer<MessageHistoryController> self(this);
    _service->searchMessages(
        _session_id, chat_session_id, std::move(keyword),
        [self, generation, revision, chat_session_id](auto result) mutable {
            if (self != nullptr) {
                self->completeQuery(generation, revision, chat_session_id,
                                    std::move(result));
            }
        });
    return true;
} // searchKeyword：规范化关键词并发送带代际保护的当前会话搜索

bool MessageHistoryController::searchHours(QDateTime startHour,
                                           QDateTime endHour) {
    if (_service == nullptr || _session_id.isEmpty()
        || _chat_session_id.isEmpty()) {
        return failValidation(QStringLiteral("历史消息服务尚未就绪"));
    }
    if (!startHour.isValid() || !endHour.isValid()) {
        return failValidation(QStringLiteral("请选择有效的开始和结束小时"));
    }
    startHour = startOfHour(std::move(startHour));
    endHour = endOfHour(std::move(endHour));
    if (startHour.toSecsSinceEpoch() > endHour.toSecsSinceEpoch()) {
        return failValidation(QStringLiteral("开始小时不能晚于结束小时"));
    }
    _last_start_hour = startHour;
    _last_end_hour = endHour;
    beginQuery(Mode::HourRange);
    const quint64 generation = _generation;
    const quint64 revision = _query_revision;
    const QString chat_session_id = _chat_session_id;
    QPointer<MessageHistoryController> self(this);
    _service->fetchHistory(
        _session_id, chat_session_id,
        startHour.toSecsSinceEpoch(), endHour.toSecsSinceEpoch(),
        [self, generation, revision, chat_session_id](auto result) mutable {
            if (self != nullptr) {
                self->completeQuery(generation, revision, chat_session_id,
                                    std::move(result));
            }
        });
    return true;
} // searchHours：把自然小时扩展为首尾秒并发送闭区间历史查询

bool MessageHistoryController::retry() {
    if (_state == State::Loading || !_retry_available) {
        return false;
    }
    return _mode == Mode::Keyword
        ? searchKeyword(_last_keyword)
        : searchHours(_last_start_hour, _last_end_hour);
} // retry：使用最近一次合法条件重新提交失败或空查询

QDateTime MessageHistoryController::startOfHour(QDateTime value) {
    value.setTime(QTime(value.time().hour(), 0, 0));
    return value;
} // startOfHour：把本地选择规范化到自然小时第一秒

QDateTime MessageHistoryController::endOfHour(QDateTime value) {
    value.setTime(QTime(value.time().hour(), 59, 59));
    return value;
} // endOfHour：把本地选择规范化到自然小时最后一秒

void MessageHistoryController::beginQuery(Mode mode) {
    _mode = mode;
    ++_query_revision;
    _messages.clear();
    _state = State::Loading;
    _state_message = mode == Mode::Keyword
        ? QStringLiteral("正在搜索关键词…")
        : QStringLiteral("正在查询时间范围…");
    _retry_available = true;
    emit stateChanged();
} // beginQuery：作废旧请求、清空旧快照并进入当前模式加载状态

void MessageHistoryController::completeQuery(
    quint64 generation,
    quint64 revision,
    QString chatSessionId,
    MessageQueryResult result) {
    if (generation != _generation || revision != _query_revision
        || chatSessionId != _chat_session_id || _chat_session_id.isEmpty()) {
        return;
    }
    if (!result.isOk()) {
        _messages.clear();
        _state = State::Failed;
        _state_message = result.error.message.isEmpty()
            ? QStringLiteral("消息查询失败，请重试") : result.error.message;
        emit stateChanged();
        return;
    }
    _messages = std::move(result.messages);
    _state = _messages.isEmpty() ? State::Empty : State::Ready;
    _state_message = _messages.isEmpty()
        ? QStringLiteral("没有找到消息")
        : QStringLiteral("找到 %1 条消息").arg(_messages.size());
    emit stateChanged();
} // completeQuery：只接纳当前窗口最后一次响应并区分成功、空结果与失败

bool MessageHistoryController::failValidation(QString message) {
    ++_query_revision;
    _messages.clear();
    _state = State::Failed;
    _state_message = std::move(message);
    _retry_available = false;
    emit stateChanged();
    return false;
} // failValidation：拒绝非法输入并以可见失败状态清除旧结果

} // namespace im::qt
