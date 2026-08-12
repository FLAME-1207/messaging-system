#include "im/user/user_table.h"

#include "im/logging/logger.h"

#include <odb/exceptions.hxx>
#include <odb/transaction.hxx>

#include <string>
#include <utility>
#include <vector>

namespace im::user {

UserTable::UserTable(std::shared_ptr<::odb::core::database> db)
    : _db(std::move(db)) {
} // UserTable：保存注入的数据库对象

bool UserTable::Insert(const std::shared_ptr<User>& user) {
    try {
        ::odb::transaction trans(_db->begin());
        _db->persist(*user);
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("新增用户失败 {}:{}！", user->nickname(), e.what());
        return false;
    }
    return true;
} // Insert：事务内持久化用户，异常返回 false

bool UserTable::Update(const std::shared_ptr<User>& user) {
    try {
        ::odb::transaction trans(_db->begin());
        _db->update(*user);
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("更新用户失败 {}:{}！", user->nickname(), e.what());
        return false;
    }
    return true;
} // Update：事务内更新用户，异常返回 false

std::shared_ptr<User> UserTable::SelectByNickname(const std::string& nickname) {
    std::shared_ptr<User> res;
    static_cast<void>(TrySelectByNickname(nickname, &res));
    return res;
} // SelectByNickname：按昵称查询用户并把缺失或存储故障兼容为空指针

UserLookupResult UserTable::TrySelectByNickname(
    const std::string& nickname,
    std::shared_ptr<User>* user) {
    if (user == nullptr) {
        return UserLookupResult::storage_error;
    }
    user->reset();

    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        user->reset(_db->query_one<User>(query::nickname == nickname));
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过昵称查询用户失败 {}:{}！", nickname, e.what());
        user->reset();
        return UserLookupResult::storage_error;
    }
    return *user == nullptr ? UserLookupResult::not_found : UserLookupResult::found;
} // TrySelectByNickname：按昵称查询用户并明确区分命中、缺失和存储故障

std::shared_ptr<User> UserTable::SelectByPhone(const std::string& phone) {
    std::shared_ptr<User> res;
    static_cast<void>(TrySelectByPhone(phone, &res));
    return res;
} // SelectByPhone：按手机号查询并把缺失或存储故障兼容为空指针

UserLookupResult UserTable::TrySelectByPhone(
    const std::string& phone,
    std::shared_ptr<User>* user) {
    if (user == nullptr) {
        return UserLookupResult::storage_error;
    }
    user->reset();

    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        user->reset(_db->query_one<User>(query::phone == phone));
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过手机号查询用户失败: {}！", e.what());
        user->reset();
        return UserLookupResult::storage_error;
    }
    return *user == nullptr ? UserLookupResult::not_found : UserLookupResult::found;
} // TrySelectByPhone：按手机号查询用户并明确区分命中、缺失和数据库故障

std::shared_ptr<User> UserTable::SelectById(const std::string& user_id) {
    std::shared_ptr<User> res;
    static_cast<void>(TrySelectById(user_id, &res));
    return res;
} // SelectById：按用户 ID 查询并把缺失或存储故障兼容为空指针

UserLookupResult UserTable::TrySelectById(
    const std::string& user_id,
    std::shared_ptr<User>* user) {
    if (user == nullptr) {
        return UserLookupResult::storage_error;
    }
    user->reset();
    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        user->reset(_db->query_one<User>(query::user_id == user_id));
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过用户ID查询用户失败 {}:{}！", user_id, e.what());
        user->reset();
        return UserLookupResult::storage_error;
    }
    return *user == nullptr ? UserLookupResult::not_found : UserLookupResult::found;
} // TrySelectById：按用户 ID 查询并明确区分命中、缺失和数据库故障

std::vector<User> UserTable::SelectMultiUsers(const std::vector<std::string>& id_list) {
    std::vector<User> res;
    static_cast<void>(TrySelectMultiUsers(id_list, &res));
    return res;
} // SelectMultiUsers：参数化批量查询并把缺失或存储故障兼容为空结果

UserLookupResult UserTable::TrySelectMultiUsers(
    const std::vector<std::string>& id_list,
    std::vector<User>* users) {
    if (users == nullptr) {
        return UserLookupResult::storage_error;
    }
    users->clear();
    if (id_list.empty()) {
        return UserLookupResult::found;
    }
    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        ::odb::result<User> r(_db->query<User>(
            query::user_id.in_range(id_list.begin(), id_list.end())));
        for (::odb::result<User>::iterator i(r.begin()); i != r.end(); ++i) {
            users->push_back(*i);
        }
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过用户ID批量查询用户失败:{}！", e.what());
        users->clear();
        return UserLookupResult::storage_error;
    }
    if (users->size() != id_list.size()) {
        users->clear();
        return UserLookupResult::not_found;
    }
    return UserLookupResult::found;
} // TrySelectMultiUsers：使用参数化 IN 查询并要求每个已去重用户 ID 都存在

UserMutationResult UserTable::TryUpdateNickname(
    const std::string& user_id,
    const std::string& nickname,
    std::shared_ptr<User>* updated_user) {
    if (updated_user == nullptr) {
        return UserMutationResult::storage_error;
    }
    updated_user->reset();

    constexpr int kMaximumAttempts = 3;
    for (int attempt = 0; attempt < kMaximumAttempts; ++attempt) {
        try {
            ::odb::transaction trans(_db->begin());
            typedef ::odb::query<User> query;
            std::shared_ptr<User> user(
                _db->query_one<User>(query::user_id == user_id));
            if (user == nullptr) {
                trans.commit();
                return UserMutationResult::not_found;
            }
            user->nickname(nickname);
            _db->update(*user);
            trans.commit();
            *updated_user = std::move(user);
            return UserMutationResult::updated;
        } catch (const ::odb::object_changed&) {
            if (attempt + 1 == kMaximumAttempts) {
                IM_LOG_ERROR("并发更新用户昵称重试耗尽 {}！", user_id);
                return UserMutationResult::storage_error;
            }
        } catch (const std::exception& e) {
            IM_LOG_ERROR("更新用户昵称失败 {}:{}！", user_id, e.what());
            std::shared_ptr<User> conflicting_user;
            if (TrySelectByNickname(nickname, &conflicting_user) ==
                UserLookupResult::found &&
                conflicting_user != nullptr &&
                conflicting_user->user_id() != user_id) {
                return UserMutationResult::already_exists;
            }
            return UserMutationResult::storage_error;
        }
    }
    return UserMutationResult::storage_error;
} // TryUpdateNickname：通过 ODB 乐观并发重试更新昵称并识别唯一索引冲突

UserMutationResult UserTable::TryUpdateDescription(
    const std::string& user_id,
    const std::string& description,
    std::shared_ptr<User>* updated_user) {
    if (updated_user == nullptr) {
        return UserMutationResult::storage_error;
    }
    updated_user->reset();

    constexpr int kMaximumAttempts = 3;
    for (int attempt = 0; attempt < kMaximumAttempts; ++attempt) {
        try {
            ::odb::transaction trans(_db->begin());
            typedef ::odb::query<User> query;
            std::shared_ptr<User> user(
                _db->query_one<User>(query::user_id == user_id));
            if (user == nullptr) {
                trans.commit();
                return UserMutationResult::not_found;
            }
            user->description(description);
            _db->update(*user);
            trans.commit();
            *updated_user = std::move(user);
            return UserMutationResult::updated;
        } catch (const ::odb::object_changed&) {
            if (attempt + 1 == kMaximumAttempts) {
                IM_LOG_ERROR("并发更新用户签名重试耗尽 {}！", user_id);
                return UserMutationResult::storage_error;
            }
        } catch (const std::exception& e) {
            IM_LOG_ERROR("更新用户签名失败 {}:{}！", user_id, e.what());
            return UserMutationResult::storage_error;
        }
    }
    return UserMutationResult::storage_error;
} // TryUpdateDescription：通过 ODB 乐观并发重试只修改签名并保留其他最新字段

UserMutationResult UserTable::TryUpdateAvatarId(
    const std::string& user_id,
    const std::string& avatar_id,
    std::shared_ptr<User>* updated_user) {
    if (updated_user == nullptr) {
        return UserMutationResult::storage_error;
    }
    updated_user->reset();

    constexpr int kMaximumAttempts = 3;
    for (int attempt = 0; attempt < kMaximumAttempts; ++attempt) {
        try {
            ::odb::transaction trans(_db->begin());
            typedef ::odb::query<User> query;
            std::shared_ptr<User> user(
                _db->query_one<User>(query::user_id == user_id));
            if (user == nullptr) {
                trans.commit();
                return UserMutationResult::not_found;
            }
            user->avatar_id(avatar_id);
            _db->update(*user);
            trans.commit();
            *updated_user = std::move(user);
            return UserMutationResult::updated;
        } catch (const ::odb::object_changed&) {
            if (attempt + 1 == kMaximumAttempts) {
                IM_LOG_ERROR("并发更新用户头像重试耗尽 {}！", user_id);
                return UserMutationResult::storage_error;
            }
        } catch (const std::exception& e) {
            IM_LOG_ERROR("更新用户头像失败 {}:{}！", user_id, e.what());
            return UserMutationResult::storage_error;
        }
    }
    return UserMutationResult::storage_error;
} // TryUpdateAvatarId：通过 ODB 乐观并发重试只修改头像文件 ID 并保留其他最新字段

UserMutationResult UserTable::TryUpdatePhone(
    const std::string& user_id,
    const std::string& phone,
    std::shared_ptr<User>* updated_user) {
    if (updated_user == nullptr) {
        return UserMutationResult::storage_error;
    }
    updated_user->reset();

    constexpr int kMaximumAttempts = 3;
    for (int attempt = 0; attempt < kMaximumAttempts; ++attempt) {
        try {
            ::odb::transaction trans(_db->begin());
            typedef ::odb::query<User> query;
            std::shared_ptr<User> user(
                _db->query_one<User>(query::user_id == user_id));
            if (user == nullptr) {
                trans.commit();
                return UserMutationResult::not_found;
            }
            user->phone(phone);
            _db->update(*user);
            trans.commit();
            *updated_user = std::move(user);
            return UserMutationResult::updated;
        } catch (const ::odb::object_changed&) {
            if (attempt + 1 == kMaximumAttempts) {
                IM_LOG_ERROR("并发更新用户手机号重试耗尽 {}！", user_id);
                return UserMutationResult::storage_error;
            }
        } catch (const std::exception& e) {
            IM_LOG_ERROR("更新用户手机号失败 {}:{}！", user_id, e.what());
            std::shared_ptr<User> conflicting_user;
            if (TrySelectByPhone(phone, &conflicting_user) ==
                UserLookupResult::found &&
                conflicting_user != nullptr &&
                conflicting_user->user_id() != user_id) {
                return UserMutationResult::already_exists;
            }
            return UserMutationResult::storage_error;
        }
    }
    return UserMutationResult::storage_error;
} // TryUpdatePhone：通过 ODB 乐观并发重试更新手机号并识别唯一索引冲突

} // namespace im::user
