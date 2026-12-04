#include "db/database.hpp"
#include "db/schema.hpp"
#include "db/snapshot_store.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using seeitall::db::Database;
using seeitall::db::DiskScanRecord;
using seeitall::db::SnapshotRecord;
using seeitall::db::SnapshotStore;
using seeitall::db::initializeSchema;

TEST(DatabaseTest, SchemaCreationIsIdempotentAndCreatesTablesAndIndexes) {
    Database db(":memory:");
    EXPECT_NO_THROW(initializeSchema(db));
    EXPECT_NO_THROW(initializeSchema(db));

    auto checkObject = [&db](const std::string& type, const std::string& name) {
        auto stmt = db.prepare(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = ?1 AND name = ?2;"
        );
        stmt.bindText(1, type);
        stmt.bindText(2, name);
        if (!stmt.step()) {
            return false;
        }
        return stmt.columnInt64(0) == 1;
    };

    EXPECT_TRUE(checkObject("table", "snapshots"));
    EXPECT_TRUE(checkObject("table", "disk_scans"));
    EXPECT_TRUE(checkObject("index", "idx_snapshots_pid_time"));
    EXPECT_TRUE(checkObject("index", "idx_disk_scans_scan"));
    EXPECT_TRUE(checkObject("index", "idx_disk_scans_hash"));
}

TEST(SnapshotStoreTest, InsertAndQuerySnapshotHistory) {
    Database db(":memory:");
    initializeSchema(db);
    SnapshotStore store(db);

    SnapshotRecord r1{100, 1000, 1024, 512, 12.5, 100, 200, 4, 50};
    SnapshotRecord r2{100, 2000, 2048, 1024, 25.0, 300, 400, 6, 60};
    SnapshotRecord r3{100, 3000, 4096, 2048, 50.5, 500, 600, 8, 70};
    SnapshotRecord otherPid{200, 2000, 8192, 4096, 5.0, 10, 20, 2, 10};

    store.insertSnapshot(r3);
    store.insertSnapshot(r1);
    store.insertSnapshot(r2);
    store.insertSnapshot(otherPid);

    auto history = store.getHistory(100, 1000, 2500);
    ASSERT_EQ(history.size(), 2u);

    EXPECT_EQ(history[0].pid, 100u);
    EXPECT_EQ(history[0].timestampMs, 1000);
    EXPECT_EQ(history[0].ramBytes, 1024u);
    EXPECT_EQ(history[0].privateBytes, 512u);
    EXPECT_DOUBLE_EQ(history[0].cpuPercent, 12.5);
    EXPECT_EQ(history[0].diskReadBytes, 100u);
    EXPECT_EQ(history[0].diskWriteBytes, 200u);
    EXPECT_EQ(history[0].threadCount, 4u);
    EXPECT_EQ(history[0].handleCount, 50u);

    EXPECT_EQ(history[1].timestampMs, 2000);
    EXPECT_EQ(history[1].ramBytes, 2048u);

    auto fullHistory = store.getHistory(100, 0, 5000);
    ASSERT_EQ(fullHistory.size(), 3u);
    EXPECT_EQ(fullHistory[2].timestampMs, 3000);

    auto emptyHistory = store.getHistory(999, 0, 5000);
    EXPECT_TRUE(emptyHistory.empty());
}

TEST(SnapshotStoreTest, InsertDiskScanBatchAndFindDuplicates) {
    Database db(":memory:");
    initializeSchema(db);
    SnapshotStore store(db);

    store.insertDiskScanBatch("scan-1", {});

    std::vector<DiskScanRecord> scan1Records = {
        {"scan-1", "C:/a/dup1_a.bin", 1024, ".bin", "application/octet-stream", "hash_aaa", "C:/a"},
        {"scan-1", "C:/b/dup1_b.bin", 1024, ".bin", "application/octet-stream", "hash_aaa", "C:/b"},
        {"scan-1", "C:/a/unique.txt", 256, ".txt", "text/plain", "hash_unique", "C:/a"},
        {"scan-1", "C:/c/dup2_a.png", 4096, ".png", "image/png", "hash_bbb", "C:/c"},
        {"scan-1", "C:/d/dup2_b.png", 4096, ".png", "image/png", "hash_bbb", "C:/d"},
        {"scan-1", "C:/e/dup2_c.png", 4096, ".png", "image/png", "hash_bbb", "C:/e"},
        {"scan-1", "C:/f/unhashed1.dat", 128, ".dat", "application/octet-stream", "", "C:/f"},
        {"scan-1", "C:/g/unhashed2.dat", 128, ".dat", "application/octet-stream", "", "C:/g"},
    };
    store.insertDiskScanBatch("scan-1", scan1Records);

    // Different scan_id with the same hash must not mix with scan-1.
    std::vector<DiskScanRecord> scan2Records = {
        {"scan-2", "C:/other/dup1_c.bin", 1024, ".bin", "application/octet-stream", "hash_aaa", "C:/other"},
    };
    store.insertDiskScanBatch("scan-2", scan2Records);

    auto duplicates = store.findDuplicates("scan-1");
    ASSERT_EQ(duplicates.size(), 2u);

    // Ordered by sha256 ASC, file_path ASC
    ASSERT_EQ(duplicates[0].size(), 2u);
    EXPECT_EQ(duplicates[0][0].sha256, "hash_aaa");
    EXPECT_EQ(duplicates[0][0].filePath, "C:/a/dup1_a.bin");
    EXPECT_EQ(duplicates[0][1].filePath, "C:/b/dup1_b.bin");

    ASSERT_EQ(duplicates[1].size(), 3u);
    EXPECT_EQ(duplicates[1][0].sha256, "hash_bbb");
    EXPECT_EQ(duplicates[1][0].filePath, "C:/c/dup2_a.png");
    EXPECT_EQ(duplicates[1][1].filePath, "C:/d/dup2_b.png");
    EXPECT_EQ(duplicates[1][2].filePath, "C:/e/dup2_c.png");

    EXPECT_TRUE(store.findDuplicates("scan-2").empty());
}
