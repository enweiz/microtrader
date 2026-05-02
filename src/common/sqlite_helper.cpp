#include "sqlite_helper.h"
#include "logger.h"
#include <cstring>

namespace MicroTrader {

SqliteDB::SqliteDB() = default;

SqliteDB::~SqliteDB() {
    close();
}

SqliteDB::SqliteDB(SqliteDB&& other) noexcept : db_(other.db_) {
    other.db_ = nullptr;
}

SqliteDB& SqliteDB::operator=(SqliteDB&& other) noexcept {
    if (this != &other) {
        close();
        db_ = other.db_;
        other.db_ = nullptr;
    }
    return *this;
}

bool SqliteDB::open(const std::string& path) {
    close();

    int rc = sqlite3_open_v2(path.c_str(), &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr);
    if (rc != SQLITE_OK) {
        LOG_ERROR("Failed to open SQLite database '{}': {}", path, sqlite3_errmsg(db_));
        close();
        return false;
    }

    // Enable WAL mode for concurrent reads
    exec("PRAGMA journal_mode=WAL");
    exec("PRAGMA synchronous=NORMAL");
    exec("PRAGMA busy_timeout=5000");
    exec("PRAGMA foreign_keys=ON");

    LOG_INFO("Opened SQLite database '{}'", path);
    return true;
}

void SqliteDB::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool SqliteDB::exec(const std::string& sql) {
    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);
    if (rc != SQLITE_OK) {
        LOG_ERROR("SQL exec error: {} [SQL: {}]", err_msg ? err_msg : "unknown", sql);
        sqlite3_free(err_msg);
        return false;
    }
    return true;
}

bool SqliteDB::exec(const std::string& sql,
                     std::function<int(int, char**, char**)> callback) {
    char* err_msg = nullptr;

    auto c_callback = [](void* data, int argc, char** argv, char** col_names) -> int {
        auto* cb = static_cast<std::function<int(int, char**, char**)>*>(data);
        return (*cb)(argc, argv, col_names);
    };

    int rc = sqlite3_exec(db_, sql.c_str(), c_callback, &callback, &err_msg);
    if (rc != SQLITE_OK) {
        LOG_ERROR("SQL exec error: {} [SQL: {}]", err_msg ? err_msg : "unknown", sql);
        sqlite3_free(err_msg);
        return false;
    }
    return true;
}

SqliteDB::Statement SqliteDB::prepare(const std::string& sql) {
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        LOG_ERROR("SQL prepare error: {} [SQL: {}]", sqlite3_errmsg(db_), sql);
        return Statement(nullptr);
    }
    return Statement(stmt);
}

int64_t SqliteDB::last_insert_rowid() const {
    return sqlite3_last_insert_rowid(db_);
}

std::string SqliteDB::last_error() const {
    return sqlite3_errmsg(db_);
}

bool SqliteDB::table_exists(const std::string& table_name) {
    auto stmt = prepare("SELECT name FROM sqlite_master WHERE type='table' AND name=?");
    if (!stmt.is_valid()) return false;
    stmt.bind_text(1, table_name);
    return stmt.step();
}

bool SqliteDB::begin_transaction() {
    return exec("BEGIN TRANSACTION");
}

bool SqliteDB::commit_transaction() {
    return exec("COMMIT");
}

bool SqliteDB::rollback_transaction() {
    return exec("ROLLBACK");
}

// ============================================================
// Statement implementation
// ============================================================

SqliteDB::Statement::~Statement() {
    if (stmt_) {
        sqlite3_finalize(stmt_);
    }
}

SqliteDB::Statement::Statement(Statement&& other) noexcept : stmt_(other.stmt_) {
    other.stmt_ = nullptr;
}

SqliteDB::Statement& SqliteDB::Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {
        if (stmt_) sqlite3_finalize(stmt_);
        stmt_ = other.stmt_;
        other.stmt_ = nullptr;
    }
    return *this;
}

bool SqliteDB::Statement::bind_int(int index, int value) {
    return sqlite3_bind_int(stmt_, index, value) == SQLITE_OK;
}

bool SqliteDB::Statement::bind_int64(int index, int64_t value) {
    return sqlite3_bind_int64(stmt_, index, value) == SQLITE_OK;
}

bool SqliteDB::Statement::bind_double(int index, double value) {
    return sqlite3_bind_double(stmt_, index, value) == SQLITE_OK;
}

bool SqliteDB::Statement::bind_text(int index, const std::string& value) {
    return sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

bool SqliteDB::Statement::bind_null(int index) {
    return sqlite3_bind_null(stmt_, index) == SQLITE_OK;
}

bool SqliteDB::Statement::step() {
    int rc = sqlite3_step(stmt_);
    return rc == SQLITE_ROW;
}

int SqliteDB::Statement::col_int(int index) const {
    return sqlite3_column_int(stmt_, index);
}

int64_t SqliteDB::Statement::col_int64(int index) const {
    return sqlite3_column_int64(stmt_, index);
}

double SqliteDB::Statement::col_double(int index) const {
    return sqlite3_column_double(stmt_, index);
}

std::string SqliteDB::Statement::col_text(int index) const {
    const unsigned char* text = sqlite3_column_text(stmt_, index);
    if (!text) return "";
    return std::string(reinterpret_cast<const char*>(text));
}

bool SqliteDB::Statement::reset() {
    return sqlite3_reset(stmt_) == SQLITE_OK;
}

} // namespace MicroTrader
