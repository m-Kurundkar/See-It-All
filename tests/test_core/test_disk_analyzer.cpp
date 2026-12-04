#include "core/disk_analyzer.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stop_token>
#include <string>
#include <vector>

namespace seeitall::core {
namespace {

class DiskAnalyzerTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = std::filesystem::temp_directory_path() / "seeitall_test_disk_analyzer";
        std::error_code ec;
        std::filesystem::remove_all(root_, ec);
        std::filesystem::create_directories(root_ / "sub");
    }

    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(root_, ec);
    }

    void writeFile(const std::filesystem::path& relPath, const std::string& content) {
        std::ofstream out(root_ / relPath, std::ios::binary);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    std::filesystem::path root_;
};

TEST_F(DiskAnalyzerTest, ScansCountsSizesEmptyFilesAndDuplicates) {
    writeFile("empty.txt", "");
    writeFile("noext", "12345");
    writeFile("dup1.DLL", "duplicate-payload-data");
    writeFile("sub/dup2.dll", "duplicate-payload-data");
    writeFile("sub/same_size_diff.bin", "different-payload-data"); // same 22 bytes

    DiskScanOptions options;
    options.computeHashesForDuplicates = true;
    options.topLargestCount = 2;
    options.largeFileThresholdBytes = 10;

    uint64_t lastFiles = 0;
    uint64_t lastBytes = 0;
    DiskAnalyzer analyzer;
    const DiskScanSummary summary = analyzer.scanDirectory(
        root_,
        options,
        [&](uint64_t files, uint64_t bytes) {
            lastFiles = files;
            lastBytes = bytes;
        });

    EXPECT_EQ(summary.totalDirectories, 1U);
    EXPECT_EQ(summary.totalFiles, 5U);
    EXPECT_EQ(summary.totalSizeBytes, 5U + 22U + 22U + 22U);
    EXPECT_EQ(lastFiles, summary.totalFiles);
    EXPECT_EQ(lastBytes, summary.totalSizeBytes);

    EXPECT_EQ(summary.countByExtension.at(".txt"), 1U);
    EXPECT_EQ(summary.sizeByExtension.at(".txt"), 0U);
    EXPECT_EQ(summary.countByExtension.at("(none)"), 1U);
    EXPECT_EQ(summary.sizeByExtension.at("(none)"), 5U);
    EXPECT_EQ(summary.countByExtension.at(".dll"), 2U);
    EXPECT_EQ(summary.sizeByExtension.at(".dll"), 44U);

    ASSERT_EQ(summary.emptyFiles.size(), 1U);
    EXPECT_EQ(summary.emptyFiles[0].sizeBytes, 0U);

    EXPECT_EQ(summary.largeFiles.size(), 3U);
    EXPECT_EQ(summary.largestFiles.size(), 2U);
    EXPECT_EQ(summary.largestFiles[0].sizeBytes, 22U);

    ASSERT_EQ(summary.duplicateGroups.size(), 1U);
    EXPECT_EQ(summary.duplicateGroups[0].size(), 2U);
    EXPECT_FALSE(summary.duplicateGroups[0][0].sha256.empty());
    EXPECT_EQ(summary.duplicateGroups[0][0].sha256, summary.duplicateGroups[0][1].sha256);
}

TEST_F(DiskAnalyzerTest, RespectsStopTokenAndAsyncExecution) {
    writeFile("a.txt", "hello");
    writeFile("b.txt", "world");

    std::stop_source stopSource;
    stopSource.request_stop();

    DiskAnalyzer analyzer;
    const DiskScanSummary stopped = analyzer.scanDirectory(
        root_, {}, nullptr, stopSource.get_token());
    EXPECT_EQ(stopped.totalFiles, 0U);

    auto future = analyzer.scanDirectoryAsync(root_);
    const DiskScanSummary asyncSummary = future.get();
    EXPECT_EQ(asyncSummary.totalFiles, 2U);
    EXPECT_EQ(asyncSummary.totalSizeBytes, 10U);
}

} // namespace
} // namespace seeitall::core
