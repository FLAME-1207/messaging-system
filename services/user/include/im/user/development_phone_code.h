#pragma once

#include <optional>
#include <string>

namespace im::user {

std::optional<std::string> ParseDevelopmentPhoneCode(
    const char* environmentValue,
    std::string* errorMessage);

} // namespace im::user
