#include "core/file_identifier.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <vector>

namespace seeitall::core {
namespace {

bool startsWith(std::span<const uint8_t> data, std::span<const uint8_t> prefix) {
    return data.size() >= prefix.size() &&
           std::equal(prefix.begin(), prefix.end(), data.begin());
}

bool startsWithStr(std::span<const uint8_t> data, const char* str, size_t len) {
    if (data.size() < len) {
        return false;
    }
    return std::memcmp(data.data(), str, len) == 0;
}

bool isPeExecutable(std::span<const uint8_t> header) {
    // DOS header is at least 64 bytes; e_lfanew is a 4-byte LE offset at 0x3C.
    if (header.size() < 64 || header[0] != 'M' || header[1] != 'Z') {
        return false;
    }
    const uint32_t peOffset =
        static_cast<uint32_t>(header[0x3C]) |
        (static_cast<uint32_t>(header[0x3D]) << 8) |
        (static_cast<uint32_t>(header[0x3E]) << 16) |
        (static_cast<uint32_t>(header[0x3F]) << 24);

    if (peOffset > header.size() - 4) {
        return false;
    }
    return header[peOffset] == 'P' &&
           header[peOffset + 1] == 'E' &&
           header[peOffset + 2] == 0 &&
           header[peOffset + 3] == 0;
}

} // namespace

std::string FileIdentifier::detectMimeType(std::span<const uint8_t> header) {
    if (header.empty()) {
        return "application/octet-stream";
    }

    if (isPeExecutable(header)) {
        return "application/vnd.microsoft.portable-executable";
    }

    static constexpr std::array<uint8_t, 8> kPngMagic = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
    };
    if (startsWith(header, kPngMagic)) {
        return "image/png";
    }

    static constexpr std::array<uint8_t, 3> kJpegMagic = {0xFF, 0xD8, 0xFF};
    if (startsWith(header, kJpegMagic)) {
        return "image/jpeg";
    }

    static constexpr std::array<uint8_t, 4> kZipMagic = {0x50, 0x4B, 0x03, 0x04};
    static constexpr std::array<uint8_t, 4> kZipEmptyMagic = {0x50, 0x4B, 0x05, 0x06};
    static constexpr std::array<uint8_t, 4> kZipSpannedMagic = {0x50, 0x4B, 0x07, 0x08};
    if (startsWith(header, kZipMagic) ||
        startsWith(header, kZipEmptyMagic) ||
        startsWith(header, kZipSpannedMagic)) {
        return "application/zip";
    }

    static constexpr char kSqliteMagic[] = "SQLite format 3\0";
    if (startsWithStr(header, kSqliteMagic, 16)) {
        return "application/vnd.sqlite3";
    }

    if (startsWithStr(header, "%PDF-", 5)) {
        return "application/pdf";
    }

    static constexpr std::array<uint8_t, 6> k7zMagic = {
        0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C
    };
    if (startsWith(header, k7zMagic)) {
        return "application/x-7z-compressed";
    }

    if (startsWithStr(header, "GIF87a", 6) || startsWithStr(header, "GIF89a", 6)) {
        return "image/gif";
    }

    static constexpr std::array<uint8_t, 2> kGzipMagic = {0x1F, 0x8B};
    if (startsWith(header, kGzipMagic)) {
        return "application/gzip";
    }

    if (header.size() >= 12 &&
        startsWithStr(header, "RIFF", 4) &&
        std::memcmp(header.data() + 8, "WAVE", 4) == 0) {
        return "audio/wav";
    }

    if (startsWithStr(header, "OggS", 4)) {
        return "application/ogg";
    }

    if (startsWithStr(header, "ID3", 3) ||
        (header.size() >= 2 && header[0] == 0xFF &&
         (header[1] == 0xFB || header[1] == 0xF3 || header[1] == 0xF2))) {
        return "audio/mpeg";
    }

    return "application/octet-stream";
}

std::string FileIdentifier::identifyFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return "application/octet-stream";
    }

    constexpr size_t kInitialReadSize = 4096;
    std::vector<uint8_t> buffer(kInitialReadSize);
    file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
    const auto bytesRead = static_cast<size_t>(file.gcount());
    buffer.resize(bytesRead);

    // If MZ header points beyond the initial 4KB buffer, read up to e_lfanew + 4.
    if (bytesRead >= 64 && buffer[0] == 'M' && buffer[1] == 'Z') {
        const uint32_t peOffset =
            static_cast<uint32_t>(buffer[0x3C]) |
            (static_cast<uint32_t>(buffer[0x3D]) << 8) |
            (static_cast<uint32_t>(buffer[0x3E]) << 16) |
            (static_cast<uint32_t>(buffer[0x3F]) << 24);
        constexpr uint32_t kMaxPeOffset = 1024U * 1024U;
        if (peOffset >= bytesRead && peOffset <= kMaxPeOffset) {
            const size_t needed = static_cast<size_t>(peOffset) + 4;
            buffer.resize(needed);
            file.clear();
            file.read(reinterpret_cast<char*>(buffer.data() + bytesRead),
                      static_cast<std::streamsize>(needed - bytesRead));
            const auto extraRead = static_cast<size_t>(file.gcount());
            buffer.resize(bytesRead + extraRead);
        }
    }

    return detectMimeType(buffer);
}

} // namespace seeitall::core
