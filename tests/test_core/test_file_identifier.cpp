#include "core/file_identifier.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace seeitall::core {
namespace {

TEST(FileIdentifierTest, DetectsEmptyAndUnknownAsOctetStream) {
    EXPECT_EQ(FileIdentifier::detectMimeType({}), "application/octet-stream");

    const std::array<uint8_t, 8> randomBytes = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    EXPECT_EQ(FileIdentifier::detectMimeType(randomBytes), "application/octet-stream");
}

TEST(FileIdentifierTest, DetectsPeExecutable) {
    std::vector<uint8_t> peHeader(128, 0);
    peHeader[0] = 'M';
    peHeader[1] = 'Z';
    // e_lfanew = 0x50 (80)
    peHeader[0x3C] = 0x50;
    peHeader[0x50] = 'P';
    peHeader[0x51] = 'E';
    peHeader[0x52] = 0x00;
    peHeader[0x53] = 0x00;

    EXPECT_EQ(FileIdentifier::detectMimeType(peHeader),
              "application/vnd.microsoft.portable-executable");
}

TEST(FileIdentifierTest, RejectsTruncatedPeHeader) {
    std::vector<uint8_t> badPe(64, 0);
    badPe[0] = 'M';
    badPe[1] = 'Z';
    badPe[0x3C] = 0x80; // points past buffer
    EXPECT_EQ(FileIdentifier::detectMimeType(badPe), "application/octet-stream");
}

TEST(FileIdentifierTest, DetectsCommonFormats) {
    const std::array<uint8_t, 8> png = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    EXPECT_EQ(FileIdentifier::detectMimeType(png), "image/png");

    const std::array<uint8_t, 4> jpeg = {0xFF, 0xD8, 0xFF, 0xE0};
    EXPECT_EQ(FileIdentifier::detectMimeType(jpeg), "image/jpeg");

    const std::array<uint8_t, 4> zip = {0x50, 0x4B, 0x03, 0x04};
    EXPECT_EQ(FileIdentifier::detectMimeType(zip), "application/zip");

    const std::array<uint8_t, 16> sqlite = {
        'S', 'Q', 'L', 'i', 't', 'e', ' ', 'f', 'o', 'r', 'm', 'a', 't', ' ', '3', '\0'
    };
    EXPECT_EQ(FileIdentifier::detectMimeType(sqlite), "application/vnd.sqlite3");

    const std::array<uint8_t, 7> pdf = {'%', 'P', 'D', 'F', '-', '1', '.'};
    EXPECT_EQ(FileIdentifier::detectMimeType(pdf), "application/pdf");

    const std::array<uint8_t, 6> sevenZip = {0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C};
    EXPECT_EQ(FileIdentifier::detectMimeType(sevenZip), "application/x-7z-compressed");

    const std::array<uint8_t, 6> gif87 = {'G', 'I', 'F', '8', '7', 'a'};
    const std::array<uint8_t, 6> gif89 = {'G', 'I', 'F', '8', '9', 'a'};
    EXPECT_EQ(FileIdentifier::detectMimeType(gif87), "image/gif");
    EXPECT_EQ(FileIdentifier::detectMimeType(gif89), "image/gif");

    const std::array<uint8_t, 3> gzip = {0x1F, 0x8B, 0x08};
    EXPECT_EQ(FileIdentifier::detectMimeType(gzip), "application/gzip");

    const std::array<uint8_t, 12> wav = {
        'R', 'I', 'F', 'F', 0x24, 0x00, 0x00, 0x00, 'W', 'A', 'V', 'E'
    };
    EXPECT_EQ(FileIdentifier::detectMimeType(wav), "audio/wav");

    const std::array<uint8_t, 4> ogg = {'O', 'g', 'g', 'S'};
    EXPECT_EQ(FileIdentifier::detectMimeType(ogg), "application/ogg");

    const std::array<uint8_t, 3> mp3Id3 = {'I', 'D', '3'};
    EXPECT_EQ(FileIdentifier::detectMimeType(mp3Id3), "audio/mpeg");
}

TEST(FileIdentifierTest, IdentifiesFileFromDiskAndHandlesMissingFile) {
    const auto tempDir = std::filesystem::temp_directory_path() / "seeitall_test_file_id";
    std::filesystem::create_directories(tempDir);
    const auto pdfPath = tempDir / "sample.pdf";
    {
        std::ofstream out(pdfPath, std::ios::binary);
        out << "%PDF-1.7\n";
    }

    EXPECT_EQ(FileIdentifier::identifyFile(pdfPath), "application/pdf");
    EXPECT_EQ(FileIdentifier::identifyFile(tempDir / "does_not_exist.bin"),
              "application/octet-stream");

    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);
}

} // namespace
} // namespace seeitall::core
