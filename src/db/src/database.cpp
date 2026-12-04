#include "db/database.hpp"

#include <sqlite3.h>

#include <stdexcept>
#include <string>
#include <utility>

namespace seeitall::db {

namespace {

[[noreturn]] void throwSqliteError(sqlite3* db, const char* context) {
    const char* msg = db ? sqlite3_errmsg(db) : "unknown sqlite error";
    throw std::runtime_error(std::string(context) + ": " + msg);
}

void checkStmtResult(sqlite3_stmt* stmt, int rc, const char* context) {
    if (rc != SQLITE_OK) {
        sqlite3* db = stmt ? sqlite3_db_handle(stmt) : nullptr;
        throwSqliteError(db, context);
    }
}

} // namespace

Statement::Statement(sqlite3_stmt* stmt) noexcept
    : stmt_(stmt) {}

Statement::~Statement() {
    if (stmt_) {
        sqlite3_finalize(stmt_);
    }
}

Statement::Statement(Statement&& other) noexcept
    : stmt_(std::exchange(other.stmt_, nullptr)) {}

Statement& Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {
        if (stmt_) {
            sqlite3_finalize(stmt_);
        }
        stmt_ = std::exchange(other.stmt_, nullptr);
    }
    return *this;
}

void Statement::bindInt64(int index, int64_t value) {
    checkStmtResult(stmt_, sqlite3_bind_int64(stmt_, index, value), "sqlite3_bind_int64 failed");
}

void Statement::bindDouble(int index, double value) {
    checkStmtResult(stmt_, sqlite3_bind_double(stmt_, index, value), "sqlite3_bind_double failed");
}

void Statement::bindText(int index, std::string_view value) {
    const char* data = value.empty() ? "" : value.data();
    const int size = static_cast<int>(value.size());
    checkStmtResult(
        stmt_,
        sqlite3_bind_text(stmt_, index, data, size, SQLITE_TRANSIENT),
        "sqlite3_bind_text failed"
    );
}

void Statement::bindNull(int index) {
    checkStmtResult(stmt_, sqlite3_bind_null(stmt_, index), "sqlite3_bind_null failed");
}

bool Statement::step() {
    const int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) {
        return true;
    }
    if (rc == SQLITE_DONE) {
        return false;
    }
    throwSqliteError(stmt_ ? sqlite3_db_handle(stmt_) : nullptr, "sqlite3_step failed");
}

void Statement::reset() {
    checkStmtResult(stmt_, sqlite3_reset(stmt_), "sqlite3_reset failed");
}

int64_t Statement::columnInt64(int index) const {
    return sqlite3_column_int64(stmt_, index);
}

double Statement::columnDouble(int index) const {
    return sqlite3_column_double(stmt_, index);
}

std::string Statement::columnText(int index) const {
    const unsigned char* text = sqlite3_column_text(stmt_, index);
    if (!text) {
        return {};
    }
    const int bytes = sqlite3_column_bytes(stmt_, index);
    return std::string(reinterpret_cast<const char*>(text), static_cast<size_t>(bytes));
}

Database::Database(std::string_view path) {
    const std::string pathStr(path);
    const int rc = sqlite3_open_v2(
        pathStr.c_str(),
        &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
        nullptr
    );
    if (rc != SQLITE_OK) {
        const std::string errMsg = db_ ? sqlite3_errmsg(db_) : "sqlite3_open_v2 failed";
        if (db_) {
            sqlite3_close_v2(db_);
            db_ = nullptr;
        }
        throw std::runtime_error("Failed to open database '" + pathStr + "': " + errMsg);
    }

    execute("PRAGMA journal_mode=WAL;");
}

Database::~Database() {
    if (db_) {
        sqlite3_close_v2(db_);
    }
}

Database::Database(Database&& other) noexcept
    : db_(std::exchange(other.db_, nullptr)) {}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        if (db_) {
            sqlite3_close_v2(db_);
        }
        db_ = std::exchange(other.db_, nullptr);
    }
    return *this;
}

void Database::execute(std::string_view sql) {
    const std::string sqlStr(sql);
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db_, sqlStr.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        const std::string message = errMsg ? errMsg : sqlite3_errmsg(db_);
        if (errMsg) {
            sqlite3_free(errMsg);
        }
        throw std::runtime_error("SQL execution failed: " + message);
    }
}

Statement Database::prepare(std::string_view sql) {
    sqlite3_stmt* stmt = nullptr;
    const char* data = sql.empty() ? "" : sql.data();
    const int rc = sqlite3_prepare_v2(db_, data, static_cast<int>(sql.size()), &stmt, nullptr);
    if (rc != SQLITE_OK) {
        if (stmt) {
            sqlite3_finalize(stmt);
        }
        throwSqliteError(db_, "sqlite3_prepare_v2 failed");
    }
    return Statement(stmt);
}

} // namespace seeitall::db
