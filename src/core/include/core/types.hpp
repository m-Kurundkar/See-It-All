#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace seeitall::core {

/// Snapshot of a single running Windows process.
struct ProcessInfo {
    uint32_t pid = 0;
    uint32_t parentPid = 0;
    std::string name;
    std::string exePath;
    uint64_t workingSetBytes = 0;
    uint64_t privateBytes = 0;
    double cpuPercent = 0.0;
    uint32_t threadCount = 0;
    uint32_t handleCount = 0;
    uint64_t diskReadBytes = 0;
    uint64_t diskWriteBytes = 0;
    int64_t startTime = 0;
    double uptimeSeconds = 0.0;
};

/// Hierarchical node in a process tree with aggregated subtree totals.
struct ProcessNode {
    ProcessInfo info;
    std::vector<ProcessNode> children;
    uint64_t totalWorkingSetBytes = 0;
    double totalCpuPercent = 0.0;
    uint32_t totalThreads = 0;
};

/// Metadata for a single file or directory discovered during a disk scan.
struct DiskEntry {
    std::string path;
    uint64_t sizeBytes = 0;
    std::string extension;
    std::string mimeType;
    std::string sha256;
    bool isDirectory = false;
};

/// Configuration options controlling disk analysis behavior.
struct DiskScanOptions {
    bool detectMagicBytes = true;
    bool computeHashesForDuplicates = false;
    size_t topLargestCount = 20;
    uint64_t largeFileThresholdBytes = 100ULL * 1024 * 1024;
};

/// Aggregated results of a recursive disk scan.
struct DiskScanSummary {
    std::string rootPath;
    uint64_t totalSizeBytes = 0;
    uint64_t totalFiles = 0;
    uint64_t totalDirectories = 0;
    std::unordered_map<std::string, uint64_t> sizeByExtension;
    std::unordered_map<std::string, uint64_t> countByExtension;
    std::vector<DiskEntry> largestFiles;
    std::vector<DiskEntry> emptyFiles;
    std::vector<DiskEntry> largeFiles;
    std::vector<std::vector<DiskEntry>> duplicateGroups;
    std::vector<DiskEntry> allEntries;
};

/// Resolved application identity for an executable or process.
struct AppIdentity {
    std::string displayName;
    std::string installDirectory;
    std::string exePath;
    std::string source;
    std::string version;
    std::string publisher;
};

/// Time-series resource sample for a process.
struct ProcessSnapshot {
    uint32_t pid = 0;
    int64_t timestampMs = 0;
    uint64_t ramBytes = 0;
    uint64_t privateBytes = 0;
    double cpuPercent = 0.0;
    uint64_t diskReadBytes = 0;
    uint64_t diskWriteBytes = 0;
    uint32_t threadCount = 0;
    uint32_t handleCount = 0;
};

/// Significant resource change correlated with process/child activity.
struct CorrelationEvent {
    int64_t timestampMs = 0;
    std::string description;
    int64_t ramDeltaBytes = 0;
    int64_t diskReadDeltaBytes = 0;
    uint32_t activeChildCount = 0;
};

} // namespace seeitall::core
