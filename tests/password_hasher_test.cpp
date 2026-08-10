#include "im/user/password_hasher.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace {

TEST(PasswordHasherTest, UsesIndependentRandomSalt) {
    const im::user::PasswordHasher hasher(1000U);
    const auto first = hasher.Hash("Pass123");
    const auto second = hasher.Hash("Pass123");

    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_LT(first->size(), 256U);
    EXPECT_NE(*first, *second);
    EXPECT_TRUE(hasher.Verify("Pass123", *first));
    EXPECT_TRUE(hasher.Verify("Pass123", *second));
} // UsesIndependentRandomSalt：验证同一密码使用独立随机盐并生成不同的可验证表示

TEST(PasswordHasherTest, RejectsWrongPassword) {
    const im::user::PasswordHasher hasher(1000U);
    const auto encoded = hasher.Hash("Pass123");

    ASSERT_TRUE(encoded.has_value());
    EXPECT_FALSE(hasher.Verify("Other456", *encoded));
} // RejectsWrongPassword：验证错误候选密码不能通过摘要校验

TEST(PasswordHasherTest, RejectsMalformedStoredValue) {
    const im::user::PasswordHasher hasher(1000U);

    EXPECT_FALSE(hasher.Verify("Pass123", ""));
    EXPECT_FALSE(hasher.Verify("Pass123", "pbkdf2-sha256$1000$bad$bad"));
    EXPECT_FALSE(hasher.Verify(
        "Pass123",
        "pbkdf2-sha256$10000001$00112233445566778899aabbccddeeff$"
        "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"));
} // RejectsMalformedStoredValue：验证空值、损坏十六进制和过大迭代次数都会安全失败

TEST(PasswordHasherTest, RejectsInvalidIterationConfiguration) {
    EXPECT_THROW(im::user::PasswordHasher(0U), std::invalid_argument);
} // RejectsInvalidIterationConfiguration：验证构造阶段拒绝零迭代次数的无效安全配置

} // namespace
