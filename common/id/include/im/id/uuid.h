#pragma once

#include <atomic>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>

namespace im::id {

// Uuid：生成形如 xxxxxxxx-xxxxxxxx-xxxx 的唯一 ID。
// 前 12 位为随机 16 进制（6 字节随机数），后 4 位为进程内原子计数器 16 进制。
// 随机部分降低跨进程碰撞概率，计数器保证进程内单调不重复；
// 边界：仅保证进程内唯一，跨进程/服务不保证全局唯一。
inline std::string Uuid() {
    std::random_device device;
    std::mt19937 generator(device());
    std::uniform_int_distribution<int> distribution(0, 255);

    std::stringstream ss;
    for (int i = 0; i < 6; ++i) {
        if (i == 2) {
            ss << "-";
        }
        ss << std::setw(2) << std::setfill('0') << std::hex << distribution(generator);
    }
    ss << "-";

    static std::atomic<short> counter(0);
    ss << std::setw(4) << std::setfill('0') << std::hex << counter.fetch_add(1);

    return ss.str();
} // Uuid：生成 12 位随机 16 进制 + 4 位原子计数器的进程内唯一 ID

// VerificationCode：生成 4 位随机数字验证码（0000~9999），用于短信/图形验证码。
inline std::string VerificationCode() {
    std::random_device device;
    std::mt19937 generator(device());
    std::uniform_int_distribution<int> distribution(0, 9);

    std::string code;
    code.reserve(4);
    for (int i = 0; i < 4; ++i) {
        code.push_back(static_cast<char>('0' + distribution(generator)));
    }

    return code;
} // VerificationCode：生成 4 位随机数字验证码

} // namespace im::id
