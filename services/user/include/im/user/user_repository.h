#pragma once

#include <string>

namespace im::user {

enum class InsertNicknameResult {
    inserted,
    already_exists,
};

class UserRepository {
public:
    virtual ~UserRepository() = default; // ~UserRepository：允许通过仓储接口安全销毁具体实现

    virtual InsertNicknameResult InsertNickname(const std::string& nickname) = 0;
};

} // namespace im::user
