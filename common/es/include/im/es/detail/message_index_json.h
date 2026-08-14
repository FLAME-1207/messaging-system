#pragma once

#include <cstdint>
#include <string>

namespace im::es::detail {

std::string BuildMessageIndexBody();

std::string BuildMessageDocumentBody(
    const std::string& user_id,
    const std::string& message_id,
    std::int64_t create_time,
    const std::string& chat_session_id,
    const std::string& content);

std::string BuildMessageSearchBody(
    const std::string& key,
    const std::string& chat_session_id);

} // namespace im::es::detail
