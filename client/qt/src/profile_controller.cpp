#include "im/qt/profile_controller.h"

#include <QPointer>

#include <utility>

namespace im::qt {

ProfileController::ProfileController(ProfileService* service, QObject* parent)
    : QObject(parent),
      _service(service),
      _status_text(QStringLiteral("等待实时鉴权后加载个人资料")) {
} // ProfileController：保存可替换资料服务并初始化为空闲等待状态

ProfileController::State ProfileController::state() const {
    return _state;
} // state：返回当前个人资料加载状态

const QString& ProfileController::statusText() const {
    return _status_text;
} // statusText：返回当前适合展示的资料加载状态说明

const UserProfile& ProfileController::profile() const {
    return _profile;
} // profile：返回当前成功加载的用户资料值

bool ProfileController::canRetry() const {
    return _state == State::Failed && !_session_id.isEmpty();
} // canRetry：判断失败后是否仍保留可重试的内存 Session

void ProfileController::load(const QString& sessionId) {
    if (_state == State::Loading && sessionId == _session_id) {
        return;
    }

    ++_generation;
    _session_id = sessionId;
    _profile = {};
    if (_service == nullptr || _session_id.isEmpty()) {
        setState(State::Failed, QStringLiteral("个人资料请求参数不完整"));
        return;
    }

    setState(State::Loading, QStringLiteral("正在加载个人资料……"));
    const quint64 generation = _generation;
    QPointer<ProfileController> self(this);
    _service->fetchCurrentProfile(
        _session_id,
        [self, generation](ProfileResult result) mutable {
            if (self != nullptr) {
                self->complete(generation, std::move(result));
            }
        });
} // load：阻止同一请求重复提交并以新代次异步加载当前用户资料

void ProfileController::retry() {
    if (canRetry()) {
        load(_session_id);
    }
} // retry：仅在失败且 Session 仍在时重新加载当前用户资料

void ProfileController::clear() {
    ++_generation;
    _session_id.clear();
    _profile = {};
    setState(State::Idle, QStringLiteral("等待实时鉴权后加载个人资料"));
} // clear：作废在途回调并清除跨账号资料和 Session 上下文

void ProfileController::complete(quint64 generation, ProfileResult result) {
    if (generation != _generation || _state != State::Loading) {
        return;
    }
    if (!result.isOk()) {
        _profile = {};
        setState(State::Failed, result.error.message.isEmpty()
            ? QStringLiteral("个人资料加载失败，请重试")
            : std::move(result.error.message));
        return;
    }
    if (result.profile.userId.isEmpty() || result.profile.nickname.isEmpty()) {
        _profile = {};
        setState(State::Failed,
                 QStringLiteral("个人资料响应缺少必要身份字段"));
        return;
    }

    _profile = std::move(result.profile);
    setState(State::Ready, QStringLiteral("个人资料已加载"));
} // complete：只接受当前代次结果并校验必要身份字段后更新资料状态

void ProfileController::setState(State state, QString statusText) {
    _state = state;
    _status_text = std::move(statusText);
    emit stateChanged();
} // setState：同步更新资料状态与提示文本并通知页面刷新

} // namespace im::qt
