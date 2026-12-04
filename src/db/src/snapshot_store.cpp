#include "db/snapshot_store.hpp"

namespace seeitall::db {

SnapshotStore::SnapshotStore(Database& db)
    : db_(db) {}

void SnapshotStore::insertSnapshot(const SnapshotRecord& record) {
    Statement stmt = db_.prepare(
        "INSERT INTO snapshots "
        "(pid, timestamp_ms, ram_bytes, private_bytes, cpu_percent, "
        "disk_read_bytes, disk_write_bytes, thread_count, handle_count) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9);"
    );

    stmt.bindInt64(1, static_cast<int64_t>(record.pid));
    stmt.bindInt64(2, record.timestampMs);
    stmt.bindInt64(3, static_cast<int64_t>(record.ramBytes));
    stmt.bindInt64(4, static_cast<int64_t>(record.privateBytes));
    stmt.bindDouble(5, record.cpuPercent);
    stmt.bindInt64(6, static_cast<int64_t>(record.diskReadBytes));
    stmt.bindInt64(7, static_cast<int64_t>(record.diskWriteBytes));
    stmt.bindInt64(8, static_cast<int64_t>(record.threadCount));
    stmt.bindInt64(9, static_cast<int64_t>(record.handleCount));
    stmt.step();
}

std::vector<SnapshotRecord> SnapshotStore::getHistory(uint32_t pid, int64_t fromMs, int64_t toMs) const {
    Statement stmt = db_.prepare(
        "SELECT pid, timestamp_ms, ram_bytes, private_bytes, cpu_percent, "
        "disk_read_bytes, disk_write_bytes, thread_count, handle_count "
        "FROM snapshots "
        "WHERE pid = ?1 AND timestamp_ms >= ?2 AND timestamp_ms <= ?3 "
        "ORDER BY timestamp_ms ASC;"
    );

    stmt.bindInt64(1, static_cast<int64_t>(pid));
    stmt.bindInt64(2, fromMs);
    stmt.bindInt64(3, toMs);

    std::vector<SnapshotRecord> results;
    while (stmt.step()) {
        SnapshotRecord rec;
        rec.pid = static_cast<uint32_t>(stmt.columnInt64(0));
        rec.timestampMs = stmt.columnInt64(1);
        rec.ramBytes = static_cast<uint64_t>(stmt.columnInt64(2));
        rec.privateBytes = static_cast<uint64_t>(stmt.columnInt64(3));
        rec.cpuPercent = stmt.columnDouble(4);
        rec.diskReadBytes = static_cast<uint64_t>(stmt.columnInt64(5));
        rec.diskWriteBytes = static_cast<uint64_t>(stmt.columnInt64(6));
        rec.threadCount = static_cast<uint32_t>(stmt.columnInt64(7));
        rec.handleCount = static_cast<uint32_t>(stmt.columnInt64(8));
        results.push_back(rec);
    }
    return results;
}

void SnapshotStore::insertDiskScanBatch(
    const std::string& scanId,
    const std::vector<DiskScanRecord>& records
) {
    if (records.empty()) {
        return;
    }

    db_.execute("BEGIN TRANSACTION;");
    try {
        Statement stmt = db_.prepare(
            "INSERT INTO disk_scans "
            "(scan_id, file_path, file_size, extension, mime_type, sha256, parent_dir) "
            "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7);"
        );

        for (const auto& rec : records) {
            stmt.reset();
            stmt.bindText(1, scanId);
            stmt.bindText(2, rec.filePath);
            stmt.bindInt64(3, static_cast<int64_t>(rec.fileSize));
            stmt.bindText(4, rec.extension);
            stmt.bindText(5, rec.mimeType);
            stmt.bindText(6, rec.sha256);
            stmt.bindText(7, rec.parentDir);
            stmt.step();
        }
        db_.execute("COMMIT;");
    } catch (...) {
        try {
            db_.execute("ROLLBACK;");
        } catch (...) {
        }
        throw;
    }
}

std::vector<std::vector<DiskScanRecord>> SnapshotStore::findDuplicates(const std::string& scanId) const {
    Statement stmt = db_.prepare(
        "SELECT scan_id, file_path, file_size, extension, mime_type, sha256, parent_dir "
        "FROM disk_scans "
        "WHERE scan_id = ?1 "
        "  AND sha256 != '' "
        "  AND sha256 IN ("
        "      SELECT sha256 "
        "      FROM disk_scans "
        "      WHERE scan_id = ?1 AND sha256 != '' "
        "      GROUP BY sha256 "
        "      HAVING COUNT(*) > 1"
        "  ) "
        "ORDER BY sha256 ASC, file_path ASC;"
    );

    stmt.bindText(1, scanId);

    std::vector<std::vector<DiskScanRecord>> groups;
    std::string currentHash;

    while (stmt.step()) {
        DiskScanRecord rec;
        rec.scanId = stmt.columnText(0);
        rec.filePath = stmt.columnText(1);
        rec.fileSize = static_cast<uint64_t>(stmt.columnInt64(2));
        rec.extension = stmt.columnText(3);
        rec.mimeType = stmt.columnText(4);
        rec.sha256 = stmt.columnText(5);
        rec.parentDir = stmt.columnText(6);

        if (groups.empty() || rec.sha256 != currentHash) {
            currentHash = rec.sha256;
            groups.emplace_back();
        }
        groups.back().push_back(std::move(rec));
    }

    return groups;
}

} // namespace seeitall::db
