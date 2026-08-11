#include "im/user/user_service_impl.h"

#include "im/id/uuid.h"
#include "im/logging/logger.h"

#include <brpc/closure_guard.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace im::user {
namespace {

constexpr std::size_t kMinimumNicknameLength = 3U;
constexpr std::size_t kMaximumNicknameLength = 15U;
constexpr std::size_t kMinimumPasswordLength = 6U;
constexpr std::size_t kMaximumPasswordLength = 15U;

bool IsAsciiLetterOrDigit(char value) {
    const auto character = static_cast<unsigned char>(value);
    return character <= 0x7FU && std::isalnum(character) != 0;
} // IsAsciiLetterOrDigit：判断字符是否为用户名和密码允许的 ASCII 字母或数字

bool IsNicknameCharacterValid(char character) {
    return IsAsciiLetterOrDigit(character) ||
        character == '_' || character == '-';
} // IsNicknameCharacterValid：判断字符是否属于课程允许的昵称字符集合

bool IsNicknameValid(std::string_view nickname) {
    if (nickname.size() < kMinimumNicknameLength ||
        nickname.size() > kMaximumNicknameLength) {
        return false;
    }

    return std::all_of(nickname.begin(), nickname.end(), IsNicknameCharacterValid);
} // IsNicknameValid：校验昵称长度为 3 到 15 且仅含字母、数字、下划线或连字符

bool IsPasswordValid(std::string_view password) {
    if (password.size() < kMinimumPasswordLength ||
        password.size() > kMaximumPasswordLength) {
        return false;
    }

    return std::all_of(password.begin(), password.end(), IsAsciiLetterOrDigit);
} // IsPasswordValid：校验密码长度为 6 到 15 且仅含 ASCII 字母或数字

void SetFailure(
    const std::string& request_id,
    std::string_view error_message,
    bite_im::UserRegisterRsp* response) {
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message.data(), error_message.size());
} // SetFailure：统一填写用户名注册失败响应并保留请求标识

void SetLoginFailure(
    const std::string& request_id,
    std::string_view error_message,
    bite_im::UserLoginRsp* response) {
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message.data(), error_message.size());
    response->clear_login_session_id();
} // SetLoginFailure：统一填写用户名登录失败响应并清空会话标识

} // namespace

UserServiceImpl::UserServiceImpl(
    std::shared_ptr<UserRepository> repository,
    std::shared_ptr<UserIndexWriter> user_index_writer,
    std::shared_ptr<UserLoginState> user_login_state,
    std::shared_ptr<PasswordHasher> password_hasher)
    : _repository(std::move(repository)),
      _user_index_writer(std::move(user_index_writer)),
      _user_login_state(std::move(user_login_state)),
      _password_hasher(std::move(password_hasher)) {
    if (_repository == nullptr) {
        throw std::invalid_argument("user repository must not be null");
    }
    if (_user_index_writer == nullptr) {
        throw std::invalid_argument("user index writer must not be null");
    }
    if (_user_login_state == nullptr) {
        throw std::invalid_argument("user login state must not be null");
    }
    if (_password_hasher == nullptr) {
        _password_hasher = std::make_shared<PasswordHasher>();
    }
} // UserServiceImpl：绑定用户仓储、索引、登录状态与密码处理器并补全安全默认实现

void UserServiceImpl::UserRegister(
    google::protobuf::RpcController* controller,
    const bite_im::UserRegisterReq* request,
    bite_im::UserRegisterRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);

    if (!IsNicknameValid(request->nickname())) {
        SetFailure(request->request_id(), "用户名格式不合法", response);
        IM_LOG_WARN("注册请求 {} 的用户名格式不合法", request->request_id());
        return;
    }

    if (!IsPasswordValid(request->password())) {
        SetFailure(request->request_id(), "密码格式不合法", response);
        IM_LOG_WARN("注册请求 {} 的密码格式不合法", request->request_id());
        return;
    }

    const auto nickname_result = _repository->CheckNickname(request->nickname());
    if (nickname_result == NicknameLookupResult::already_exists) {
        SetFailure(request->request_id(), "用户名已存在", response);
        IM_LOG_WARN("注册请求 {} 的用户名已存在", request->request_id());
        return;
    }
    if (nickname_result == NicknameLookupResult::storage_error) {
        SetFailure(request->request_id(), "注册服务暂不可用", response);
        IM_LOG_ERROR("注册请求 {} 预查询用户名时存储故障", request->request_id());
        return;
    }

    const auto password_value = _password_hasher->Hash(request->password());
    if (!password_value.has_value()) {
        SetFailure(request->request_id(), "注册服务暂不可用", response);
        IM_LOG_ERROR("注册请求 {} 生成密码表示失败", request->request_id());
        return;
    }

    const std::string user_id = im::id::Uuid();
    const auto create_result = _repository->CreateUser(
        user_id, request->nickname(), *password_value);
    if (create_result == CreateUserResult::already_exists) {
        SetFailure(request->request_id(), "用户名已存在", response);
        IM_LOG_WARN("注册请求 {} 在持久化阶段检测到用户名冲突", request->request_id());
        return;
    }
    if (create_result == CreateUserResult::storage_error) {
        SetFailure(request->request_id(), "注册服务暂不可用", response);
        IM_LOG_ERROR("注册请求 {} 持久化用户时存储故障", request->request_id());
        return;
    }

    bool indexed = false;
    try {
        indexed = _user_index_writer->AppendData(
            user_id, "", request->nickname(), "", "");
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "注册请求 {} 的 MySQL 用户已创建，但同步 Elasticsearch 异常: {}",
            request->request_id(),
            exception.what());
    } catch (...) {
        IM_LOG_ERROR(
            "注册请求 {} 的 MySQL 用户已创建，但同步 Elasticsearch 发生未知异常",
            request->request_id());
    }
    if (!indexed) {
        IM_LOG_ERROR(
            "注册请求 {} 的 MySQL 用户 {} 已创建，但 Elasticsearch 索引待后续补偿",
            request->request_id(),
            user_id);
    }

    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
    IM_LOG_INFO("注册请求 {} 已完成", request->request_id());
} // UserRegister：持久化注册用户并按 MySQL 权威语义尽力同步 Elasticsearch 索引

void UserServiceImpl::UserLogin(
    google::protobuf::RpcController* controller,
    const bite_im::UserLoginReq* request,
    bite_im::UserLoginRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);

    if (!IsNicknameValid(request->nickname()) ||
        !IsPasswordValid(request->password())) {
        SetLoginFailure(request->request_id(), "用户名或密码错误", response);
        IM_LOG_WARN("登录请求 {} 的凭据格式不合法", request->request_id());
        return;
    }

    UserAuthRecord auth_record;
    const auto lookup_result =
        _repository->FindAuthByNickname(request->nickname(), &auth_record);
    if (lookup_result == UserAuthLookupResult::storage_error) {
        SetLoginFailure(request->request_id(), "登录服务暂不可用", response);
        IM_LOG_ERROR("登录请求 {} 查询用户时存储故障", request->request_id());
        return;
    }
    if (lookup_result == UserAuthLookupResult::not_found ||
        !_password_hasher->Verify(request->password(), auth_record.password_value)) {
        SetLoginFailure(request->request_id(), "用户名或密码错误", response);
        IM_LOG_WARN("登录请求 {} 的用户名或密码不匹配", request->request_id());
        return;
    }

    const std::string session_id = im::id::Uuid();
    const auto login_result =
        _user_login_state->CreateLogin(auth_record.user_id, session_id);
    if (login_result == CreateLoginResult::already_online) {
        SetLoginFailure(request->request_id(), "用户已在其他地方登录", response);
        IM_LOG_WARN("登录请求 {} 对应用户已经在线", request->request_id());
        return;
    }
    if (login_result == CreateLoginResult::storage_error) {
        SetLoginFailure(request->request_id(), "登录服务暂不可用", response);
        IM_LOG_ERROR("登录请求 {} 创建 Redis 登录状态失败", request->request_id());
        return;
    }

    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
    response->set_login_session_id(session_id);
    IM_LOG_INFO("登录请求 {} 已完成", request->request_id());
} // UserLogin：校验密码摘要并通过原子在线抢占创建可信登录会话

} // namespace im::user
