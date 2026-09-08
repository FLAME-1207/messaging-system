#include "im/user/development_phone_code.h"

#include <algorithm>

namespace im::user {

std::optional<std::string> ParseDevelopmentPhoneCode(
    const char* environmentValue,
    std::string* errorMessage) {
    if (errorMessage != nullptr) {
        errorMessage->clear();
    }
    if (environmentValue == nullptr) {
        return std::nullopt;
    }

    const std::string code(environmentValue);
    const bool valid = code.size() == 4
        && std::all_of(code.begin(), code.end(), [](unsigned char character) {
               return character >= '0' && character <= '9';
           }); // valid：确保开发验证码只包含与服务协议一致的 ASCII 数字
    if (!valid) {
        if (errorMessage != nullptr) {
            *errorMessage = "IM_DEV_SMS_CODE must contain exactly four digits";
        }
        return std::nullopt;
    }
    return code;
} // ParseDevelopmentPhoneCode：区分未配置、严格四位数字和无效的开发验证码配置

} // namespace im::user
