#include "core/hasher.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace seeitall::core {
namespace {

TEST(Sha256Test, HashesEmptySpan) {
    EXPECT_EQ(Sha256::hashBytes({}),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST(Sha256Test, HashesKnownVectorAbc) {
    const std::vector<uint8_t> data = {'a', 'b', 'c'};
    EXPECT_EQ(Sha256::hashBytes(data),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256Test, HashesStreamingFileAcrossMultiple64KbChunks) {
    const auto tempDir = std::filesystem::temp_directory_path() / "seeitall_test_sha256";
    std::filesystem::create_directories(tempDir);
    const auto filePath = tempDir / "large_pattern.bin";

    std::vector<uint8_t> payload(150 * 1024, 0x41); // 150 KB of 'A'
    {
        std::ofstream out(filePath, std::ios::binary);
        out.write(reinterpret_cast<const char*>(payload.data()),
                  static_cast<std::streamsize>(payload.size()));
    }

    const std::string expected = Sha256::hashBytes(payload);
    ASSERT_EQ(expected.size(), 64U);
    EXPECT_EQ(Sha256::hashFile(filePath), expected);
    EXPECT_TRUE(Sha256::hashFile(tempDir / "missing.bin").empty());

    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);
}

} // namespace
} // namespace seeitall::core
