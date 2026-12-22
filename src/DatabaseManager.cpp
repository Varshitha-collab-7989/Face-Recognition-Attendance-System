#include "DatabaseManager.h"
#include "Logger.h"

#include <chrono>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#include <sqlite3.h>

namespace fas {

// ---------------------------------------------------------------------------
// SqlStatement
// ---------------------------------------------------------------------------
SqlStatement::SqlStatement(sqlite3* db, const std::string& sql) {
    if (!db) return;
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db, sql.c_str(), static_cast<int>(sql.size()), &stmt, nullptr);
    if (rc != SQLITE_OK) {
        Logger::error("Database", std::string("Prepare failed: ") + sqlite3_errmsg(db) + " | SQL: " + sql);
        if (stmt) sqlite3_finalize(stmt);
        return;
    }
    m_stmt = stmt;
}

SqlStatement::~SqlStatement() {
    if (m_stmt) {
        sqlite3_finalize(m_stmt);
        m_stmt = nullptr;
    }
}

SqlStatement::SqlStatement(SqlStatement&& other) noexcept : m_stmt(other.m_stmt) {
    other.m_stmt = nullptr;
}

SqlStatement& SqlStatement::operator=(SqlStatement&& other) noexcept {
    if (this != &other) {
        if (m_stmt) sqlite3_finalize(m_stmt);
        m_stmt = other.m_stmt;
        other.m_stmt = nullptr;
    }
    return *this;
}

bool SqlStatement::bindText(int idx, const std::string& value) {
    return m_stmt && sqlite3_bind_text(m_stmt, idx, value.c_str(),
                                       static_cast<int>(value.size()), SQLITE_TRANSIENT) == SQLITE_OK;
}

bool SqlStatement::bindInt(int idx, int value) {
    return m_stmt && sqlite3_bind_int(m_stmt, idx, value) == SQLITE_OK;
}

bool SqlStatement::bindInt64(int idx, int64_t value) {
    return m_stmt && sqlite3_bind_int64(m_stmt, idx, static_cast<sqlite3_int64>(value)) == SQLITE_OK;
}

bool SqlStatement::bindDouble(int idx, double value) {
    return m_stmt && sqlite3_bind_double(m_stmt, idx, value) == SQLITE_OK;
}

bool SqlStatement::bindBlob(int idx, const void* data, size_t size) {
    return m_stmt && sqlite3_bind_blob(m_stmt, idx, data, static_cast<int>(size), SQLITE_TRANSIENT) == SQLITE_OK;
}

bool SqlStatement::bindNull(int idx) {
    return m_stmt && sqlite3_bind_null(m_stmt, idx) == SQLITE_OK;
}

int SqlStatement::step() {
    return m_stmt ? sqlite3_step(m_stmt) : SQLITE_MISUSE;
}

bool SqlStatement::reset() {
    if (!m_stmt) return false;
    sqlite3_reset(m_stmt);
    sqlite3_clear_bindings(m_stmt);
    return true;
}

std::string SqlStatement::columnText(int col) const {
    if (!m_stmt) return {};
    const unsigned char* text = sqlite3_column_text(m_stmt, col);
    int bytes = sqlite3_column_bytes(m_stmt, col);
    if (!text || bytes <= 0) return {};
    return std::string(reinterpret_cast<const char*>(text), static_cast<size_t>(bytes));
}

int SqlStatement::columnInt(int col) const {
    return m_stmt ? sqlite3_column_int(m_stmt, col) : 0;
}

int64_t SqlStatement::columnInt64(int col) const {
    return m_stmt ? static_cast<int64_t>(sqlite3_column_int64(m_stmt, col)) : 0;
}

double SqlStatement::columnDouble(int col) const {
    return m_stmt ? sqlite3_column_double(m_stmt, col) : 0.0;
}

std::vector<uint8_t> SqlStatement::columnBlob(int col) const {
    if (!m_stmt) return {};
    const void* ptr = sqlite3_column_blob(m_stmt, col);
    int bytes = sqlite3_column_bytes(m_stmt, col);
    if (!ptr || bytes <= 0) return {};
    std::vector<uint8_t> out(static_cast<size_t>(bytes));
    std::memcpy(out.data(), ptr, static_cast<size_t>(bytes));
    return out;
}

bool SqlStatement::columnIsNull(int col) const {
    return !m_stmt || sqlite3_column_type(m_stmt, col) == SQLITE_NULL;
}

// ---------------------------------------------------------------------------
// DatabaseManager
// ---------------------------------------------------------------------------
DatabaseManager::DatabaseManager() = default;

DatabaseManager::~DatabaseManager() {
    close();
}

bool DatabaseManager::open(const std::string& dbPath, const std::string& schemaSqlPath) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    close();

    if (dbPath != ":memory:") {
        std::filesystem::path p(dbPath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
    }

    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
    int rc = sqlite3_open_v2(dbPath.c_str(), &m_db, flags, nullptr);
    if (rc != SQLITE_OK) {
        m_lastError = m_db ? sqlite3_errmsg(m_db) : "Failed to allocate SQLite handle";
        Logger::error("Database", "Cannot open database '" + dbPath + "': " + m_lastError);
        if (m_db) {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
        return false;
    }

    m_dbPath = dbPath;
    if (!applyPragmas()) {
        return false;
    }

    bool schemaOk = false;
    if (!schemaSqlPath.empty() && std::filesystem::exists(schemaSqlPath)) {
        std::ifstream in(schemaSqlPath);
        if (in.is_open()) {
            std::ostringstream buffer;
            buffer << in.rdbuf();
            schemaOk = executeScript(buffer.str());
        }
    }
    if (!schemaOk) {
        schemaOk = applyBuiltInSchema();
    }

    if (!schemaOk) {
        Logger::error("Database", "Failed to initialize database schema.");
        return false;
    }

    Logger::info("Database", "Opened SQLite database: " + dbPath);
    return true;
}

void DatabaseManager::close() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
    m_dbPath.clear();
}

bool DatabaseManager::isOpen() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_db != nullptr;
}

std::string DatabaseManager::lastError() const {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!m_lastError.empty()) {
        return m_lastError;
    }
    return m_db ? sqlite3_errmsg(m_db) : "Database not open";
}

bool DatabaseManager::applyPragmas() {
    if (!executeScript("PRAGMA foreign_keys = ON; PRAGMA busy_timeout = 5000;")) {
        return false;
    }
    // WAL mode improves read/write concurrency (ignored silently for :memory:)
    if (m_dbPath != ":memory:") {
        executeScript("PRAGMA journal_mode = WAL;");
    }
    return true;
}

bool DatabaseManager::applyBuiltInSchema() {
    static const char* kSchema = R"SQL(
        CREATE TABLE IF NOT EXISTS Admin (
            admin_id      INTEGER PRIMARY KEY AUTOINCREMENT,
            username      TEXT    NOT NULL UNIQUE COLLATE NOCASE,
            password_hash TEXT    NOT NULL,
            created_at    TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
        );

        CREATE TABLE IF NOT EXISTS Users (
            user_id       TEXT    PRIMARY KEY,
            full_name     TEXT    NOT NULL,
            department    TEXT    NOT NULL DEFAULT '',
            email         TEXT    NOT NULL DEFAULT '',
            phone         TEXT    NOT NULL DEFAULT '',
            consent_given INTEGER NOT NULL DEFAULT 0 CHECK (consent_given IN (0, 1)),
            consent_at    TEXT    DEFAULT NULL,
            registered_at TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
        );
        CREATE INDEX IF NOT EXISTS idx_users_department ON Users(department);
        CREATE INDEX IF NOT EXISTS idx_users_full_name  ON Users(full_name COLLATE NOCASE);

        CREATE TABLE IF NOT EXISTS Face_Embeddings (
            embedding_id   INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id        TEXT    NOT NULL,
            embedding_data BLOB    NOT NULL,
            embedding_dim  INTEGER NOT NULL DEFAULT 128,
            quality_score  REAL    NOT NULL DEFAULT 0.0,
            model_version  TEXT    NOT NULL DEFAULT 'sface_2021dec',
            created_at     TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime')),
            FOREIGN KEY (user_id) REFERENCES Users(user_id) ON DELETE CASCADE
        );
        CREATE INDEX IF NOT EXISTS idx_embeddings_user_id ON Face_Embeddings(user_id);

        CREATE TABLE IF NOT EXISTS Attendance (
            attendance_id    INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id          TEXT    NOT NULL,
            attendance_date  TEXT    NOT NULL,
            check_in_time    TEXT    NOT NULL,
            status           TEXT    NOT NULL DEFAULT 'Present'
                                     CHECK (status IN ('Present', 'Late', 'Excused')),
            similarity_score REAL    NOT NULL DEFAULT 0.0,
            FOREIGN KEY (user_id) REFERENCES Users(user_id) ON DELETE CASCADE,
            UNIQUE (user_id, attendance_date)
        );
        CREATE INDEX IF NOT EXISTS idx_attendance_date     ON Attendance(attendance_date);
        CREATE INDEX IF NOT EXISTS idx_attendance_user_id  ON Attendance(user_id);
        CREATE INDEX IF NOT EXISTS idx_attendance_status   ON Attendance(status);
        CREATE INDEX IF NOT EXISTS idx_attendance_date_uid ON Attendance(attendance_date, user_id);

        CREATE TABLE IF NOT EXISTS Settings (
            key        TEXT PRIMARY KEY,
            value      TEXT NOT NULL,
            updated_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
        );

        CREATE TABLE IF NOT EXISTS Audit_Log (
            log_id     INTEGER PRIMARY KEY AUTOINCREMENT,
            event_type TEXT    NOT NULL,
            actor      TEXT    NOT NULL DEFAULT 'system',
            details    TEXT    NOT NULL DEFAULT '',
            created_at TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
        );
        CREATE INDEX IF NOT EXISTS idx_audit_created_at ON Audit_Log(created_at);
    )SQL";
    return executeScript(kSchema);
}

bool DatabaseManager::executeScript(const std::string& sql) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!m_db) {
        m_lastError = "Database not open";
        return false;
    }
    char* errMsg = nullptr;
    int rc = sqlite3_exec(m_db, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        m_lastError = errMsg ? errMsg : sqlite3_errmsg(m_db);
        if (errMsg) sqlite3_free(errMsg);
        Logger::error("Database", "SQL execution failed: " + m_lastError);
        return false;
    }
    m_lastError.clear();
    return true;
}

bool DatabaseManager::runInTransaction(const std::function<bool(DatabaseManager&)>& fn) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!m_db) {
        m_lastError = "Database not open";
        return false;
    }
    if (!executeScript("BEGIN IMMEDIATE TRANSACTION;")) {
        return false;
    }
    bool ok = false;
    try {
        ok = fn(*this);
    } catch (const std::exception& ex) {
        m_lastError = ex.what();
        Logger::error("Database", std::string("Transaction exception: ") + ex.what());
        ok = false;
    }
    if (ok) {
        if (!executeScript("COMMIT;")) {
            executeScript("ROLLBACK;");
            return false;
        }
        return true;
    }
    executeScript("ROLLBACK;");
    return false;
}

SqlStatement DatabaseManager::prepare(const std::string& sql) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return SqlStatement(m_db, sql);
}

bool DatabaseManager::setSetting(const std::string& key, const std::string& value) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto stmt = prepare(
        "INSERT INTO Settings (key, value, updated_at) "
        "VALUES (?, ?, strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime')) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = excluded.updated_at;"
    );
    if (!stmt.valid()) return false;
    stmt.bindText(1, key);
    stmt.bindText(2, value);
    return stmt.step() == SQLITE_DONE;
}

std::optional<std::string> DatabaseManager::getSetting(const std::string& key) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto stmt = prepare("SELECT value FROM Settings WHERE key = ? LIMIT 1;");
    if (!stmt.valid()) return std::nullopt;
    stmt.bindText(1, key);
    if (stmt.step() == SQLITE_ROW) {
        return stmt.columnText(0);
    }
    return std::nullopt;
}

AppSettings DatabaseManager::loadSettings() {
    AppSettings s;
    auto parseDouble = [&](const std::string& key, double& target) {
        if (auto v = getSetting(key)) {
            try { target = std::stod(*v); } catch (...) {}
        }
    };
    auto parseInt = [&](const std::string& key, int& target) {
        if (auto v = getSetting(key)) {
            try { target = std::stoi(*v); } catch (...) {}
        }
    };
    auto parseStr = [&](const std::string& key, std::string& target) {
        if (auto v = getSetting(key); v && !v->empty()) {
            target = *v;
        }
    };

    parseDouble("recognition_threshold", s.recognitionThreshold);
    parseDouble("detection_score_threshold", s.detectionScoreThreshold);
    parseDouble("nms_threshold", s.nmsThreshold);
    parseInt("camera_index", s.cameraIndex);
    parseInt("auto_attendance_cooldown_sec", s.autoAttendanceCooldownSec);
    parseStr("late_cutoff_time", s.lateCutoffTime);
    if (auto v = getSetting("liveness_check_enabled")) {
        s.livenessCheckEnabled = (*v == "1" || *v == "true");
    }
    parseDouble("liveness_min_sharpness", s.livenessMinSharpness);
    parseStr("theme", s.theme);
    parseStr("yunet_model_path", s.yunetModelPath);
    parseStr("sface_model_path", s.sfaceModelPath);
    return s;
}

bool DatabaseManager::saveSettings(const AppSettings& s) {
    return runInTransaction([&](DatabaseManager& db) {
        return db.setSetting("recognition_threshold", std::to_string(s.recognitionThreshold)) &&
               db.setSetting("detection_score_threshold", std::to_string(s.detectionScoreThreshold)) &&
               db.setSetting("nms_threshold", std::to_string(s.nmsThreshold)) &&
               db.setSetting("camera_index", std::to_string(s.cameraIndex)) &&
               db.setSetting("auto_attendance_cooldown_sec", std::to_string(s.autoAttendanceCooldownSec)) &&
               db.setSetting("late_cutoff_time", s.lateCutoffTime) &&
               db.setSetting("liveness_check_enabled", s.livenessCheckEnabled ? "1" : "0") &&
               db.setSetting("liveness_min_sharpness", std::to_string(s.livenessMinSharpness)) &&
               db.setSetting("theme", s.theme) &&
               db.setSetting("yunet_model_path", s.yunetModelPath) &&
               db.setSetting("sface_model_path", s.sfaceModelPath);
    });
}

bool DatabaseManager::logAuditEvent(const std::string& eventType,
                                    const std::string& actor,
                                    const std::string& details) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!m_db) return false;
    auto stmt = prepare("INSERT INTO Audit_Log (event_type, actor, details) VALUES (?, ?, ?);");
    if (!stmt.valid()) return false;
    stmt.bindText(1, eventType);
    stmt.bindText(2, actor);
    stmt.bindText(3, details);
    return stmt.step() == SQLITE_DONE;
}

bool DatabaseManager::backupTo(const std::string& destinationPath) {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!m_db) return false;

    std::filesystem::path p(destinationPath);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    sqlite3* destDb = nullptr;
    if (sqlite3_open(destinationPath.c_str(), &destDb) != SQLITE_OK) {
        if (destDb) sqlite3_close(destDb);
        return false;
    }

    sqlite3_backup* backup = sqlite3_backup_init(destDb, "main", m_db, "main");
    if (!backup) {
        sqlite3_close(destDb);
        return false;
    }
    int rc = sqlite3_backup_step(backup, -1);
    sqlite3_backup_finish(backup);
    sqlite3_close(destDb);
    return rc == SQLITE_DONE;
}

namespace {
std::tm getLocalTm() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    return tmBuf;
}
} // namespace

std::string DatabaseManager::currentDateIso() {
    std::tm tmBuf = getLocalTm();
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d");
    return oss.str();
}

std::string DatabaseManager::currentTimeIso() {
    std::tm tmBuf = getLocalTm();
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%H:%M:%S");
    return oss.str();
}

std::string DatabaseManager::currentDateTimeIso() {
    std::tm tmBuf = getLocalTm();
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

} // namespace fas
