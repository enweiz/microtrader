#pragma once

#include <string>
#include <functional>
#include <vector>
#include <cstdint>
#include <sqlite3.h>

namespace MicroTrader {

// ============================================================
// Thin RAII wrapper over SQLite3 C API
// ============================================================

class SqliteDB {
public:
    SqliteDB();
    ~SqliteDB();

    // Disable copy, allow move
    SqliteDB(const SqliteDB&) = delete;
    SqliteDB& operator=(const SqliteDB&) = delete;
    SqliteDB(SqliteDB&& other) noexcept;
    SqliteDB& operator=(SqliteDB&& other) noexcept;

    // Open database. Creates file if not exists.
    bool open(const std::string& path);

    // Close database
    void close();

    // Execute SQL without result
    bool exec(const std::string& sql);

    // Execute SQL with callback for each row
    // callback(col_count, col_values[], col_names[]) -> return 0 to continue
    bool exec(const std::string& sql,
              std::function<int(int, char**, char**)> callback);

    // Prepared statement wrapper (for binding params)
    class Statement {
    public:
        Statement(sqlite3_stmt* stmt = nullptr) : stmt_(stmt) {}
        ~Statement();

        Statement(const Statement&) = delete;
        Statement& operator=(const Statement&) = delete;
        Statement(Statement&& other) noexcept;
        Statement& operator=(Statement&& other) noexcept;

        bool is_valid() const { return stmt_ != nullptr; }

        // Bind parameters
        bool bind_int(int index, int value);
        bool bind_int64(int index, int64_t value);
        bool bind_double(int index, double value);
        bool bind_text(int index, const std::string& value);
        bool bind_null(int index);

        // Step (for SELECT: returns true if row available)
        bool step();

        // Get column values after step()
        int         col_int(int index) const;
        int64_t     col_int64(int index) const;
        double      col_double(int index) const;
        std::string col_text(int index) const;

        // Reset for reuse
        bool reset();

        sqlite3_stmt* handle() { return stmt_; }

    private:
        sqlite3_stmt* stmt_ = nullptr;
    };

    // Prepare a statement
    Statement prepare(const std::string& sql);

    // Get last insert row ID
    int64_t last_insert_rowid() const;

    // Get last error message
    std::string last_error() const;

    // Check if table exists
    bool table_exists(const std::string& table_name);

    // Begin/commit/rollback transaction
    bool begin_transaction();
    bool commit_transaction();
    bool rollback_transaction();

    // Raw handle (for advanced use)
    sqlite3* handle() { return db_; }

private:
    sqlite3* db_ = nullptr;
};

} // namespace MicroTrader
