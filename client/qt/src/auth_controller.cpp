#include "im/qt/auth_controller.h"

#include <QChar>
#include <QPointer>
#include <QTimer>

#include <utility>

namespace {

bool IsAsciiLetterOrDigit(QChar character) {
    const ushort value = character.unicode();
    return (value >= 'a' && value <= 'z')
        || (value >= 'A' && value <= 'Z')
        || (value >= '0' && value <= '9');
} // IsAsciiLetterOrDigit：判断字符是否为服务器允许的 ASCII 字母或数字

} // namespace

namespace im::qt {

AuthController::AuthController(AuthService* service, QObject* parent)
    : QObject(parent),
      _service(service),
      _cooldown_timer(new QTimer(this)) {
    _cooldown_timer->setInterval(1000);
    connect(_cooldown_timer, &QTimer::timeout, this, [this]() {
        if (_phone_code_cooldown > 0) {
            --_phone_code_cooldown;
        }
        if (_phone_code_cooldown == 0) {
            _cooldown_timer->stop();
        }
        emit stateChanged();
    }); // timeout：每秒递减本地冷却并在归零时停止计时器
} // AuthController：保存可替换认证服务并初始化登录空闲状态

AuthController::Mode AuthController::mode() const {
    return _mode;
} // mode：返回当前表单处于登录还是注册模式

AuthController::Method AuthController::method() const {
    return _method;
} // method：返回当前使用用户名还是手机号认证

bool AuthController::isBusy() const {
    return _operation != Operation::None;
} // isBusy：判断当前是否已有认证请求正在等待结果

bool AuthController::isRequestingPhoneCode() const {
    return _operation == Operation::RequestingCode;
} // isRequestingPhoneCode：判断当前在途请求是否为验证码签发

int AuthController::phoneCodeCooldown() const {
    return _phone_code_cooldown;
} // phoneCodeCooldown：返回当前手机号再次申请验证码前的剩余秒数

bool AuthController::hasPhoneCredential() const {
    return !_issued_phone.isEmpty() && !_verify_code_id.isEmpty();
} // hasPhoneCredential：判断本地是否保存了与手机号绑定的非空验证码凭证

const QString& AuthController::issuedPhone() const {
    return _issued_phone;
} // issuedPhone：返回当前验证码凭证实际绑定的签发手机号

const QString& AuthController::message() const {
    return _message;
} // message：返回当前要展示给用户的提示文本

bool AuthController::messageIsError() const {
    return _message_is_error;
} // messageIsError：判断当前提示是否属于错误信息

const QString& AuthController::sessionId() const {
    return _session_id;
} // sessionId：返回仅保存在进程内存中的登录 Session

void AuthController::toggleMode() {
    if (isBusy()) {
        return;
    }
    _mode = _mode == Mode::Login ? Mode::Register : Mode::Login;
    _message.clear();
    _message_is_error = false;
    emit stateChanged();
} // toggleMode：在空闲时切换登录注册模式并清理旧提示

void AuthController::toggleMethod() {
    if (isBusy()) {
        return;
    }
    _method = _method == Method::Username ? Method::Phone : Method::Username;
    _message.clear();
    _message_is_error = false;
    emit stateChanged();
} // toggleMethod：在空闲时切换用户名与手机号认证并保留通用手机号凭证

void AuthController::updatePhoneNumber(const QString& phone) {
    if (_current_phone == phone) {
        return;
    }
    _current_phone = phone;
    if (!_issued_phone.isEmpty() && _current_phone != _issued_phone) {
        clearPhoneCredential(true);
    }
    if (isBusy()) {
        ++_request_generation;
        _operation = Operation::None;
        _message = QStringLiteral("手机号已改变，请重新发起请求");
        _message_is_error = true;
    }
    emit stateChanged();
} // updatePhoneNumber：跟踪当前手机号并在号码改变时立即作废旧凭证和迟到请求

void AuthController::requestPhoneCode(const QString& phone) {
    if (isBusy()) {
        return;
    }
    updatePhoneNumber(phone);
    if (!isPhoneValid(phone)) {
        setValidationError(QStringLiteral("请输入有效的 11 位手机号"));
        return;
    }
    if (_phone_code_cooldown > 0) {
        setValidationError(QStringLiteral("请等待倒计时结束后再获取验证码"));
        return;
    }
    if (_service == nullptr) {
        setValidationError(QStringLiteral("认证服务未初始化"));
        return;
    }

    const quint64 generation = ++_request_generation;
    _operation = Operation::RequestingCode;
    _message = QStringLiteral("正在获取验证码……");
    _message_is_error = false;
    emit stateChanged();

    QPointer<AuthController> self(this);
    _service->requestPhoneCode(
        phone, [self, phone, generation](PhoneCodeResult result) mutable {
            if (self != nullptr) {
                self->finishPhoneCodeRequest(
                    std::move(result), phone, generation);
            }
        });
} // requestPhoneCode：校验手机号、阻止冷却期重复请求并异步申请验证码凭证

void AuthController::invalidateSession(QString message) {
    ++_request_generation;
    _operation = Operation::None;
    _session_id.clear();
    _mode = Mode::Login;
    clearPhoneCredential(true);
    _message = std::move(message);
    _message_is_error = true;
    emit stateChanged();
} // invalidateSession：清除已失效的内存 Session 并恢复带错误提示的登录状态

void AuthController::signOut() {
    ++_request_generation;
    _operation = Operation::None;
    _session_id.clear();
    _mode = Mode::Login;
    clearPhoneCredential(true);
    _message = QStringLiteral("已退出登录");
    _message_is_error = false;
    emit stateChanged();
} // signOut：清除当前内存凭证并以普通提示恢复登录状态

void AuthController::submit(const QString& nickname,
                            const QString& password,
                            const QString& confirmation) {
    if (isBusy()) {
        return;
    }
    if (!isNicknameValid(nickname)) {
        setValidationError(QStringLiteral(
            "用户名需为 3～15 位字母、数字、下划线或连字符"));
        return;
    }
    if (!isPasswordValid(password)) {
        setValidationError(QStringLiteral("密码需为 6～15 位字母或数字"));
        return;
    }
    if (_mode == Mode::Register && password != confirmation) {
        setValidationError(QStringLiteral("两次输入的密码不一致"));
        return;
    }
    if (_service == nullptr) {
        setValidationError(QStringLiteral("认证服务未初始化"));
        return;
    }

    const Mode submittedMode = _mode;
    const quint64 generation = ++_request_generation;
    _operation = Operation::Submitting;
    _message = submittedMode == Mode::Login
        ? QStringLiteral("正在登录……")
        : QStringLiteral("正在注册……");
    _message_is_error = false;
    emit stateChanged();

    QPointer<AuthController> self(this);
    auto callback = [self, submittedMode, generation](AuthResult result) mutable {
        if (self != nullptr) {
            self->finishRequest(std::move(result), submittedMode,
                                Method::Username, generation);
        }
    };
    if (submittedMode == Mode::Login) {
        _service->login(nickname, password, std::move(callback));
    } else {
        _service->registerUser(nickname, password, std::move(callback));
    }
} // submit：校验表单、阻止重复提交并异步调用当前模式对应的认证接口

void AuthController::submitPhone(const QString& phone,
                                 const QString& verifyCode) {
    if (isBusy()) {
        return;
    }
    updatePhoneNumber(phone);
    if (!isPhoneValid(phone)) {
        setValidationError(QStringLiteral("请输入有效的 11 位手机号"));
        return;
    }
    if (!isVerifyCodeValid(verifyCode)) {
        setValidationError(QStringLiteral("验证码需为 4 位数字"));
        return;
    }
    if (!hasPhoneCredential() || phone != _issued_phone) {
        setValidationError(QStringLiteral("请先为当前手机号获取验证码"));
        return;
    }
    if (_service == nullptr) {
        setValidationError(QStringLiteral("认证服务未初始化"));
        return;
    }

    const Mode submittedMode = _mode;
    const quint64 generation = ++_request_generation;
    _operation = Operation::Submitting;
    _message = submittedMode == Mode::Login
        ? QStringLiteral("正在使用手机号登录……")
        : QStringLiteral("正在使用手机号注册……");
    _message_is_error = false;
    emit stateChanged();

    QPointer<AuthController> self(this);
    auto callback = [self, submittedMode, generation](AuthResult result) mutable {
        if (self != nullptr) {
            self->finishRequest(std::move(result), submittedMode,
                                Method::Phone, generation);
        }
    };
    if (submittedMode == Mode::Login) {
        _service->phoneLogin(phone, _verify_code_id, verifyCode,
                             std::move(callback));
    } else {
        _service->phoneRegister(phone, _verify_code_id, verifyCode,
                                std::move(callback));
    }
} // submitPhone：校验手机号与绑定凭证并调用当前模式对应的手机号接口

bool AuthController::isNicknameValid(const QString& nickname) {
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
} // isNicknameValid：按服务器规则校验用户名长度和 ASCII 字符范围

bool AuthController::isPasswordValid(const QString& password) {
    if (password.size() < 6 || password.size() > 15) {
        return false;
    }
    for (const QChar character : password) {
        if (!IsAsciiLetterOrDigit(character)) {
            return false;
        }
    }
    return true;
} // isPasswordValid：按服务器规则校验密码长度且仅允许 ASCII 字母或数字

bool AuthController::isPhoneValid(const QString& phone) {
    if (phone.size() != 11 || phone.at(0) != QLatin1Char('1')
        || phone.at(1) < QLatin1Char('3')
        || phone.at(1) > QLatin1Char('9')) {
        return false;
    }
    for (const QChar character : phone) {
        if (!character.isDigit() || character.unicode() > '9') {
            return false;
        }
    }
    return true;
} // isPhoneValid：按服务器规则校验 11 位中国大陆手机号格式

bool AuthController::isVerifyCodeValid(const QString& verifyCode) {
    if (verifyCode.size() != 4) {
        return false;
    }
    for (const QChar character : verifyCode) {
        if (!character.isDigit() || character.unicode() > '9') {
            return false;
        }
    }
    return true;
} // isVerifyCodeValid：按服务器规则校验验证码严格为 4 位 ASCII 数字

void AuthController::setValidationError(QString message) {
    _message = std::move(message);
    _message_is_error = true;
    emit stateChanged();
} // setValidationError：保存本地校验错误并通知页面刷新

void AuthController::clearPhoneCredential(bool clearCooldown) {
    _issued_phone.clear();
    _verify_code_id.clear();
    if (clearCooldown) {
        _phone_code_cooldown = 0;
        _cooldown_timer->stop();
    }
} // clearPhoneCredential：清除手机号凭证并按调用方决定是否同时结束本地冷却

void AuthController::finishPhoneCodeRequest(PhoneCodeResult result,
                                            const QString& requestedPhone,
                                            quint64 generation) {
    if (generation != _request_generation
        || _operation != Operation::RequestingCode) {
        return;
    }
    _operation = Operation::None;
    if (!result.isOk()) {
        _message = result.error.message.isEmpty()
            ? QStringLiteral("验证码请求失败，请稍后重试")
            : std::move(result.error.message);
        _message_is_error = true;
        emit stateChanged();
        return;
    }
    if (result.verifyCodeId.isEmpty()) {
        _message = QStringLiteral("验证码响应缺少凭证 ID");
        _message_is_error = true;
        emit stateChanged();
        return;
    }

    _issued_phone = requestedPhone;
    _verify_code_id = std::move(result.verifyCodeId);
    _phone_code_cooldown = 60;
    _cooldown_timer->start();
    _message = QStringLiteral("验证码已发送，请在 5 分钟内使用");
    _message_is_error = false;
    emit stateChanged();
} // finishPhoneCodeRequest：仅接受当前请求并在非空 ID 成功后绑定手机号和启动冷却

void AuthController::finishRequest(AuthResult result,
                                   Mode submittedMode,
                                   Method submittedMethod,
                                   quint64 generation) {
    if (generation != _request_generation
        || _operation != Operation::Submitting) {
        return;
    }
    _operation = Operation::None;

    if (!result.isOk()) {
        _message = result.error.message.isEmpty()
            ? QStringLiteral("请求失败，请稍后重试")
            : std::move(result.error.message);
        _message_is_error = true;
        emit stateChanged();
        return;
    }
    if (submittedMode == Mode::Login) {
        if (result.sessionId.isEmpty()) {
            _message = QStringLiteral("登录响应缺少 Session");
            _message_is_error = true;
            emit stateChanged();
            return;
        }
        if (submittedMethod == Method::Phone) {
            clearPhoneCredential(false);
        }
        _session_id = std::move(result.sessionId);
        _message.clear();
        _message_is_error = false;
        emit stateChanged();
        emit authenticated(_session_id);
        return;
    }

    if (submittedMethod == Method::Phone) {
        clearPhoneCredential(false);
    }
    _mode = Mode::Login;
    _message = submittedMethod == Method::Phone
        ? QStringLiteral("注册成功，请重新获取验证码后登录")
        : QStringLiteral("注册成功，请使用新账号登录");
    _message_is_error = false;
    emit registrationSucceeded();
    emit stateChanged();
} // finishRequest：按认证方式和模式处理结果并只在登录成功时保存统一 Session

} // namespace im::qt
