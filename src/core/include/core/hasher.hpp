#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace seeitall::core {

/// Computes SHA-256 digests using Windows CNG (bcrypt).
class Sha256 {
public:
    /// Returns the lowercase 64-character hex SHA-256 digest of @p data,
    /// or an empty string if hashing fails.
    static std::string hashBytes(std::span<const uint8_t> data);

    /// Streams @p path in 64KB chunks and returns its lowercase 64-character hex
    /// SHA-256 digest, or an empty string if the file cannot be read or hashing fails.
    static std::string hashFile(const std::filesystem::path& path);
};

} // namespace seeitall::core
