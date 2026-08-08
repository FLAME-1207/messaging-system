#include "im/es/es_client_factory.h"

#include <elasticlient/client.h>

#include <stdexcept>
#include <utility>

namespace im::es {
namespace {

std::vector<std::string> NormalizeHosts(const std::vector<std::string>& hosts) {
    if (hosts.empty()) {
        throw std::invalid_argument("Elasticsearch host list must not be empty");
    }

    std::vector<std::string> normalized_hosts;
    normalized_hosts.reserve(hosts.size());
    for (const auto& host : hosts) {
        if (host.empty()) {
            throw std::invalid_argument("Elasticsearch host must not be empty");
        }
        normalized_hosts.push_back(host.back() == '/' ? host : host + '/');
    }
    return normalized_hosts;
} // NormalizeHosts：校验 Elasticsearch 节点地址并补齐 elasticlient 要求的末尾斜杠

} // namespace

std::shared_ptr<::elasticlient::Client> ESClientFactory::Create(
    const std::vector<std::string>& hosts) {
    return std::make_shared<::elasticlient::Client>(
        NormalizeHosts(hosts),
        ::elasticlient::Client::TimeoutOption{6000},
        ::elasticlient::Client::ConnectTimeoutOption{2000});
} // Create：规范化节点地址并创建采用懒连接的 Elasticsearch 客户端

} // namespace im::es
