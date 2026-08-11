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
#include <unordered_set>
#include <utility>
#include <vector>

namespace im::user {
namespace {

constexpr std::size_t kMinimumNicknameLength = 3U;
constexpr std::size_t kMaximumNicknameLength = 15U;
constexpr std::size_t kMinimumPasswordLength = 6U;
constexpr std::size_t kMaximumPasswordLength = 15U;
constexpr std::size_t kMaximumDescriptionCodePoints = 64U;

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

bool IsUtf8TextWithinLimit(std::string_view text, std::size_t maximum_code_points) {
    std::size_t offset = 0U;
    std::size_t code_points = 0U;
    while (offset < text.size()) {
        const auto first = static_cast<unsigned char>(text[offset]);
        std::size_t length = 0U;
        unsigned int value = 0U;
        unsigned int minimum = 0U;
        if (first <= 0x7FU) {
            length = 1U;
            value = first;
        } else if ((first & 0xE0U) == 0xC0U) {
            length = 2U;
            value = first & 0x1FU;
            minimum = 0x80U;
        } else if ((first & 0xF0U) == 0xE0U) {
            length = 3U;
            value = first & 0x0FU;
            minimum = 0x800U;
        } else if ((first & 0xF8U) == 0xF0U) {
            length = 4U;
            value = first & 0x07U;
            minimum = 0x10000U;
        } else {
            return false;
        }

        if (offset + length > text.size()) {
            return false;
        }
        for (std::size_t index = 1U; index < length; ++index) {
            const auto continuation =
                static_cast<unsigned char>(text[offset + index]);
            if ((continuation & 0xC0U) != 0x80U) {
                return false;
            }
            value = (value << 6U) | (continuation & 0x3FU);
        }
        if (value < minimum || value > 0x10FFFFU ||
            (value >= 0xD800U && value <= 0xDFFFU)) {
            return false;
        }

        ++code_points;
        if (code_points > maximum_code_points) {
            return false;
        }
        offset += length;
    }
    return true;
} // IsUtf8TextWithinLimit：校验 UTF-8 结构并限制签名的 Unicode 码点数量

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

template <typename Response>
void SetProfileFailure(
    const std::string& request_id,
    std::string_view error_message,
    Response* response) {
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message.data(), error_message.size());
} // SetProfileFailure：统一填写资料查询或修改失败响应并保留请求标识

void FillUserInfo(
    const UserProfileRecord& profile,
    bite_im::UserInfo* user_info) {
    user_info->set_user_id(profile.user_id);
    user_info->set_nickname(profile.nickname);
    user_info->set_description(profile.description);
    user_info->set_phone(profile.phone);
    user_info->clear_avatar();
} // FillUserInfo：把资料记录转换为当前元数据阶段的公共用户信息

void SyncProfileToIndex(
    const std::string& request_id,
    const UserProfileRecord& profile,
    const std::shared_ptr<UserIndexWriter>& writer) {
    static_cast<void>(request_id);
    bool indexed = false;
    try {
        indexed = writer->AppendData(
            profile.user_id,
            profile.phone,
            profile.nickname,
            profile.description,
            profile.avatar_id);
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "资料请求 {} 的 MySQL 修改已完成，但同步 Elasticsearch 异常: {}",
            request_id,
            exception.what());
    } catch (...) {
        IM_LOG_ERROR(
            "资料请求 {} 的 MySQL 修改已完成，但同步 Elasticsearch 发生未知异常",
            request_id);
    }
    if (!indexed) {
        IM_LOG_ERROR(
            "资料请求 {} 的 MySQL 用户 {} 已修改，但 Elasticsearch 索引待后续补偿",
            request_id,
            profile.user_id);
    }
} // SyncProfileToIndex：按 MySQL 权威语义尽力覆盖 Elasticsearch 用户资料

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

void UserServiceImpl::GetUserInfo(
    google::protobuf::RpcController* controller,
    const bite_im::GetUserInfoReq* request,
    bite_im::GetUserInfoRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    response->clear_user_info();

    if (!request->has_user_id() || request->user_id().empty()) {
        SetProfileFailure(request->request_id(), "用户身份无效", response);
        IM_LOG_WARN("资料查询请求 {} 缺少可信用户 ID", request->request_id());
        return;
    }

    UserProfileRecord profile;
    const auto result = _repository->FindProfileById(request->user_id(), &profile);
    if (result == UserProfileLookupResult::not_found) {
        SetProfileFailure(request->request_id(), "未找到用户信息", response);
        return;
    }
    if (result == UserProfileLookupResult::storage_error) {
        SetProfileFailure(request->request_id(), "资料服务暂不可用", response);
        IM_LOG_ERROR("资料查询请求 {} 读取 MySQL 失败", request->request_id());
        return;
    }

    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
    FillUserInfo(profile, response->mutable_user_info());
} // GetUserInfo：按网关注入的可信用户 ID 返回单个资料元数据

void UserServiceImpl::GetMultiUserInfo(
    google::protobuf::RpcController* controller,
    const bite_im::GetMultiUserInfoReq* request,
    bite_im::GetMultiUserInfoRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    response->clear_users_info();

    std::vector<std::string> user_ids;
    user_ids.reserve(static_cast<std::size_t>(request->users_id_size()));
    std::unordered_set<std::string> seen_user_ids;
    for (const auto& user_id : request->users_id()) {
        if (user_id.empty()) {
            SetProfileFailure(request->request_id(), "用户ID不合法", response);
            return;
        }
        if (seen_user_ids.insert(user_id).second) {
            user_ids.push_back(user_id);
        }
    }

    std::vector<UserProfileRecord> profiles;
    const auto result = _repository->FindProfilesByIds(user_ids, &profiles);
    if (result == UserProfileLookupResult::not_found) {
        SetProfileFailure(request->request_id(), "部分用户信息不存在", response);
        return;
    }
    if (result == UserProfileLookupResult::storage_error) {
        SetProfileFailure(request->request_id(), "资料服务暂不可用", response);
        IM_LOG_ERROR("批量资料请求 {} 读取 MySQL 失败", request->request_id());
        return;
    }

    auto* users_info = response->mutable_users_info();
    users_info->clear();
    for (const auto& profile : profiles) {
        FillUserInfo(profile, &(*users_info)[profile.user_id]);
    }
    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
} // GetMultiUserInfo：去重用户 ID 后按 1A 严格全命中语义返回资料映射

void UserServiceImpl::SetUserNickname(
    google::protobuf::RpcController* controller,
    const bite_im::SetUserNicknameReq* request,
    bite_im::SetUserNicknameRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);

    if (!request->has_user_id() || request->user_id().empty()) {
        SetProfileFailure(request->request_id(), "用户身份无效", response);
        return;
    }
    if (!IsNicknameValid(request->nickname())) {
        SetProfileFailure(request->request_id(), "用户名格式不合法", response);
        return;
    }

    UserProfileRecord updated_profile;
    const auto result = _repository->UpdateNickname(
        request->user_id(), request->nickname(), &updated_profile);
    if (result == UserProfileUpdateResult::not_found) {
        SetProfileFailure(request->request_id(), "未找到用户信息", response);
        return;
    }
    if (result == UserProfileUpdateResult::already_exists) {
        SetProfileFailure(request->request_id(), "用户名已存在", response);
        return;
    }
    if (result == UserProfileUpdateResult::storage_error) {
        SetProfileFailure(request->request_id(), "资料服务暂不可用", response);
        IM_LOG_ERROR("昵称修改请求 {} 更新 MySQL 失败", request->request_id());
        return;
    }

    SyncProfileToIndex(request->request_id(), updated_profile, _user_index_writer);
    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
} // SetUserNickname：字段级修改唯一昵称并按 2A 尽力同步 Elasticsearch

void UserServiceImpl::SetUserDescription(
    google::protobuf::RpcController* controller,
    const bite_im::SetUserDescriptionReq* request,
    bite_im::SetUserDescriptionRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);

    if (!request->has_user_id() || request->user_id().empty()) {
        SetProfileFailure(request->request_id(), "用户身份无效", response);
        return;
    }
    if (!IsUtf8TextWithinLimit(
            request->description(), kMaximumDescriptionCodePoints)) {
        SetProfileFailure(request->request_id(), "用户签名格式不合法", response);
        return;
    }

    UserProfileRecord updated_profile;
    const auto result = _repository->UpdateDescription(
        request->user_id(), request->description(), &updated_profile);
    if (result == UserProfileUpdateResult::not_found) {
        SetProfileFailure(request->request_id(), "未找到用户信息", response);
        return;
    }
    if (result != UserProfileUpdateResult::updated) {
        SetProfileFailure(request->request_id(), "资料服务暂不可用", response);
        IM_LOG_ERROR("签名修改请求 {} 更新 MySQL 失败", request->request_id());
        return;
    }

    SyncProfileToIndex(request->request_id(), updated_profile, _user_index_writer);
    response->set_request_id(request->request_id());
    response->set_success(true);
    response->clear_errmsg();
} // SetUserDescription：校验 UTF-8 签名并按 2A 尽力同步 Elasticsearch

} // namespace im::user
