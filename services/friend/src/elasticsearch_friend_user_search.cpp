#include "im/friend/elasticsearch_friend_user_search.h"

#include "im/es/user_index.h"

#include <stdexcept>
#include <utility>

namespace im::friend_service {

ElasticsearchFriendUserSearch::ElasticsearchFriendUserSearch(
    std::shared_ptr<im::es::UserIndex> index)
    : _index(std::move(index)) {
    if (_index == nullptr) {
        throw std::invalid_argument("friend user index must not be null");
    }
} // ElasticsearchFriendUserSearch：保存用户 Elasticsearch 索引依赖

UserSearchResult ElasticsearchFriendUserSearch::Search(
    const std::string& key,
    const std::vector<std::string>& excluded_user_ids,
    std::vector<std::string>* user_ids) {
    if (user_ids == nullptr) {
        return UserSearchResult::storage_error;
    }
    user_ids->clear();
    std::vector<im::user::User> users;
    if (_index->TrySearch(key, excluded_user_ids, &users) !=
        im::es::UserIndexSearchResult::loaded) {
        return UserSearchResult::storage_error;
    }
    user_ids->reserve(users.size());
    for (const auto& user : users) {
        if (!user.user_id().empty()) {
            user_ids->push_back(user.user_id());
        }
    }
    return UserSearchResult::loaded;
} // Search：分型搜索候选用户并只向服务层暴露用户 ID

} // namespace im::friend_service
