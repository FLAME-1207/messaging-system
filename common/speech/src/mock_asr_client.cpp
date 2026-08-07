#include "im/speech/mock_asr_client.h"

#include <utility>

namespace im::speech {

MockAsrClient::MockAsrClient(RecognizeHandler handler)
    : _handler(std::move(handler)) {
} // MockAsrClient：保存注入的识别处理函数，缺省时使用内置默认行为

std::string MockAsrClient::Recognize(const std::string& speech_data, std::string& err) {
    if (_handler != nullptr) {
        return _handler(speech_data, err);
    }
    if (speech_data.empty()) {
        err = "非法音频数据：音频内容为空";
        return std::string();
    }
    return kDefaultResult;
} // Recognize：有注入处理函数时转发给处理函数，否则按默认行为返回固定文本或非法音频错误

} // namespace im::speech
