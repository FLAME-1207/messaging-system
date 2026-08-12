#pragma once

#include <memory>
#include <string>
#include <vector>

#include <odb/database.hxx>

#include "im/user/user.hxx"
#include "user-odb.hxx"

namespace im::user {

enum class UserLookupResult {
    found,
    not_found,
    storage_error,
};

enum class UserMutationResult {
    updated,
    not_found,
    already_exists,
    storage_error,
};

// UserTable：用户表的增删查改仓储，ODB 异常隔离为业务结果返回
class UserTable {
public:
    using ptr = std::shared_ptr<UserTable>;

    // UserTable：保存注入的数据库对象
    explicit UserTable(std::shared_ptr<::odb::core::database> db);

    // Insert：事务内新增用户，失败返回 false
    bool Insert(const std::shared_ptr<User>& user);

    // Update：事务内更新用户，失败返回 false
    bool Update(const std::shared_ptr<User>& user);

    // SelectByNickname：按昵称查询用户，查不到返回空指针
    std::shared_ptr<User> SelectByNickname(const std::string& nickname);

    // TrySelectByNickname：按昵称查询并区分缺失与数据库故障
    UserLookupResult TrySelectByNickname(
        const std::string& nickname,
        std::shared_ptr<User>* user);

    // SelectByPhone：按手机号查询用户，查不到返回空指针
    std::shared_ptr<User> SelectByPhone(const std::string& phone);

    // TrySelectByPhone：按手机号查询并区分缺失与数据库故障
    UserLookupResult TrySelectByPhone(
        const std::string& phone,
        std::shared_ptr<User>* user);

    // SelectById：按用户 ID 查询用户，查不到返回空指针
    std::shared_ptr<User> SelectById(const std::string& user_id);

    // TrySelectById：按用户 ID 查询并区分缺失与数据库故障
    UserLookupResult TrySelectById(
        const std::string& user_id,
        std::shared_ptr<User>* user);

    // SelectMultiUsers：按用户 ID 列表批量查询用户，空列表返回空结果
    std::vector<User> SelectMultiUsers(const std::vector<std::string>& id_list);

    // TrySelectMultiUsers：参数化批量查询并按严格全命中语义返回结果
    UserLookupResult TrySelectMultiUsers(
        const std::vector<std::string>& id_list,
        std::vector<User>* users);

    // TryUpdateNickname：乐观并发更新昵称并区分唯一冲突
    UserMutationResult TryUpdateNickname(
        const std::string& user_id,
        const std::string& nickname,
        std::shared_ptr<User>* updated_user);

    // TryUpdateDescription：乐观并发更新签名并返回最新用户对象
    UserMutationResult TryUpdateDescription(
        const std::string& user_id,
        const std::string& description,
        std::shared_ptr<User>* updated_user);

    // TryUpdateAvatarId：乐观并发更新头像文件 ID 并返回最新用户对象
    UserMutationResult TryUpdateAvatarId(
        const std::string& user_id,
        const std::string& avatar_id,
        std::shared_ptr<User>* updated_user);

    // TryUpdatePhone：乐观并发更新手机号并区分唯一冲突
    UserMutationResult TryUpdatePhone(
        const std::string& user_id,
        const std::string& phone,
        std::shared_ptr<User>* updated_user);

private:
    std::shared_ptr<::odb::core::database> _db;
};

} // namespace im::user
