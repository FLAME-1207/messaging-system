#pragma once

#include "im/friend/friend_user_search.h"

#include <memory>

namespace im::es {
class UserIndex;
} // namespace im::es

namespace im::friend_service {

// ElasticsearchFriendUserSearch：把用户索引的分型搜索适配为好友候选 ID
class ElasticsearchFriendUserSearch final : public FriendUserSearch {
public:
    explicit ElasticsearchFriendUserSearch(
        std::shared_ptr<im::es::UserIndex> index);

    UserSearchResult Search(
        const std::string& key,
        const std::vector<std::string>& excluded_user_ids,
        std::vector<std::string>* user_ids) override;

private:
    std::shared_ptr<im::es::UserIndex> _index;
};

} // namespace im::friend_service
