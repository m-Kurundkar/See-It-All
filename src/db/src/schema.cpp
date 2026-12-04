#include "db/schema.hpp"

namespace seeitall::db {

void initializeSchema(Database& db) {
    db.execute(R"sql(
        CREATE TABLE IF NOT EXISTS snapshots (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            pid INTEGER NOT NULL,
            timestamp_ms INTEGER NOT NULL,
            ram_bytes INTEGER NOT NULL,
            private_bytes INTEGER NOT NULL,
            cpu_percent REAL NOT NULL,
            disk_read_bytes INTEGER NOT NULL,
            disk_write_bytes INTEGER NOT NULL,
            thread_count INTEGER NOT NULL,
            handle_count INTEGER NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_snapshots_pid_time
            ON snapshots(pid, timestamp_ms);

        CREATE TABLE IF NOT EXISTS disk_scans (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            scan_id TEXT NOT NULL,
            file_path TEXT NOT NULL,
            file_size INTEGER NOT NULL,
            extension TEXT NOT NULL,
            mime_type TEXT NOT NULL,
            sha256 TEXT NOT NULL,
            parent_dir TEXT NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_disk_scans_scan
            ON disk_scans(scan_id);

        CREATE INDEX IF NOT EXISTS idx_disk_scans_hash
            ON disk_scans(scan_id, sha256);
    )sql");
}

} // namespace seeitall::db
