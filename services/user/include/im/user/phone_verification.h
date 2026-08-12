#pragma once

#include <string>

namespace im::user {

enum class RequestPhoneCodeResult {
    issued,
    cooldown,
    delivery_error,
    storage_error,
};

enum class ConsumePhoneCodeResult {
    consumed,
    mismatch,
    missing,
    storage_error,
};

class PhoneVerification {
public:
    virtual ~PhoneVerification() = default; // ~PhoneVerification：允许通过手机号验证接口安全销毁测试替身或 Redis 适配器

    virtual RequestPhoneCodeResult RequestCode(
        const std::string& phone,
        std::string* code_id) = 0;

    virtual ConsumePhoneCodeResult Consume(
        const std::string& phone,
        const std::string& code_id,
        const std::string& verification_code) = 0;
};

} // namespace im::user
