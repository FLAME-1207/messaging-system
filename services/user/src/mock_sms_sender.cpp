#include "im/user/mock_sms_sender.h"

#include <utility>

namespace im::user {

MockSmsSender::MockSmsSender(SendHandler handler)
    : _handler(std::move(handler)) {
} // MockSmsSender：保存可注入的短信发送处理函数并默认使用静默成功行为

bool MockSmsSender::Send(
    const std::string& phone,
    const std::string& verification_code) {
    if (_handler != nullptr) {
        return _handler(phone, verification_code);
    }
    return !phone.empty() && !verification_code.empty();
} // Send：调用测试处理函数或在参数完整时模拟短信平台发送成功

} // namespace im::user
