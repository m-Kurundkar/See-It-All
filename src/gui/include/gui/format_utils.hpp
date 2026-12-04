#pragma once

#include <QString>

#include <cstdint>

namespace seeitall::gui {

/// Formats a byte count into a human-readable string (B, KB, MB, GB, TB).
inline QString formatBytes(uint64_t bytes) {
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = kKiB * 1024.0;
    constexpr double kGiB = kMiB * 1024.0;
    constexpr double kTiB = kGiB * 1024.0;

    const double value = static_cast<double>(bytes);
    if (value >= kTiB) {
        return QStringLiteral("%1 TB").arg(value / kTiB, 0, 'f', 2);
    }
    if (value >= kGiB) {
        return QStringLiteral("%1 GB").arg(value / kGiB, 0, 'f', 2);
    }
    if (value >= kMiB) {
        return QStringLiteral("%1 MB").arg(value / kMiB, 0, 'f', 1);
    }
    if (value >= kKiB) {
        return QStringLiteral("%1 KB").arg(value / kKiB, 0, 'f', 1);
    }
    return QStringLiteral("%1 B").arg(bytes);
}

/// Formats a signed byte delta with an explicit + or - prefix.
inline QString formatSignedBytes(int64_t deltaBytes) {
    if (deltaBytes >= 0) {
        return QStringLiteral("+%1").arg(formatBytes(static_cast<uint64_t>(deltaBytes)));
    }
    const uint64_t absVal = static_cast<uint64_t>(-deltaBytes);
    return QStringLiteral("-%1").arg(formatBytes(absVal));
}

/// Formats an uptime duration in seconds as HH:MM:SS or Xd HH:MM:SS.
inline QString formatDuration(double seconds) {
    if (seconds < 0.0) {
        return QStringLiteral("00:00:00");
    }
    const auto totalSec = static_cast<uint64_t>(seconds);
    const uint64_t days = totalSec / 86400;
    const uint64_t hours = (totalSec % 86400) / 3600;
    const uint64_t minutes = (totalSec % 3600) / 60;
    const uint64_t secs = totalSec % 60;

    if (days > 0) {
        return QStringLiteral("%1d %2:%3:%4")
            .arg(days)
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

} // namespace seeitall::gui
