#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <stop_token>

namespace seeitall::core {

/// Recursively scans directories to collect size, extension, MIME, and duplicate metrics.
class DiskAnalyzer {
public:
    using ProgressCallback = std::function<void(uint64_t filesScanned, uint64_t bytesScanned)>;

    /// Recursively scans @p root according to @p options.
    DiskScanSummary scanDirectory(const std::filesystem::path& root,
                                  const DiskScanOptions& options = {},
                                  ProgressCallback progress = nullptr,
                                  std::stop_token stopToken = {});

    /// Launches scanDirectory asynchronously on a background thread.
    std::future<DiskScanSummary> scanDirectoryAsync(const std::filesystem::path& root,
                                                      const DiskScanOptions& options = {},
                                                      ProgressCallback progress = nullptr);
};

} // namespace seeitall::core
