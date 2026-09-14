#pragma once

#include <QtGlobal>

#include <chrono>

namespace im::qt {

inline constexpr qint64 kMaximumImageBytes = 8LL * 1024LL * 1024LL;
inline constexpr qint64 kMaximumFileBytes = 12LL * 1024LL * 1024LL;
inline constexpr qint64 kMaximumImagePixels = 16LL * 1000LL * 1000LL;
inline constexpr int kMaximumAttachmentFileNameLength = 255;
inline constexpr auto kAttachmentRequestTimeout = std::chrono::seconds{30};

} // namespace im::qt
