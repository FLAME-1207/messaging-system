#pragma once

#include <memory>
#include <string>

#include <odb/database.hxx>
#include <odb/mysql/database.hxx>

namespace im::odb {

// DatabaseFactory：创建带连接池的 MySQL 数据库对象
class DatabaseFactory {
public:
    // Create：按连接参数创建 MySQL 数据库对象（懒连接，构造时不连接数据库）
    static std::shared_ptr<::odb::core::database> Create(
        const std::string& user,
        const std::string& pswd,
        const std::string& host,
        const std::string& db,
        const std::string& cset,
        int port,
        int conn_pool_count);
};

} // namespace im::odb
