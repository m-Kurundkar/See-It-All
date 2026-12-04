#pragma once

#include "db/database.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace seeitall::db {

struct SnapshotRecord {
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

struct DiskScanRecord {
    std::string scanId;
    std::string filePath;
    uint64_t fileSize = 0;
    std::string extension;
    std::string mimeType;
    std::string sha256;
    std::string parentDir;
};

class SnapshotStore {
public:
    explicit SnapshotStore(Database& db);

    void insertSnapshot(const SnapshotRecord& record);
    std::vector<SnapshotRecord> getHistory(uint32_t pid, int64_t fromMs, int64_t toMs) const;

    void insertDiskScanBatch(const std::string& scanId, const std::vector<DiskScanRecord>& records);
    std::vector<std::vector<DiskScanRecord>> findDuplicates(const std::string& scanId) const;

private:
    Database& db_;
};

} // namespace seeitall::db
