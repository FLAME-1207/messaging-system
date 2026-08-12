#pragma once

#include <string>

namespace im::user {

class SmsSender {
public:
    virtual ~SmsSender() = default; // ~SmsSender：允许通过短信发送抽象安全销毁模拟或正式适配器

    virtual bool Send(
        const std::string& phone,
        const std::string& verification_code) = 0;
};

} // namespace im::user
