#pragma once

#include <memory>
#include <string>

namespace im::speech {

// AsrClient：语音识别客户端抽象接口，后续可替换为真实语音平台 SDK 实现
class AsrClient {
public:
    using ptr = std::shared_ptr<AsrClient>;

    virtual ~AsrClient() = default;

    // Recognize：把 PCM 语音数据识别为文本，失败返回空字符串并写入 err
    virtual std::string Recognize(const std::string& speech_data, std::string& err) = 0;
};

} // namespace im::speech
