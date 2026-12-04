#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace seeitall::core {

/// Identifies file MIME types by inspecting magic bytes in file headers.
class FileIdentifier {
public:
    /// Detects the MIME type from raw header bytes.
    static std::string detectMimeType(std::span<const uint8_t> header);

    /// Reads the header of the file at @p path and detects its MIME type.
    static std::string identifyFile(const std::filesystem::path& path);
};

} // namespace seeitall::core
