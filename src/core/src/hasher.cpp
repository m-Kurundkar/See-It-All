#include "core/hasher.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <vector>

namespace seeitall::core {
namespace {

constexpr size_t kSha256DigestBytes = 32;
constexpr size_t kStreamBufferBytes = 64 * 1024;

struct BCryptAlgCloser {
    BCRYPT_ALG_HANDLE handle = nullptr;

    BCryptAlgCloser() = default;
    ~BCryptAlgCloser() {
        if (handle != nullptr) {
            BCryptCloseAlgorithmProvider(handle, 0);
        }
    }

    BCryptAlgCloser(const BCryptAlgCloser&) = delete;
    BCryptAlgCloser& operator=(const BCryptAlgCloser&) = delete;
};

struct BCryptHashCloser {
    BCRYPT_HASH_HANDLE handle = nullptr;

    BCryptHashCloser() = default;
    ~BCryptHashCloser() {
        if (handle != nullptr) {
            BCryptDestroyHash(handle);
        }
    }

    BCryptHashCloser(const BCryptHashCloser&) = delete;
    BCryptHashCloser& operator=(const BCryptHashCloser&) = delete;
};

bool initSha256(BCryptAlgCloser& alg, BCryptHashCloser& hash) {
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(
            &alg.handle, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
        return false;
    }
    if (!BCRYPT_SUCCESS(BCryptCreateHash(
            alg.handle, &hash.handle, nullptr, 0, nullptr, 0, 0))) {
        return false;
    }
    return true;
}

bool feedHash(BCRYPT_HASH_HANDLE hash, std::span<const uint8_t> data) {
    size_t offset = 0;
    const size_t maxChunk = static_cast<size_t>((std::numeric_limits<ULONG>::max)());
    while (offset < data.size()) {
        const size_t remaining = data.size() - offset;
        const auto chunkSize = static_cast<ULONG>((std::min)(remaining, maxChunk));
        // BCryptHashData takes PUCHAR (non-const) in the Win32 header despite not mutating input.
        auto* ptr = const_cast<PUCHAR>(reinterpret_cast<const UCHAR*>(data.data() + offset));
        if (!BCRYPT_SUCCESS(BCryptHashData(hash, ptr, chunkSize, 0))) {
            return false;
        }
        offset += chunkSize;
    }
    return true;
}

std::string finalizeHex(BCRYPT_HASH_HANDLE hash) {
    std::array<uint8_t, kSha256DigestBytes> digest{};
    if (!BCRYPT_SUCCESS(BCryptFinishHash(
            hash, digest.data(), static_cast<ULONG>(digest.size()), 0))) {
        return {};
    }

    static constexpr char kHexDigits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(kSha256DigestBytes * 2);
    for (uint8_t byte : digest) {
        hex.push_back(kHexDigits[(byte >> 4) & 0x0F]);
        hex.push_back(kHexDigits[byte & 0x0F]);
    }
    return hex;
}

} // namespace

std::string Sha256::hashBytes(std::span<const uint8_t> data) {
    BCryptAlgCloser alg;
    BCryptHashCloser hash;
    if (!initSha256(alg, hash)) {
        return {};
    }
    if (!feedHash(hash.handle, data)) {
        return {};
    }
    return finalizeHex(hash.handle);
}

std::string Sha256::hashFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return {};
    }

    BCryptAlgCloser alg;
    BCryptHashCloser hash;
    if (!initSha256(alg, hash)) {
        return {};
    }

    std::vector<uint8_t> buffer(kStreamBufferBytes);
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()),
                  static_cast<std::streamsize>(buffer.size()));
        const auto bytesRead = static_cast<size_t>(file.gcount());
        if (bytesRead > 0) {
            if (!feedHash(hash.handle, std::span<const uint8_t>(buffer.data(), bytesRead))) {
                return {};
            }
        }
    }

    if (file.bad()) {
        return {};
    }

    return finalizeHex(hash.handle);
}

} // namespace seeitall::core
