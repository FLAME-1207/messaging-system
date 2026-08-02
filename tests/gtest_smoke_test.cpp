#include <gtest/gtest.h>

TEST(GTestSmokeTest, FrameworkRuns) {
    EXPECT_EQ(1 + 1, 2);
} // FrameworkRuns：验证 GoogleTest 能够成功发现并执行最小测试
