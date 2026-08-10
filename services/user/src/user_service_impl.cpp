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

} // namespace

UserServiceImpl::UserServiceImpl(
    std::shared_ptr<UserRepository> repository,
    std::shared_ptr<PasswordHasher> password_hasher)
    : _repository(std::move(repository)),
      _password_hasher(std::move(password_hasher)) {
    if (_repository == nullptr) {
        throw std::invalid_argument("user repository must not be null");
    }
    if (_password_hasher == nullptr) {
        _password_hasher = std::make_shared<PasswordHasher>();
    }
} // UserServiceImpl：绑定用户仓储和密码处理器并补全安全默认实现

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

    const auto create_result = _repository->CreateUser(
        im::id::Uuid(), request->nickname(), *password_value);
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

    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
    IM_LOG_INFO("注册请求 {} 已完成", request->request_id());
} // UserRegister：校验输入、预查询昵称、哈希密码并通过仓储持久化新用户

} // namespace im::user
