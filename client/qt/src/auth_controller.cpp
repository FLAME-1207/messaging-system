#include "im/qt/auth_controller.h"

#include <QChar>
#include <QPointer>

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
      _service(service) {
} // AuthController：保存可替换认证服务并初始化登录空闲状态

AuthController::Mode AuthController::mode() const {
    return _mode;
} // mode：返回当前表单处于登录还是注册模式

bool AuthController::isBusy() const {
    return _busy;
} // isBusy：判断当前是否已有认证请求正在等待结果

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
    if (_busy) {
        return;
    }
    _mode = _mode == Mode::Login ? Mode::Register : Mode::Login;
    _message.clear();
    _message_is_error = false;
    emit stateChanged();
} // toggleMode：在空闲时切换登录注册模式并清理旧提示

void AuthController::invalidateSession(QString message) {
    _session_id.clear();
    _mode = Mode::Login;
    _message = std::move(message);
    _message_is_error = true;
    emit stateChanged();
} // invalidateSession：清除已失效的内存 Session 并恢复带错误提示的登录状态

void AuthController::submit(const QString& nickname,
                            const QString& password,
                            const QString& confirmation) {
    if (_busy) {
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
    _busy = true;
    _message = submittedMode == Mode::Login
        ? QStringLiteral("正在登录……")
        : QStringLiteral("正在注册……");
    _message_is_error = false;
    emit stateChanged();

    QPointer<AuthController> self(this);
    auto callback = [self, submittedMode](AuthResult result) mutable {
        if (self != nullptr) {
            self->finishRequest(std::move(result), submittedMode);
        }
    };
    if (submittedMode == Mode::Login) {
        _service->login(nickname, password, std::move(callback));
    } else {
        _service->registerUser(nickname, password, std::move(callback));
    }
} // submit：校验表单、阻止重复提交并异步调用当前模式对应的认证接口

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

void AuthController::setValidationError(QString message) {
    _message = std::move(message);
    _message_is_error = true;
    emit stateChanged();
} // setValidationError：保存本地校验错误并通知页面刷新

void AuthController::finishRequest(AuthResult result, Mode submittedMode) {
    if (!_busy) {
        return;
    }
    _busy = false;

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
        _session_id = std::move(result.sessionId);
        _message.clear();
        _message_is_error = false;
        emit stateChanged();
        emit authenticated(_session_id);
        return;
    }

    _mode = Mode::Login;
    _message = QStringLiteral("注册成功，请使用新账号登录");
    _message_is_error = false;
    emit registrationSucceeded();
    emit stateChanged();
} // finishRequest：按登录或注册结果恢复空闲状态并只在登录成功时保存 Session

} // namespace im::qt
