#include "im/user/in_memory_user_repository.h"

#include <mutex>
#include <utility>

namespace im::user {

NicknameLookupResult InMemoryUserRepository::CheckNickname(const std::string& nickname) {
    std::lock_guard<std::mutex> lock(_mutex);
    return _user_ids_by_nickname.find(nickname) == _user_ids_by_nickname.end()
        ? NicknameLookupResult::available
        : NicknameLookupResult::already_exists;
} // CheckNickname：线程安全地预查询昵称是否已在内存仓储中登记

CreateUserResult InMemoryUserRepository::CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_user_ids_by_nickname.find(nickname) != _user_ids_by_nickname.end()) {
        return CreateUserResult::already_exists;
    }
    if (_users_by_id.find(user_id) != _users_by_id.end()) {
        return CreateUserResult::storage_error;
    }

    StoredUser user;
    user.profile.user_id = user_id;
    user.profile.nickname = nickname;
    user.password_value = password_value;
    _users_by_id.emplace(user_id, std::move(user));
    _user_ids_by_nickname.emplace(nickname, user_id);
    return CreateUserResult::created;
} // CreateUser：线程安全地登记用户认证信息并用映射唯一性模拟数据库约束

CreateUserResult InMemoryUserRepository::CreateUserByPhone(
    const std::string& user_id,
    const std::string& phone,
    UserProfileRecord* created_profile) {
    if (created_profile == nullptr) {
        return CreateUserResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    if (_user_ids_by_phone.find(phone) != _user_ids_by_phone.end()) {
        return CreateUserResult::already_exists;
    }
    if (_users_by_id.find(user_id) != _users_by_id.end() ||
        _user_ids_by_nickname.find(user_id) != _user_ids_by_nickname.end()) {
        return CreateUserResult::storage_error;
    }

    StoredUser user;
    user.profile.user_id = user_id;
    user.profile.nickname = user_id;
    user.profile.phone = phone;
    *created_profile = user.profile;
    _users_by_id.emplace(user_id, std::move(user));
    _user_ids_by_nickname.emplace(user_id, user_id);
    _user_ids_by_phone.emplace(phone, user_id);
    return CreateUserResult::created;
} // CreateUserByPhone：线程安全地创建手机号用户并同步维护昵称与手机号唯一索引

UserAuthLookupResult InMemoryUserRepository::FindAuthByNickname(
    const std::string& nickname,
    UserAuthRecord* auth_record) {
    if (auth_record == nullptr) {
        return UserAuthLookupResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto nickname_iterator = _user_ids_by_nickname.find(nickname);
    if (nickname_iterator == _user_ids_by_nickname.end()) {
        return UserAuthLookupResult::not_found;
    }
    const auto user_iterator = _users_by_id.find(nickname_iterator->second);
    if (user_iterator == _users_by_id.end()) {
        return UserAuthLookupResult::storage_error;
    }
    auth_record->user_id = user_iterator->second.profile.user_id;
    auth_record->password_value = user_iterator->second.password_value;
    return UserAuthLookupResult::found;
} // FindAuthByNickname：线程安全地按昵称返回内存用户的 ID 与密码表示

UserProfileLookupResult InMemoryUserRepository::FindProfileByPhone(
    const std::string& phone,
    UserProfileRecord* profile) {
    if (profile == nullptr) {
        return UserProfileLookupResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto phone_iterator = _user_ids_by_phone.find(phone);
    if (phone_iterator == _user_ids_by_phone.end()) {
        return UserProfileLookupResult::not_found;
    }
    const auto user_iterator = _users_by_id.find(phone_iterator->second);
    if (user_iterator == _users_by_id.end()) {
        return UserProfileLookupResult::storage_error;
    }
    *profile = user_iterator->second.profile;
    return UserProfileLookupResult::found;
} // FindProfileByPhone：通过内存手机号索引返回完整资料并保留内部不一致故障语义

UserProfileLookupResult InMemoryUserRepository::FindProfileById(
    const std::string& user_id,
    UserProfileRecord* profile) {
    if (profile == nullptr) {
        return UserProfileLookupResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto iterator = _users_by_id.find(user_id);
    if (iterator == _users_by_id.end()) {
        return UserProfileLookupResult::not_found;
    }
    *profile = iterator->second.profile;
    return UserProfileLookupResult::found;
} // FindProfileById：线程安全地按用户 ID 返回内存资料记录

UserProfileLookupResult InMemoryUserRepository::FindProfilesByIds(
    const std::vector<std::string>& user_ids,
    std::vector<UserProfileRecord>* profiles) {
    if (profiles == nullptr) {
        return UserProfileLookupResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    profiles->clear();
    profiles->reserve(user_ids.size());
    for (const auto& user_id : user_ids) {
        const auto iterator = _users_by_id.find(user_id);
        if (iterator == _users_by_id.end()) {
            profiles->clear();
            return UserProfileLookupResult::not_found;
        }
        profiles->push_back(iterator->second.profile);
    }
    return UserProfileLookupResult::found;
} // FindProfilesByIds：按严格全命中语义批量返回已去重的内存用户资料

UserProfileUpdateResult InMemoryUserRepository::UpdateNickname(
    const std::string& user_id,
    const std::string& nickname,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto user_iterator = _users_by_id.find(user_id);
    if (user_iterator == _users_by_id.end()) {
        return UserProfileUpdateResult::not_found;
    }
    const auto nickname_iterator = _user_ids_by_nickname.find(nickname);
    if (nickname_iterator != _user_ids_by_nickname.end() &&
        nickname_iterator->second != user_id) {
        return UserProfileUpdateResult::already_exists;
    }

    _user_ids_by_nickname.erase(user_iterator->second.profile.nickname);
    user_iterator->second.profile.nickname = nickname;
    _user_ids_by_nickname[nickname] = user_id;
    *updated_profile = user_iterator->second.profile;
    return UserProfileUpdateResult::updated;
} // UpdateNickname：原子更新内存昵称索引并返回修改后的完整资料

UserProfileUpdateResult InMemoryUserRepository::UpdateDescription(
    const std::string& user_id,
    const std::string& description,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto iterator = _users_by_id.find(user_id);
    if (iterator == _users_by_id.end()) {
        return UserProfileUpdateResult::not_found;
    }
    iterator->second.profile.description = description;
    *updated_profile = iterator->second.profile;
    return UserProfileUpdateResult::updated;
} // UpdateDescription：只修改内存用户签名并保留其他资料字段

UserProfileUpdateResult InMemoryUserRepository::UpdateAvatarId(
    const std::string& user_id,
    const std::string& avatar_id,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto iterator = _users_by_id.find(user_id);
    if (iterator == _users_by_id.end()) {
        return UserProfileUpdateResult::not_found;
    }
    iterator->second.profile.avatar_id = avatar_id;
    *updated_profile = iterator->second.profile;
    return UserProfileUpdateResult::updated;
} // UpdateAvatarId：只修改内存用户头像文件 ID 并保留其他资料字段

UserProfileUpdateResult InMemoryUserRepository::UpdatePhone(
    const std::string& user_id,
    const std::string& phone,
    UserProfileRecord* updated_profile) {
    if (updated_profile == nullptr) {
        return UserProfileUpdateResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto user_iterator = _users_by_id.find(user_id);
    if (user_iterator == _users_by_id.end()) {
        return UserProfileUpdateResult::not_found;
    }
    const auto phone_iterator = _user_ids_by_phone.find(phone);
    if (phone_iterator != _user_ids_by_phone.end() &&
        phone_iterator->second != user_id) {
        return UserProfileUpdateResult::already_exists;
    }

    if (!user_iterator->second.profile.phone.empty()) {
        _user_ids_by_phone.erase(user_iterator->second.profile.phone);
    }
    user_iterator->second.profile.phone = phone;
    _user_ids_by_phone[phone] = user_id;
    *updated_profile = user_iterator->second.profile;
    return UserProfileUpdateResult::updated;
} // UpdatePhone：原子更新内存手机号索引并保留用户其他资料字段

} // namespace im::user
