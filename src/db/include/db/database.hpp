#pragma once

#include <cstdint>
#include <string>
#include <string_view>

struct sqlite3;
struct sqlite3_stmt;

namespace seeitall::db {

class Statement {
public:
    Statement() noexcept = default;
    explicit Statement(sqlite3_stmt* stmt) noexcept;
    ~Statement();

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& other) noexcept;
    Statement& operator=(Statement&& other) noexcept;

    void bindInt64(int index, int64_t value);
    void bindDouble(int index, double value);
    void bindText(int index, std::string_view value);
    void bindNull(int index);

    bool step();
    void reset();

    int64_t columnInt64(int index) const;
    double columnDouble(int index) const;
    std::string columnText(int index) const;

private:
    sqlite3_stmt* stmt_ = nullptr;
};

class Database {
public:
    explicit Database(std::string_view path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&& other) noexcept;
    Database& operator=(Database&& other) noexcept;

    void execute(std::string_view sql);
    Statement prepare(std::string_view sql);

    sqlite3* handle() const noexcept { return db_; }

private:
    sqlite3* db_ = nullptr;
};

} // namespace seeitall::db
