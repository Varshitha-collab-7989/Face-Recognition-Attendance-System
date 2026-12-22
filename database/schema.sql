-- Face Recognition-Based Attendance Marking System
-- SQLite Database Schema
-- Enforces referential integrity, unique attendance per user per day,
-- and indexed lookups for 1,000+ registered users.

PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;
PRAGMA busy_timeout = 5000;

-- ---------------------------------------------------------------------------
-- Admin accounts (passwords hashed with PBKDF2-HMAC-SHA256 + random salt)
-- Format stored in password_hash: pbkdf2_sha256$<iterations>$<salt_hex>$<hash_hex>
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS Admin (
    admin_id      INTEGER PRIMARY KEY AUTOINCREMENT,
    username      TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    password_hash TEXT    NOT NULL,
    created_at    TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
);

-- ---------------------------------------------------------------------------
-- Registered users (students / employees)
-- ---------------------------------------------------------------------------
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

-- ---------------------------------------------------------------------------
-- Face embeddings (SFace 128-dim float32 vectors, stored encrypted at rest
-- or obfuscated with app-level AES-256-GCM key derived securely)
-- embedding_data BLOB layout:
--   Encrypted: [4-byte magic 'ENC1'][12-byte IV][16-byte GCM tag][ciphertext]
--   or raw 512 bytes (128 * sizeof(float)) only when legacy migration occurs.
-- Never log or expose embedding_data in UI/API queries.
-- ---------------------------------------------------------------------------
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

-- ---------------------------------------------------------------------------
-- Attendance records
-- UNIQUE(user_id, attendance_date) guarantees no duplicate attendance
-- for the same person on the same day, even under concurrent recognition.
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS Attendance (
    attendance_id   INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id         TEXT    NOT NULL,
    attendance_date TEXT    NOT NULL, -- ISO-8601 YYYY-MM-DD
    check_in_time   TEXT    NOT NULL, -- ISO-8601 HH:MM:SS
    status          TEXT    NOT NULL DEFAULT 'Present'
                            CHECK (status IN ('Present', 'Late', 'Excused')),
    similarity_score REAL   NOT NULL DEFAULT 0.0,
    FOREIGN KEY (user_id) REFERENCES Users(user_id) ON DELETE CASCADE,
    UNIQUE (user_id, attendance_date)
);

CREATE INDEX IF NOT EXISTS idx_attendance_date     ON Attendance(attendance_date);
CREATE INDEX IF NOT EXISTS idx_attendance_user_id  ON Attendance(user_id);
CREATE INDEX IF NOT EXISTS idx_attendance_status   ON Attendance(status);
CREATE INDEX IF NOT EXISTS idx_attendance_date_uid ON Attendance(attendance_date, user_id);

-- ---------------------------------------------------------------------------
-- Application settings (recognition threshold, late cutoff time, theme, etc.)
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS Settings (
    key        TEXT PRIMARY KEY,
    value      TEXT NOT NULL,
    updated_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
);

-- ---------------------------------------------------------------------------
-- Audit log (security-relevant events; NEVER stores biometric blobs or passwords)
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS Audit_Log (
    log_id     INTEGER PRIMARY KEY AUTOINCREMENT,
    event_type TEXT    NOT NULL,
    actor      TEXT    NOT NULL DEFAULT 'system',
    details    TEXT    NOT NULL DEFAULT '',
    created_at TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'))
);

CREATE INDEX IF NOT EXISTS idx_audit_created_at ON Audit_Log(created_at);
