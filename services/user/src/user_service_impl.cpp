#include "im/user/user_service_impl.h"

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
    im::rpc::user::UserRegisterRsp* response) {
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message.data(), error_message.size());
} // SetFailure：统一填写用户名注册失败响应并保留请求标识

} // namespace

UserServiceImpl::UserServiceImpl(std::shared_ptr<UserRepository> repository)
    : repository_(std::move(repository)) {
    if (repository_ == nullptr) {
        throw std::invalid_argument("user repository must not be null");
    }
} // UserServiceImpl：绑定用户仓储并拒绝缺失仓储的无效服务实例

void UserServiceImpl::UserRegister(
    google::protobuf::RpcController* controller,
    const im::rpc::user::UserRegisterReq* request,
    im::rpc::user::UserRegisterRsp* response,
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

    if (repository_->InsertNickname(request->nickname()) ==
        InsertNicknameResult::already_exists) {
        SetFailure(request->request_id(), "用户名已存在", response);
        IM_LOG_WARN("注册请求 {} 的用户名已存在", request->request_id());
        return;
    }

    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
    IM_LOG_INFO("注册请求 {} 已完成", request->request_id());
} // UserRegister：校验用户名和密码并通过仓储完成用户名注册

} // namespace im::user
