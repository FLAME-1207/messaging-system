#pragma once

#include "notify.pb.h"

#include <string>

namespace im::gateway {

class NotificationSink {
public:
    virtual ~NotificationSink() = default; // ~NotificationSink：通过接口安全释放通知发送适配器
    virtual bool Send(
        const std::string& user_id,
        const bite_im::NotifyMessage& notification) = 0;
};

} // namespace im::gateway
