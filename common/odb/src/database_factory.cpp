#include "im/odb/database_factory.h"

#include <memory>
#include <string>

namespace im::odb {

std::shared_ptr<::odb::core::database> DatabaseFactory::Create(
    const std::string& user,
    const std::string& pswd,
    const std::string& host,
    const std::string& db,
    const std::string& cset,
    int port,
    int conn_pool_count) {
    std::unique_ptr<::odb::mysql::connection_pool_factory> pool_factory(
        new ::odb::mysql::connection_pool_factory(conn_pool_count, 0));
    auto res = std::make_shared<::odb::mysql::database>(
        user, pswd, db, host, port, "", cset, 0, std::move(pool_factory));
    return res;
} // Create：按连接参数创建带连接池的 MySQL 数据库对象（懒连接，构造时不连接数据库）

} // namespace im::odb
