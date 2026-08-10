#include "im/user/password_hasher.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <array>
#include <charconv>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace im::user {
namespace {

constexpr std::string_view kAlgorithm = "pbkdf2-sha256";
constexpr std::size_t kSaltSize = 16U;
constexpr std::size_t kDigestSize = 32U;
constexpr std::uint32_t kMaximumAcceptedIterations = 10000000U;

std::string EncodeHex(const unsigned char* data, std::size_t size) {
    static constexpr char kHexDigits[] = "0123456789abcdef";
    std::string encoded;
    encoded.resize(size * 2U);
    for (std::size_t index = 0; index < size; ++index) {
        encoded[index * 2U] = kHexDigits[(data[index] >> 4U) & 0x0FU];
        encoded[index * 2U + 1U] = kHexDigits[data[index] & 0x0FU];
    }
    return encoded;
} // EncodeHex：把随机盐或密码摘要编码为小写十六进制字符串

int HexValue(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
} // HexValue：把单个十六进制字符转换为数值并拒绝非法字符

bool DecodeHex(std::string_view encoded, std::vector<unsigned char>* decoded) {
    if (decoded == nullptr || encoded.size() % 2U != 0U) {
        return false;
    }

    decoded->clear();
    decoded->reserve(encoded.size() / 2U);
    for (std::size_t index = 0; index < encoded.size(); index += 2U) {
        const int high = HexValue(encoded[index]);
        const int low = HexValue(encoded[index + 1U]);
        if (high < 0 || low < 0) {
            decoded->clear();
            return false;
        }
        decoded->push_back(static_cast<unsigned char>((high << 4) | low));
    }
    return true;
} // DecodeHex：把十六进制盐或摘要还原为字节并安全拒绝损坏内容

bool DeriveDigest(
    std::string_view password,
    const unsigned char* salt,
    std::size_t salt_size,
    std::uint32_t iterations,
    std::array<unsigned char, kDigestSize>* digest) {
    if (digest == nullptr || password.size() > static_cast<std::size_t>(INT_MAX) ||
        salt_size > static_cast<std::size_t>(INT_MAX) ||
        iterations == 0U || iterations > static_cast<std::uint32_t>(INT_MAX)) {
        return false;
    }

    return PKCS5_PBKDF2_HMAC(
               password.data(),
               static_cast<int>(password.size()),
               salt,
               static_cast<int>(salt_size),
               static_cast<int>(iterations),
               EVP_sha256(),
               static_cast<int>(digest->size()),
               digest->data()) == 1;
} // DeriveDigest：使用 PBKDF2-HMAC-SHA256 从密码、盐和迭代次数派生固定长度摘要

bool SplitEncodedPassword(
    std::string_view encoded_password,
    std::array<std::string_view, 4U>* parts) {
    if (parts == nullptr) {
        return false;
    }

    std::size_t begin = 0U;
    for (std::size_t index = 0U; index < parts->size(); ++index) {
        const std::size_t separator = encoded_password.find('$', begin);
        if (index + 1U == parts->size()) {
            if (separator != std::string_view::npos) {
                return false;
            }
            (*parts)[index] = encoded_password.substr(begin);
            return !(*parts)[index].empty();
        }
        if (separator == std::string_view::npos || separator == begin) {
            return false;
        }
        (*parts)[index] = encoded_password.substr(begin, separator - begin);
        begin = separator + 1U;
    }
    return false;
} // SplitEncodedPassword：严格拆分算法、迭代次数、盐和摘要四段密码表示

bool ParseIterations(std::string_view encoded, std::uint32_t* iterations) {
    if (iterations == nullptr || encoded.empty()) {
        return false;
    }

    std::uint32_t parsed = 0U;
    const auto result = std::from_chars(
        encoded.data(), encoded.data() + encoded.size(), parsed);
    if (result.ec != std::errc() || result.ptr != encoded.data() + encoded.size() ||
        parsed == 0U || parsed > kMaximumAcceptedIterations) {
        return false;
    }
    *iterations = parsed;
    return true;
} // ParseIterations：解析并限制哈希迭代次数以避免损坏记录触发资源耗尽

} // namespace

PasswordHasher::PasswordHasher(std::uint32_t iterations)
    : _iterations(iterations) {
    if (_iterations == 0U || _iterations > kMaximumAcceptedIterations ||
        _iterations > static_cast<std::uint32_t>(INT_MAX)) {
        throw std::invalid_argument("password hash iterations are out of range");
    }
} // PasswordHasher：保存经过范围校验的 PBKDF2 迭代次数

std::optional<std::string> PasswordHasher::Hash(std::string_view password) const {
    std::array<unsigned char, kSaltSize> salt{};
    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1) {
        return std::nullopt;
    }

    std::array<unsigned char, kDigestSize> digest{};
    if (!DeriveDigest(password, salt.data(), salt.size(), _iterations, &digest)) {
        return std::nullopt;
    }

    return std::string(kAlgorithm) + "$" + std::to_string(_iterations) + "$" +
        EncodeHex(salt.data(), salt.size()) + "$" +
        EncodeHex(digest.data(), digest.size());
} // Hash：为明文密码生成独立随机盐并返回可持久化的 PBKDF2 密码表示

bool PasswordHasher::Verify(
    std::string_view password,
    std::string_view encoded_password) const {
    std::array<std::string_view, 4U> parts{};
    if (!SplitEncodedPassword(encoded_password, &parts) || parts[0] != kAlgorithm) {
        return false;
    }

    std::uint32_t iterations = 0U;
    std::vector<unsigned char> salt;
    std::vector<unsigned char> expected_digest;
    if (!ParseIterations(parts[1], &iterations) ||
        !DecodeHex(parts[2], &salt) || salt.size() != kSaltSize ||
        !DecodeHex(parts[3], &expected_digest) || expected_digest.size() != kDigestSize) {
        return false;
    }

    std::array<unsigned char, kDigestSize> actual_digest{};
    if (!DeriveDigest(password, salt.data(), salt.size(), iterations, &actual_digest)) {
        return false;
    }
    return CRYPTO_memcmp(
               actual_digest.data(), expected_digest.data(), actual_digest.size()) == 0;
} // Verify：解析已存密码参数并以常量时间比较验证候选密码

} // namespace im::user
