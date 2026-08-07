#pragma once

#include "im/speech/asr_client.h"

#include <functional>
#include <string>

namespace im::speech {

// MockAsrClient：可替换的模拟语音识别实现，通过注入识别处理函数模拟真实平台行为
class MockAsrClient final : public AsrClient {
public:
    // RecognizeHandler：识别处理函数，返回识别文本；模拟失败时返回空字符串并写入 err
    using RecognizeHandler = std::function<std::string(const std::string&, std::string&)>;

    // kDefaultResult：默认行为下非空音频返回的固定识别文本
    static constexpr const char* kDefaultResult = "语音识别模拟结果";

    // MockAsrClient：handler 为空时使用内置默认行为（空音频判定为非法音频）
    explicit MockAsrClient(RecognizeHandler handler = nullptr);

    std::string Recognize(const std::string& speech_data, std::string& err) override;

private:
    RecognizeHandler _handler;
};

} // namespace im::speech
