#pragma once

#include "im/user/sms_sender.h"

#include <functional>
#include <string>

namespace im::user {

class MockSmsSender final : public SmsSender {
public:
    using SendHandler =
        std::function<bool(const std::string&, const std::string&)>;

    explicit MockSmsSender(SendHandler handler = nullptr);

    bool Send(
        const std::string& phone,
        const std::string& verification_code) override;

private:
    SendHandler _handler;
};

} // namespace im::user
