#pragma once

#include "im/user/user.hxx"

#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace elasticlient {
class Client;
} // namespace elasticlient

namespace im::es {

enum class UserIndexSearchResult {
    loaded,
    storage_error,
};

class UserIndex {
public:
    explicit UserIndex(
        std::shared_ptr<::elasticlient::Client> client,
        std::string index_name = "user");

    bool CreateIndex();

    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id);

    std::vector<im::user::User> Search(
        const std::string& key,
        const std::vector<std::string>& excluded_user_ids);

    UserIndexSearchResult TrySearch(
        const std::string& key,
        const std::vector<std::string>& excluded_user_ids,
        std::vector<im::user::User>* users);

private:
    std::shared_ptr<::elasticlient::Client> _client;
    std::string _index_name;
    std::mutex _client_mutex;
};

} // namespace im::es
