#pragma once

#include "im/user/phone_verification.h"

#include <functional>
#include <memory>
#include <string>

namespace im::redis {
class VerificationCodeStore;
} // namespace im::redis

namespace im::user {

class SmsSender;

class RedisPhoneVerification final : public PhoneVerification {
public:
    using ValueGenerator = std::function<std::string()>;

    RedisPhoneVerification(
        std::shared_ptr<::im::redis::VerificationCodeStore> store,
        std::shared_ptr<SmsSender> sms_sender,
        ValueGenerator code_id_generator = nullptr,
        ValueGenerator code_generator = nullptr);

    RequestPhoneCodeResult RequestCode(
        const std::string& phone,
        std::string* code_id) override;

    ConsumePhoneCodeResult Consume(
        const std::string& phone,
        const std::string& code_id,
        const std::string& verification_code) override;

private:
    std::shared_ptr<::im::redis::VerificationCodeStore> _store;
    std::shared_ptr<SmsSender> _sms_sender;
    ValueGenerator _code_id_generator;
    ValueGenerator _code_generator;
};

} // namespace im::user
