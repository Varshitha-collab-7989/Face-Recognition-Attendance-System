#pragma once

#include "Types.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace fas {

// RAII wrapper for sqlite3_stmt
class SqlStatement {
public:
    SqlStatement() = default;
    SqlStatement(sqlite3* db, const std::string& sql);
    ~SqlStatement();

    SqlStatement(const SqlStatement&) = delete;
    SqlStatement& operator=(const SqlStatement&) = delete;
    SqlStatement(SqlStatement&& other) noexcept;
    SqlStatement& operator=(SqlStatement&& other) noexcept;

    bool valid() const { return m_stmt != nullptr; }
    sqlite3_stmt* get() const { return m_stmt; }

    bool bindText(int idx, const std::string& value);
    bool bindInt(int idx, int value);
    bool bindInt64(int idx, int64_t value);
    bool bindDouble(int idx, double value);
    bool bindBlob(int idx, const void* data, size_t size);
    bool bindNull(int idx);

    int step();
    bool reset();

    std::string columnText(int col) const;
    int columnInt(int col) const;
    int64_t columnInt64(int col) const;
    double columnDouble(int col) const;
    std::vector<uint8_t> columnBlob(int col) const;
    bool columnIsNull(int col) const;

private:
    sqlite3_stmt* m_stmt = nullptr;
};

class DatabaseManager {
public:
    DatabaseManager();
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    // Opens SQLite database (creates parent directories if needed) and applies schema.
    bool open(const std::string& dbPath, const std::string& schemaSqlPath = "");
    void close();
    bool isOpen() const;
    std::string dbPath() const { return m_dbPath; }
    std::string lastError() const;

    // Executes a raw SQL script (for schema initialization/migrations).
    bool executeScript(const std::string& sql);

    // Executes callback under the DB mutex within a transaction (BEGIN IMMEDIATE ... COMMIT/ROLLBACK).
    bool runInTransaction(const std::function<bool(DatabaseManager&)>& fn);

    // Locks mutex for multi-step operations. Use with care (recursive_mutex).
    std::recursive_mutex& mutex() { return m_mutex; }
    sqlite3* rawHandle() const { return m_db; }

    // Convenience helper to prepare a statement safely.
    SqlStatement prepare(const std::string& sql);

    // Key-value settings persistence
    AppSettings loadSettings();
    bool saveSettings(const AppSettings& settings);
    bool setSetting(const std::string& key, const std::string& value);
    std::optional<std::string> getSetting(const std::string& key);

    // Security audit log (never logs biometrics or passwords)
    bool logAuditEvent(const std::string& eventType,
                       const std::string& actor,
                       const std::string& details);

    // Safe SQLite online backup to destination file path.
    bool backupTo(const std::string& destinationPath);

    // Helpers for local date/time strings
    static std::string currentDateIso();     // YYYY-MM-DD
    static std::string currentTimeIso();     // HH:MM:SS
    static std::string currentDateTimeIso(); // YYYY-MM-DD HH:MM:SS

private:
    bool applyPragmas();
    bool applyBuiltInSchema();

    sqlite3* m_db = nullptr;
    std::string m_dbPath;
    mutable std::recursive_mutex m_mutex;
    std::string m_lastError;
};

} // namespace fas
