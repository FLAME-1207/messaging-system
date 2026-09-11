#pragma once

#include "im/qt/session_service.h"

#include "base.qpb.h"

namespace im::qt {

[[nodiscard]] bool mapSessionInfo(const bite_im::ChatSessionInfo& source,
                                  ChatSessionSummary* session,
                                  QString* errorMessage = nullptr);
[[nodiscard]] bool mapSessionUser(const bite_im::UserInfo& source,
                                  FriendUser* user);

} // namespace im::qt
