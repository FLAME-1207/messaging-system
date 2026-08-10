#include "im/user/user_table.h"

#include "im/logging/logger.h"

#include <odb/transaction.hxx>

#include <sstream>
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
    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        res.reset(_db->query_one<User>(query::phone == phone));
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过手机号查询用户失败 {}:{}！", phone, e.what());
    }
    return res;
} // SelectByPhone：按手机号查询用户，查不到返回空指针

std::shared_ptr<User> UserTable::SelectById(const std::string& user_id) {
    std::shared_ptr<User> res;
    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        res.reset(_db->query_one<User>(query::user_id == user_id));
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过用户ID查询用户失败 {}:{}！", user_id, e.what());
    }
    return res;
} // SelectById：按用户 ID 查询用户，查不到返回空指针

std::vector<User> UserTable::SelectMultiUsers(const std::vector<std::string>& id_list) {
    if (id_list.empty()) {
        return std::vector<User>();
    }
    std::vector<User> res;
    try {
        ::odb::transaction trans(_db->begin());
        typedef ::odb::query<User> query;
        std::stringstream ss;
        ss << "user_id in (";
        for (const auto& id : id_list) {
            ss << "'" << id << "',";
        }
        std::string condition = ss.str();
        condition.pop_back();
        condition += ")";
        ::odb::result<User> r(_db->query<User>(condition));
        for (::odb::result<User>::iterator i(r.begin()); i != r.end(); ++i) {
            res.push_back(*i);
        }
        trans.commit();
    } catch (const std::exception& e) {
        IM_LOG_ERROR("通过用户ID批量查询用户失败:{}！", e.what());
    }
    return res;
} // SelectMultiUsers：按用户 ID 列表批量查询用户，空列表返回空结果

} // namespace im::user
