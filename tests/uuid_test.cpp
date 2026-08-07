#include "im/id/uuid.h"

#include <gtest/gtest.h>

#include <set>
#include <string>

namespace {

bool IsLowerHexChar(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
} // IsLowerHexChar：判断字符是否为 16 进制数字符（小写）

TEST(UuidTest, MatchesExpectedFormat) {
    const std::string value = im::id::Uuid();

    EXPECT_EQ(value.size(), static_cast<std::size_t>(18));
    EXPECT_EQ(value[4], '-');
    EXPECT_EQ(value[13], '-');
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i == 4U || i == 13U) {
            continue;
        }
        EXPECT_TRUE(IsLowerHexChar(value[i]));
    }
} // MatchesExpectedFormat：验证 UUID 输出为 xxxx-xxxxxxxx-xxxx 且字符均为小写 16 进制

TEST(UuidTest, IsUniqueWithinProcess) {
    std::set<std::string> seen;
    constexpr int kSampleCount = 10000;
    for (int i = 0; i < kSampleCount; ++i) {
        seen.insert(im::id::Uuid());
    }

    EXPECT_EQ(seen.size(), static_cast<std::size_t>(kSampleCount));
} // IsUniqueWithinProcess：验证进程内批量生成的 ID 无重复

TEST(VerificationCodeTest, ContainsExactlyFourDigits) {
    const std::string code = im::id::VerificationCode();

    EXPECT_EQ(code.size(), static_cast<std::size_t>(4));
    for (char c : code) {
        EXPECT_TRUE(c >= '0' && c <= '9');
    }
} // ContainsExactlyFourDigits：验证验证码恰好为 4 位数字

} // namespace
