#pragma once

#include <string>
#include <vector>

namespace im::friend_service {

enum class UserSearchResult {
    loaded,
    storage_error,
};

// FriendUserSearch：抽象好友候选用户搜索并区分空结果与索引故障
class FriendUserSearch {
public:
    virtual ~FriendUserSearch() = default; // ~FriendUserSearch：释放可替换用户搜索器

    virtual UserSearchResult Search(
        const std::string& key,
        const std::vector<std::string>& excluded_user_ids,
        std::vector<std::string>* user_ids) = 0;
};

} // namespace im::friend_service
