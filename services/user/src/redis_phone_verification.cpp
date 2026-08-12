#include "im/user/redis_phone_verification.h"

#include "im/logging/logger.h"
#include "im/redis/verification_code_store.h"
#include "im/user/sms_sender.h"

#include <openssl/rand.h>
#include <openssl/sha.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace im::user {
namespace {

std::string GenerateSecureCodeId() {
    std::array<unsigned char, 16> bytes{};
    if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
        return {};
    }

    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (const auto value : bytes) {
        stream << std::setw(2) << static_cast<unsigned int>(value);
    }
    return stream.str();
} // GenerateSecureCodeId：使用 OpenSSL CSPRNG 生成 128 位全局随机验证码 ID

std::string GenerateSecureVerificationCode() {
    std::string code;
    code.reserve(4U);
    while (code.size() < 4U) {
        unsigned char value = 0U;
        if (RAND_bytes(&value, 1) != 1) {
            return {};
        }
        if (value >= 250U) {
            continue;
        }
        code.push_back(static_cast<char>('0' + (value % 10U)));
    }
    return code;
} // GenerateSecureVerificationCode：通过拒绝采样生成无取模偏差的四位数字验证码

bool IsFourDigitCode(const std::string& code) {
    return code.size() == 4U &&
        std::all_of(code.begin(), code.end(), [](char character) {
            return character >= '0' && character <= '9';
        });
} // IsFourDigitCode：校验注入生成器也只能产生四位数字验证码

std::string DigestCode(
    const std::string& code_id,
    const std::string& verification_code) {
    const std::string value = code_id + ":" + verification_code;
    std::array<unsigned char, SHA256_DIGEST_LENGTH> digest{};
    if (SHA256(
            reinterpret_cast<const unsigned char*>(value.data()),
            value.size(),
            digest.data()) == nullptr) {
        return {};
    }

    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (const auto byte : digest) {
        stream << std::setw(2) << static_cast<unsigned int>(byte);
    }
    return stream.str();
} // DigestCode：把验证码 ID 与明文码转换为 Redis 中保存和比较的固定长度摘要

} // namespace

RedisPhoneVerification::RedisPhoneVerification(
    std::shared_ptr<::im::redis::VerificationCodeStore> store,
    std::shared_ptr<SmsSender> sms_sender,
    ValueGenerator code_id_generator,
    ValueGenerator code_generator)
    : _store(std::move(store)),
      _sms_sender(std::move(sms_sender)),
      _code_id_generator(std::move(code_id_generator)),
      _code_generator(std::move(code_generator)) {
    if (_store == nullptr || _sms_sender == nullptr) {
        throw std::invalid_argument("phone verification dependencies must not be null");
    }
    if (_code_id_generator == nullptr) {
        _code_id_generator = GenerateSecureCodeId;
    }
    if (_code_generator == nullptr) {
        _code_generator = GenerateSecureVerificationCode;
    }
} // RedisPhoneVerification：绑定 Redis、短信发送器与可测试注入的安全随机生成器

RequestPhoneCodeResult RedisPhoneVerification::RequestCode(
    const std::string& phone,
    std::string* code_id) {
    if (phone.empty() || code_id == nullptr) {
        return RequestPhoneCodeResult::storage_error;
    }
    code_id->clear();

    constexpr int kMaximumIdAttempts = 3;
    for (int attempt = 0; attempt < kMaximumIdAttempts; ++attempt) {
        const std::string candidate_id = _code_id_generator();
        const std::string candidate_code = _code_generator();
        const std::string digest = DigestCode(candidate_id, candidate_code);
        if (candidate_id.empty() || !IsFourDigitCode(candidate_code) || digest.empty()) {
            return RequestPhoneCodeResult::storage_error;
        }

        const auto issue_result =
            _store->BeginIssue(phone, candidate_id, digest);
        if (issue_result == ::im::redis::VerificationIssueResult::id_collision) {
            continue;
        }
        if (issue_result == ::im::redis::VerificationIssueResult::cooldown) {
            return RequestPhoneCodeResult::cooldown;
        }
        if (issue_result == ::im::redis::VerificationIssueResult::storage_error) {
            return RequestPhoneCodeResult::storage_error;
        }

        bool sent = false;
        try {
            sent = _sms_sender->Send(phone, candidate_code);
        } catch (const std::exception& exception) {
            IM_LOG_ERROR("模拟短信发送发生异常: {}", exception.what());
        } catch (...) {
            IM_LOG_ERROR("模拟短信发送发生未知异常");
        }
        if (!sent) {
            if (!_store->CancelPending(phone, candidate_id)) {
                IM_LOG_ERROR("短信发送失败后 pending 验证码清理未确认完成");
            }
            return RequestPhoneCodeResult::delivery_error;
        }

        if (_store->Activate(phone, candidate_id) !=
            ::im::redis::VerificationActivationResult::activated) {
            return RequestPhoneCodeResult::storage_error;
        }
        *code_id = candidate_id;
        return RequestPhoneCodeResult::issued;
    }
    return RequestPhoneCodeResult::storage_error;
} // RequestCode：原子建立 pending、发送模拟短信并只在可靠激活后交付验证码 ID

ConsumePhoneCodeResult RedisPhoneVerification::Consume(
    const std::string& phone,
    const std::string& code_id,
    const std::string& verification_code) {
    const std::string digest = DigestCode(code_id, verification_code);
    if (digest.empty()) {
        return ConsumePhoneCodeResult::storage_error;
    }

    switch (_store->Consume(phone, code_id, digest)) {
    case ::im::redis::VerificationConsumeResult::consumed:
        return ConsumePhoneCodeResult::consumed;
    case ::im::redis::VerificationConsumeResult::mismatch:
        return ConsumePhoneCodeResult::mismatch;
    case ::im::redis::VerificationConsumeResult::missing:
        return ConsumePhoneCodeResult::missing;
    case ::im::redis::VerificationConsumeResult::storage_error:
        return ConsumePhoneCodeResult::storage_error;
    }
    return ConsumePhoneCodeResult::storage_error;
} // Consume：计算候选摘要并把 Redis 原子消费结果映射为用户服务验证语义

} // namespace im::user
