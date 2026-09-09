#include "im/qt/profile_controller.h"

#include <QChar>
#include <QPointer>
#include <QTimer>

#include <utility>

namespace {

constexpr qsizetype kMaximumAvatarBytes = 2 * 1024 * 1024;
constexpr qsizetype kMaximumDescriptionCodePoints = 64;

bool IsAsciiLetterOrDigit(QChar character) {
    const ushort value = character.unicode();
    return (value >= 'a' && value <= 'z')
        || (value >= 'A' && value <= 'Z')
        || (value >= '0' && value <= '9');
} // IsAsciiLetterOrDigit：判断字符是否为昵称允许的 ASCII 字母或数字

} // namespace

namespace im::qt {

ProfileController::ProfileController(ProfileService* service, QObject* parent)
    : QObject(parent),
      _service(service),
      _status_text(QStringLiteral("等待实时鉴权后加载个人资料")),
      _cooldown_timer(new QTimer(this)) {
    _cooldown_timer->setInterval(1000);
    connect(_cooldown_timer, &QTimer::timeout, this, [this]() {
        if (_phone_code_cooldown > 0) {
            --_phone_code_cooldown;
        }
        if (_phone_code_cooldown == 0) {
            _cooldown_timer->stop();
        }
        emit editStateChanged();
    }); // timeout：每秒递减资料换绑验证码冷却并在归零时停止计时器
} // ProfileController：保存资料服务并初始化读取、编辑和手机号凭证状态

ProfileController::State ProfileController::state() const {
    return _state;
} // state：返回当前个人资料加载状态

const QString& ProfileController::statusText() const {
    return _status_text;
} // statusText：返回当前适合展示的资料加载状态说明

const UserProfile& ProfileController::profile() const {
    return _profile;
} // profile：返回当前成功加载或已由成功修改更新的用户资料值

bool ProfileController::canRetry() const {
    return !_session_id.isEmpty()
        && (_state == State::Failed || _refresh_failed);
} // canRetry：判断失败读取或成功写入后的自动刷新失败是否可以人工重试

ProfileController::EditOperation ProfileController::editOperation() const {
    return _edit_operation;
} // editOperation：返回当前或最近一次资料编辑所属字段

ProfileController::EditState ProfileController::editState() const {
    return _edit_state;
} // editState：返回独立于资料读取状态的编辑状态

bool ProfileController::isEditBusy() const {
    return _edit_state == EditState::Submitting;
} // isEditBusy：判断是否已有资料修改或换绑验证码请求在途

const QString& ProfileController::editMessage() const {
    return _edit_message;
} // editMessage：返回当前字段编辑流程的展示文本

bool ProfileController::editMessageIsError() const {
    return _edit_message_is_error;
} // editMessageIsError：判断编辑提示是否属于失败信息

int ProfileController::phoneCodeCooldown() const {
    return _phone_code_cooldown;
} // phoneCodeCooldown：返回手机号换绑再次申请验证码前的剩余秒数

bool ProfileController::hasPhoneCredential() const {
    return !_issued_phone.isEmpty() && !_verify_code_id.isEmpty();
} // hasPhoneCredential：判断是否保存了与手机号绑定的换绑凭证

const QString& ProfileController::issuedPhone() const {
    return _issued_phone;
} // issuedPhone：返回当前换绑验证码凭证绑定的签发手机号

void ProfileController::load(const QString& sessionId) {
    if (_state == State::Loading && sessionId == _session_id) {
        return;
    }

    ++_generation;
    _session_id = sessionId;
    _profile = {};
    _refresh_failed = false;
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
} // retry：使用保留的内存 Session 重试普通读取或自动刷新失败

void ProfileController::clear() {
    ++_generation;
    ++_edit_generation;
    _session_id.clear();
    _profile = {};
    _refresh_failed = false;
    _edit_operation = EditOperation::None;
    _edit_state = EditState::Idle;
    _edit_message.clear();
    _edit_message_is_error = false;
    _current_phone.clear();
    clearPhoneCredential(true);
    setState(State::Idle, QStringLiteral("等待实时鉴权后加载个人资料"));
    emit editStateChanged();
} // clear：作废全部回调并清除跨账号资料、Session 和手机号敏感上下文

void ProfileController::submitNickname(const QString& nickname) {
    if (isEditBusy()) {
        return;
    }
    if (!isNicknameValid(nickname)) {
        setEditFailure(EditOperation::Nickname, QStringLiteral(
            "昵称需为 3～15 位字母、数字、下划线或连字符"));
        return;
    }

    quint64 generation = 0;
    if (!beginEdit(EditOperation::Nickname,
                   QStringLiteral("正在修改昵称……"), &generation)) {
        return;
    }
    const QString submitted = nickname;
    QPointer<ProfileController> self(this);
    _service->setNickname(
        _session_id, submitted,
        [self, generation, submitted](ProfileMutationResult result) mutable {
            if (self != nullptr) {
                self->finishMutation(
                    generation, EditOperation::Nickname, std::move(result),
                    QStringLiteral("昵称修改成功"),
                    [submitted](UserProfile& profile) {
                        profile.nickname = submitted;
                    });
            }
        });
} // submitNickname：校验昵称并在成功响应后更新本地字段与触发权威重查

void ProfileController::submitDescription(const QString& description) {
    if (isEditBusy()) {
        return;
    }
    if (!isDescriptionValid(description)) {
        setEditFailure(EditOperation::Description,
                       QStringLiteral("个性签名不能超过 64 个字符"));
        return;
    }

    quint64 generation = 0;
    if (!beginEdit(EditOperation::Description,
                   QStringLiteral("正在修改个性签名……"), &generation)) {
        return;
    }
    const QString submitted = description;
    QPointer<ProfileController> self(this);
    _service->setDescription(
        _session_id, submitted,
        [self, generation, submitted](ProfileMutationResult result) mutable {
            if (self != nullptr) {
                self->finishMutation(
                    generation, EditOperation::Description, std::move(result),
                    QStringLiteral("个性签名修改成功"),
                    [submitted](UserProfile& profile) {
                        profile.description = submitted;
                    });
            }
        });
} // submitDescription：允许空签名并限制 Unicode 码点后异步提交修改

void ProfileController::submitAvatar(QByteArray avatar) {
    if (isEditBusy()) {
        return;
    }
    if (avatar.isEmpty() || avatar.size() > kMaximumAvatarBytes) {
        setEditFailure(EditOperation::Avatar,
                       QStringLiteral("头像必须非空且不超过 2 MiB"));
        return;
    }

    quint64 generation = 0;
    if (!beginEdit(EditOperation::Avatar,
                   QStringLiteral("正在上传头像……"), &generation)) {
        return;
    }
    const QByteArray submitted = avatar;
    QPointer<ProfileController> self(this);
    _service->setAvatar(
        _session_id, submitted,
        [self, generation, submitted](ProfileMutationResult result) mutable {
            if (self != nullptr) {
                self->finishMutation(
                    generation, EditOperation::Avatar, std::move(result),
                    QStringLiteral("头像修改成功"),
                    [submitted](UserProfile& profile) {
                        profile.avatar = submitted;
                    });
            }
        });
} // submitAvatar：在非空和 2 MiB 边界内提交原始头像字节并成功后更新预览

void ProfileController::updatePhoneNumber(const QString& phone) {
    if (_current_phone == phone) {
        return;
    }
    _current_phone = phone;
    if (!_issued_phone.isEmpty() && _issued_phone != _current_phone) {
        clearPhoneCredential(true);
    }
    if (_edit_state == EditState::Submitting
        && _edit_operation == EditOperation::PhoneCode) {
        ++_edit_generation;
        setEditFailure(EditOperation::PhoneCode,
                       QStringLiteral("手机号已改变，请重新获取验证码"));
        return;
    }
    emit editStateChanged();
} // updatePhoneNumber：手机号改变时作废旧凭证和验证码签发迟到响应

void ProfileController::requestPhoneCode(const QString& phone) {
    if (isEditBusy()) {
        return;
    }
    updatePhoneNumber(phone);
    if (!isPhoneValid(phone)) {
        setEditFailure(EditOperation::PhoneCode,
                       QStringLiteral("请输入有效的 11 位手机号"));
        return;
    }
    if (_phone_code_cooldown > 0) {
        setEditFailure(EditOperation::PhoneCode,
                       QStringLiteral("请等待倒计时结束后再获取验证码"));
        return;
    }

    quint64 generation = 0;
    if (!beginEdit(EditOperation::PhoneCode,
                   QStringLiteral("正在获取换绑验证码……"), &generation)) {
        return;
    }
    QPointer<ProfileController> self(this);
    _service->requestProfilePhoneCode(
        phone, [self, generation, phone](PhoneCodeResult result) mutable {
            if (self != nullptr) {
                self->finishPhoneCodeRequest(
                    generation, phone, std::move(result));
            }
        });
} // requestPhoneCode：校验新手机号并在明确签发成功后保存绑定凭证和启动冷却

void ProfileController::submitPhone(const QString& phone,
                                    const QString& verifyCode) {
    if (isEditBusy()) {
        return;
    }
    updatePhoneNumber(phone);
    if (!isPhoneValid(phone)) {
        setEditFailure(EditOperation::Phone,
                       QStringLiteral("请输入有效的 11 位手机号"));
        return;
    }
    if (!isVerifyCodeValid(verifyCode)) {
        setEditFailure(EditOperation::Phone,
                       QStringLiteral("验证码需为 4 位数字"));
        return;
    }
    if (!hasPhoneCredential() || phone != _issued_phone) {
        setEditFailure(EditOperation::Phone,
                       QStringLiteral("请先为当前手机号获取验证码"));
        return;
    }

    quint64 generation = 0;
    if (!beginEdit(EditOperation::Phone,
                   QStringLiteral("正在换绑手机号……"), &generation)) {
        return;
    }
    const QString submittedPhone = phone;
    QPointer<ProfileController> self(this);
    _service->setPhone(
        _session_id, submittedPhone, _verify_code_id, verifyCode,
        [self, generation, submittedPhone](ProfileMutationResult result) mutable {
            if (self != nullptr) {
                self->finishMutation(
                    generation, EditOperation::Phone, std::move(result),
                    QStringLiteral("手机号换绑成功"),
                    [submittedPhone](UserProfile& profile) {
                        profile.phone = submittedPhone;
                    });
            }
        });
} // submitPhone：校验新手机号与绑定凭证并在换绑成功后更新本地手机号

bool ProfileController::isNicknameValid(const QString& nickname) {
    if (nickname.size() < 3 || nickname.size() > 15) {
        return false;
    }
    for (const QChar character : nickname) {
        if (!IsAsciiLetterOrDigit(character)
            && character != QLatin1Char('_') && character != QLatin1Char('-')) {
            return false;
        }
    }
    return true;
} // isNicknameValid：按服务器规则校验昵称长度和 ASCII 字符集合

bool ProfileController::isPhoneValid(const QString& phone) {
    if (phone.size() != 11 || phone.at(0) != QLatin1Char('1')
        || phone.at(1) < QLatin1Char('3')
        || phone.at(1) > QLatin1Char('9')) {
        return false;
    }
    for (const QChar character : phone) {
        if (character < QLatin1Char('0') || character > QLatin1Char('9')) {
            return false;
        }
    }
    return true;
} // isPhoneValid：按服务器规则校验课程约定的十一位手机号

bool ProfileController::isVerifyCodeValid(const QString& verifyCode) {
    if (verifyCode.size() != 4) {
        return false;
    }
    for (const QChar character : verifyCode) {
        if (character < QLatin1Char('0') || character > QLatin1Char('9')) {
            return false;
        }
    }
    return true;
} // isVerifyCodeValid：校验手机号换绑验证码严格为四位 ASCII 数字

bool ProfileController::isDescriptionValid(const QString& description) {
    return description.toUcs4().size() <= kMaximumDescriptionCodePoints;
} // isDescriptionValid：允许空签名并按 Unicode 码点限制最大长度

bool ProfileController::beginEdit(EditOperation operation,
                                  QString message,
                                  quint64* generation) {
    if (_service == nullptr || _session_id.isEmpty() || _state != State::Ready) {
        setEditFailure(operation, QStringLiteral("个人资料尚未就绪"));
        return false;
    }
    if (generation == nullptr) {
        setEditFailure(operation, QStringLiteral("资料编辑状态异常"));
        return false;
    }

    ++_generation;
    *generation = ++_edit_generation;
    _refresh_failed = false;
    _edit_operation = operation;
    _edit_state = EditState::Submitting;
    _edit_message = std::move(message);
    _edit_message_is_error = false;
    emit editStateChanged();
    return true;
} // beginEdit：验证就绪上下文、隔离旧刷新并进入指定字段的提交状态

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
    _refresh_failed = false;
    setState(State::Ready, QStringLiteral("个人资料已加载"));
} // complete：只接受当前代次结果并校验必要身份字段后更新资料状态

void ProfileController::finishMutation(quint64 generation,
                                       EditOperation operation,
                                       ProfileMutationResult result,
                                       QString successMessage,
                                       ProfilePatch patch) {
    if (generation != _edit_generation
        || _edit_state != EditState::Submitting
        || _edit_operation != operation) {
        return;
    }
    if (!result.isOk()) {
        setEditFailure(operation, result.error.message.isEmpty()
            ? QStringLiteral("资料修改失败，请稍后重试")
            : std::move(result.error.message));
        return;
    }

    if (operation == EditOperation::Phone) {
        clearPhoneCredential(false);
    }
    if (patch) {
        patch(_profile);
    }
    _edit_state = EditState::Succeeded;
    _edit_message = std::move(successMessage);
    _edit_message_is_error = false;
    emit stateChanged();
    emit editStateChanged();
    refreshAfterMutation();
} // finishMutation：只在当前修改成功后应用本地字段并启动非阻塞权威重查

void ProfileController::finishPhoneCodeRequest(quint64 generation,
                                               QString requestedPhone,
                                               PhoneCodeResult result) {
    if (generation != _edit_generation
        || _edit_state != EditState::Submitting
        || _edit_operation != EditOperation::PhoneCode) {
        return;
    }
    if (!result.isOk()) {
        setEditFailure(EditOperation::PhoneCode,
                       result.error.message.isEmpty()
                           ? QStringLiteral("验证码请求失败，请稍后重试")
                           : std::move(result.error.message));
        return;
    }
    if (result.verifyCodeId.isEmpty()) {
        setEditFailure(EditOperation::PhoneCode,
                       QStringLiteral("验证码响应缺少凭证 ID"));
        return;
    }

    _issued_phone = std::move(requestedPhone);
    _verify_code_id = std::move(result.verifyCodeId);
    _phone_code_cooldown = 60;
    _cooldown_timer->start();
    _edit_state = EditState::Succeeded;
    _edit_message = QStringLiteral("验证码已发送，请在 5 分钟内使用");
    _edit_message_is_error = false;
    emit editStateChanged();
} // finishPhoneCodeRequest：仅接受当前非空凭证并绑定签发手机号与启动六十秒冷却

void ProfileController::refreshAfterMutation() {
    if (_service == nullptr || _session_id.isEmpty()) {
        return;
    }
    const quint64 generation = ++_generation;
    QPointer<ProfileController> self(this);
    _service->fetchCurrentProfile(
        _session_id,
        [self, generation](ProfileResult result) mutable {
            if (self != nullptr) {
                self->completeRefresh(generation, std::move(result));
            }
        });
} // refreshAfterMutation：修改成功后保持本地可见资料并异步查询权威完整资料

void ProfileController::completeRefresh(quint64 generation,
                                        ProfileResult result) {
    if (generation != _generation || _state != State::Ready) {
        return;
    }
    if (!result.isOk() || result.profile.userId.isEmpty()
        || result.profile.nickname.isEmpty()) {
        _refresh_failed = true;
        _status_text = QStringLiteral("个人资料已更新，但自动刷新失败");
        _edit_message = QStringLiteral("修改成功，资料刷新失败，可重新加载");
        _edit_message_is_error = false;
        emit stateChanged();
        emit editStateChanged();
        return;
    }

    _profile = std::move(result.profile);
    _refresh_failed = false;
    _status_text = QStringLiteral("个人资料已加载");
    _edit_message = QStringLiteral("修改成功，资料已刷新");
    _edit_message_is_error = false;
    emit stateChanged();
    emit editStateChanged();
} // completeRefresh：用权威资料覆盖本地值或保留写成功结果并开放人工重试

void ProfileController::setState(State state, QString statusText) {
    _state = state;
    _status_text = std::move(statusText);
    emit stateChanged();
} // setState：同步更新资料读取状态与提示文本并通知页面刷新

void ProfileController::setEditFailure(EditOperation operation,
                                       QString message) {
    if (_state == State::Ready) {
        ++_generation;
    }
    _edit_operation = operation;
    _edit_state = EditState::Failed;
    _edit_message = std::move(message);
    _edit_message_is_error = true;
    emit editStateChanged();
} // setEditFailure：记录具体字段的编辑错误且不改变当前成功资料

void ProfileController::clearPhoneCredential(bool clearCooldown) {
    _issued_phone.clear();
    _verify_code_id.clear();
    if (clearCooldown) {
        _phone_code_cooldown = 0;
        _cooldown_timer->stop();
    }
} // clearPhoneCredential：清除手机号凭证并按调用方决定是否结束本地冷却

} // namespace im::qt
