#pragma once

#include <string>
#include <vector>

namespace im::es::detail {

std::string BuildUserIndexBody();

std::string BuildUserSearchBody(
    const std::string& key,
    const std::vector<std::string>& excluded_user_ids);

} // namespace im::es::detail
