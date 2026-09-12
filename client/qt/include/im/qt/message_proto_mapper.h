#pragma once

#include "im/qt/message_service.h"

#include "base.qpb.h"

namespace im::qt {

[[nodiscard]] bool mapMessageInfo(const bite_im::MessageInfo& source,
                                  ChatMessage* message,
                                  QString* errorMessage = nullptr);

} // namespace im::qt
