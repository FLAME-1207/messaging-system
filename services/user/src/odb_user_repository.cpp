#include "im/user/odb_user_repository.h"

#include "im/user/user.hxx"
#include "im/user/user_table.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace im::user {
namespace {

UserProfileRecord MakeProfileRecord(const User& user) {
    return UserProfileRecord{
        user.user_id(),
        user.nickname(),
        user.description(),
        user.phone(),
        user.avatar_id()};
} // MakeProfileRecord：把 ODB 用户实体转换为不泄漏持久化细节的资料记录

UserProfileUpdateResult MapMutationResult(UserMutationResult result) {
    switch (result) {
    case UserMutationResult::updated:
        return UserProfileUpdateResult::updated;
    case UserMutationResult::not_found:
        return UserProfileUpdateResult::not_found;
    case UserMutationResult::already_exists:
        return UserProfileUpdateResult::already_exists;
    case UserMutationResult::storage_error:
        return UserProfileUpdateResult::storage_error;
    }
    return UserProfileUpdateResult::storage_error;
} // MapMutationResult：把 ODB 表层修改结果映射为用户仓储业务结果

} // namespace

OdbUserRepository::OdbUserRepository(std::shared_ptr<UserTable> user_table)
    : _user_table(std::move(user_table)) {
    if (_user_table == nullptr) {
        throw std::invalid_argument("user table must not be null");
    }
} // OdbUserRepository：绑定用户表并拒绝缺失数据层的无效仓储实例

NicknameLookupResult OdbUserRepository::CheckNickname(const std::string& nickname) {
    std::shared_ptr<User> user;
    switch (_user_table->TrySelectByNickname(nickname, &user)) {
    case UserLookupResult::found:
        return NicknameLookupResult::already_exists;
    case UserLookupResult::not_found:
        return NicknameLookupResult::available;
    case UserLookupResult::storage_error:
        return NicknameLookupResult::storage_error;
    }
    return NicknameLookupResult::storage_error;
} // CheckNickname：通过 ODB 预查询昵称并保留数据库故障语义

CreateUserResult OdbUserRepository::CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) {
    auto user = std::make_shared<User>(user_id, nickname, password_value);
    if (_user_table->Insert(user)) {
        return CreateUserResult::created;
    }

    std::shared_ptr<User> conflicting_user;
    const auto lookup_result =
        _user_table->TrySelectByNickname(nickname, &conflicting_user);
    return lookup_result == UserLookupResult::found
        ? CreateUserResult::already_exists
        : CreateUserResult::storage_error;
} // CreateUser：持久化完整用户并在插入失败后复查昵称以识别唯一约束冲突

CreateUserResult OdbUserRepository::CreateUserByPhone(
    const std::string& user_id,
    const std::string& phone,
    UserProfileRecord* created_profile) {
    if (created_profile == nullptr) {
        return CreateUserResult::storage_error;
    }

    auto user = std::make_shared<User>(user_id, phone);
    if (_user_table->Insert(user)) {
        *created_profile = MakeProfileRecord(*user);
        return CreateUserResult::created;
    }

    std::shared_ptr<User> conflicting_user;
    const auto lookup_result =
        _user_table->TrySelectByPhone(phone, &conflicting_user);
    return lookup_result == UserLookupResult::found
        ? CreateUserResult::already_exists
        : CreateUserResult::storage_error;
} // CreateUserByPhone：持久化手机号用户并在插入失败后复查手机号唯一冲突

UserAuthLookupResult OdbUserRepository::FindAuthByNickname(
    const std::string& nickname,
    UserAuthRecord* auth_record) {
    if (auth_record == nullptr) {
        return UserAuthLookupResult::storage_error;
    }

    std::shared_ptr<User> user;
    switch (_user_table->TrySelectByNickname(nickname, &user)) {
    case UserLookupResult::found:
        if (user == nullptr) {
            return UserAuthLookupResult::storage_error;
        }
        auth_record->user_id = user->user_id();
        auth_record->password_value = user->password();
        return UserAuthLookupResult::found;
    case UserLookupResult::not_found:
        return UserAuthLookupResult::not_found;
    case UserLookupResult::storage_error:
        return UserAuthLookupResult::storage_error;
    }
    return UserAuthLookupResult::storage_error;
} // FindAuthByNickname：通过 ODB 按昵称读取登录校验所需的用户 ID 与密码表示

UserProfileLookupResult OdbUserRepository::FindProfileByPhone(
    const std::string& phone,
    UserProfileRecord* profile) {
    if (profile == nullptr) {
        return UserProfileLookupResult::storage_error;
    }

    std::shared_ptr<User> user;
    switch (_user_table->TrySelectByPhone(phone, &user)) {
    case UserLookupResult::found:
        if (user == nullptr) {
            return UserProfileLookupResult::storage_error;
        }
        *profile = MakeProfileRecord(*user);
        return UserProfileLookupResult::found;
    case UserLookupResult::not_found:
        return UserProfileLookupResult::not_found;
    case UserLookupResult::storage_error:
        return UserProfileLookupResult::storage_error;
    }
    return UserProfileLookupResult::storage_error;
} // FindProfileByPhone：通过 ODB 按手机号返回资料并保留缺失与故障语义

UserProfileLookupResult OdbUserRepository::FindProfileById(
    const std::string& user_id,
    UserProfileRecord* profile) {
    if (profile == nullptr) {
        return UserProfileLookupResult::storage_error;
    }

    std::shared_ptr<User> user;
    switch (_user_table->TrySelectById(user_id, &user)) {
    case UserLookupResult::found:
        if (user == nullptr) {
            return UserProfileLookupResult::storage_error;
        }
        *profile = MakeProfileRecord(*user);
        return UserProfileLookupResult::found;
    case UserLookupResult::not_found:
        return UserProfileLookupResult::not_found;
    case UserLookupResult::storage_error:
        return UserProfileLookupResult::storage_error;
    }
    return UserProfileLookupResult::storage_error;
} // FindProfileById：通过 ODB 按用户 ID 返回资料并保留缺失与故障语义

UserProfileLookupResult OdbUserRepository::FindProfilesByIds(
    const std::vector<std::string>& user_ids,
    std::vector<UserProfileRecord>* profiles) {
    if (profiles == nullptr) {
        return UserProfileLookupResult::storage_error;
    }
    profiles->clear();

    std::vector<User> users;
    switch (_user_table->TrySelectMultiUsers(user_ids, &users)) {
    case UserLookupResult::found:
        profiles->reserve(users.size());
        for (const auto& user : users) {
            profiles->push_back(MakeProfileRecord(user));
        }
        return UserProfileLookupResult::found;
    case UserLookupResult::not_found:
        return UserProfileLookupResult::not_found;
    case UserLookupResult::storage_error:
        return UserProfileLookupResult::storage_error;
    }
    return UserProfileLookupResult::storage_error;
} // FindProfilesByIds：参数化批量读取全部不同用户 ID 对应的资料记录

UserProfileUpdateResult OdbUserRepository::UpdateNickname(
    const std::string& user_id,
    const std::string& nickname,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::shared_ptr<User> updated_user;
    const auto result = _user_table->TryUpdateNickname(
        user_id, nickname, &updated_user);
    if (result == UserMutationResult::updated && updated_user != nullptr) {
        *updated_profile = MakeProfileRecord(*updated_user);
    }
    return MapMutationResult(result);
} // UpdateNickname：通过 ODB 乐观更新昵称并返回同步 Elasticsearch 所需的完整资料

UserProfileUpdateResult OdbUserRepository::UpdateDescription(
    const std::string& user_id,
    const std::string& description,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::shared_ptr<User> updated_user;
    const auto result = _user_table->TryUpdateDescription(
        user_id, description, &updated_user);
    if (result == UserMutationResult::updated && updated_user != nullptr) {
        *updated_profile = MakeProfileRecord(*updated_user);
    }
    return MapMutationResult(result);
} // UpdateDescription：通过 ODB 乐观更新签名并返回同步 Elasticsearch 所需的完整资料

UserProfileUpdateResult OdbUserRepository::UpdateAvatarId(
    const std::string& user_id,
    const std::string& avatar_id,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::shared_ptr<User> updated_user;
    const auto result = _user_table->TryUpdateAvatarId(
        user_id, avatar_id, &updated_user);
    if (result == UserMutationResult::updated && updated_user != nullptr) {
        *updated_profile = MakeProfileRecord(*updated_user);
    }
    return MapMutationResult(result);
} // UpdateAvatarId：通过 ODB 乐观更新头像文件 ID 并返回同步 Elasticsearch 所需的完整资料

UserProfileUpdateResult OdbUserRepository::UpdatePhone(
    const std::string& user_id,
    const std::string& phone,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::shared_ptr<User> updated_user;
    const auto result = _user_table->TryUpdatePhone(
        user_id, phone, &updated_user);
    if (result == UserMutationResult::updated && updated_user != nullptr) {
        *updated_profile = MakeProfileRecord(*updated_user);
    }
    return MapMutationResult(result);
} // UpdatePhone：通过 ODB 乐观更新手机号并返回同步 Elasticsearch 所需的完整资料

} // namespace im::user
