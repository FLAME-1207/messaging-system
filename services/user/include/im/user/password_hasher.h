#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace im::user {

class PasswordHasher {
public:
    static constexpr std::uint32_t kDefaultIterations = 600000U;

    explicit PasswordHasher(std::uint32_t iterations = kDefaultIterations);

    std::optional<std::string> Hash(std::string_view password) const;

    bool Verify(
        std::string_view password,
        std::string_view encoded_password) const;

private:
    std::uint32_t _iterations;
};

} // namespace im::user
