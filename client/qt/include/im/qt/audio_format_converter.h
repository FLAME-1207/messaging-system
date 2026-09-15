#pragma once

#include <QAudioFormat>
#include <QByteArray>
#include <QString>

namespace im::qt {

[[nodiscard]] bool isConvertiblePcmFormat(const QAudioFormat& format);

[[nodiscard]] QByteArray convertPcmFormat(
    const QByteArray& source,
    const QAudioFormat& sourceFormat,
    const QAudioFormat& targetFormat,
    QString* errorMessage = nullptr);

} // namespace im::qt
