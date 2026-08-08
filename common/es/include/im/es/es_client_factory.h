#pragma once

#include <memory>
#include <string>
#include <vector>

namespace elasticlient {
class Client;
} // namespace elasticlient

namespace im::es {

class ESClientFactory {
public:
    static std::shared_ptr<::elasticlient::Client> Create(
        const std::vector<std::string>& hosts);
};

} // namespace im::es
