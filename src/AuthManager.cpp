#include "AuthManager.h"
#include "Logger.h"
#include "Security.h"

#include <sqlite3.h>

namespace fas {

AuthManager::AuthManager(DatabaseManager& db) : m_db(db) {}

bool AuthManager::hasAnyAdmin() const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare("SELECT COUNT(*) FROM Admin;");
    if (!stmt.valid()) return false;
    if (stmt.step() == SQLITE_ROW) {
        return stmt.columnInt(0) > 0;
    }
    return false;
}

bool AuthManager::ensureDefaultAdmin(const std::string& defaultUsername,
                                     const std::string& defaultPassword) {
    if (hasAnyAdmin()) {
        return true;
    }
    if (defaultUsername.empty() || defaultPassword.empty()) {
        Logger::info("Auth", "No administrator account exists yet; interactive first-run setup required.");
        return false;
    }
    auto res = createAdmin(defaultUsername, defaultPassword);
    if (res.ok) {
        Logger::info("Auth", "Initial administrator account '" + defaultUsername + "' provisioned.");
    }
    return res.ok;
}

OperationResult AuthManager::createAdmin(const std::string& username, const std::string& password) {
    if (username.size() < 3 || username.size() > 64) {
        return {false, "Username must be between 3 and 64 characters."};
    }
    std::string pwErr = Security::validatePasswordStrength(password);
    if (!pwErr.empty()) {
        return {false, pwErr};
    }

    std::string hash = Security::hashPassword(password);
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare("INSERT INTO Admin (username, password_hash) VALUES (?, ?);");
    if (!stmt.valid()) {
        return {false, "Database error preparing admin creation."};
    }
    stmt.bindText(1, username);
    stmt.bindText(2, hash);
    int rc = stmt.step();
    if (rc == SQLITE_CONSTRAINT || rc == SQLITE_CONSTRAINT_UNIQUE) {
        return {false, "An administrator with that username already exists."};
    }
    if (rc != SQLITE_DONE) {
        return {false, "Failed to create administrator: " + m_db.lastError()};
    }

    m_db.logAuditEvent("ADMIN_CREATED", "system", "Created admin account: " + username);
    return {true, "Administrator created successfully."};
}

OperationResult AuthManager::login(const std::string& username, const std::string& password) {
    auto now = std::chrono::steady_clock::now();
    if (m_failedAttempts >= 5 && now < m_lockoutUntil) {
        auto remaining = std::chrono::duration_cast<std::chrono::seconds>(m_lockoutUntil - now).count();
        return {false, "Too many failed login attempts. Try again in " + std::to_string(remaining + 1) + " seconds."};
    }

    if (username.empty() || password.empty()) {
        return {false, "Please enter both username and password."};
    }

    AdminUser admin;
    std::string storedHash;
    {
        std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
        auto stmt = m_db.prepare(
            "SELECT admin_id, username, password_hash, created_at FROM Admin WHERE username = ? LIMIT 1;"
        );
        if (!stmt.valid()) {
            return {false, "Database error during authentication."};
        }
        stmt.bindText(1, username);
        if (stmt.step() != SQLITE_ROW) {
            // Perform dummy wait/hash verification to keep timing roughly consistent.
            Security::verifyPassword(password,
                "pbkdf2_sha256$200000$00000000000000000000000000000000$0000000000000000000000000000000000000000000000000000000000000000");
            ++m_failedAttempts;
            if (m_failedAttempts >= 5) {
                m_lockoutUntil = now + std::chrono::seconds(30);
            }
            m_db.logAuditEvent("LOGIN_FAILED", username, "Unknown username");
            return {false, "Invalid username or password."};
        }
        admin.adminId = stmt.columnInt64(0);
        admin.username = stmt.columnText(1);
        storedHash = stmt.columnText(2);
        admin.createdAt = stmt.columnText(3);
    }

    if (!Security::verifyPassword(password, storedHash)) {
        ++m_failedAttempts;
        if (m_failedAttempts >= 5) {
            m_lockoutUntil = now + std::chrono::seconds(30);
        }
        m_db.logAuditEvent("LOGIN_FAILED", admin.username, "Incorrect password");
        return {false, "Invalid username or password."};
    }

    m_failedAttempts = 0;
    m_sessionAdmin = admin;
    m_lastActivity = now;
    m_db.logAuditEvent("LOGIN_SUCCESS", admin.username, "Admin session started");
    return {true, "Login successful."};
}

void AuthManager::logout() {
    if (m_sessionAdmin) {
        m_db.logAuditEvent("LOGOUT", m_sessionAdmin->username, "Admin session ended");
    }
    m_sessionAdmin.reset();
}

OperationResult AuthManager::changePassword(const std::string& currentPassword,
                                            const std::string& newPassword) {
    if (!m_sessionAdmin) {
        return {false, "You must be logged in to change the password."};
    }

    std::string pwErr = Security::validatePasswordStrength(newPassword);
    if (!pwErr.empty()) {
        return {false, pwErr};
    }
    if (currentPassword == newPassword) {
        return {false, "New password must differ from current password."};
    }

    std::string storedHash;
    {
        std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
        auto stmt = m_db.prepare("SELECT password_hash FROM Admin WHERE admin_id = ? LIMIT 1;");
        if (!stmt.valid()) {
            return {false, "Database error reading current credentials."};
        }
        stmt.bindInt64(1, m_sessionAdmin->adminId);
        if (stmt.step() != SQLITE_ROW) {
            return {false, "Admin account no longer exists."};
        }
        storedHash = stmt.columnText(0);
    }

    if (!Security::verifyPassword(currentPassword, storedHash)) {
        m_db.logAuditEvent("PASSWORD_CHANGE_FAILED", m_sessionAdmin->username, "Incorrect current password");
        return {false, "Current password is incorrect."};
    }

    std::string newHash = Security::hashPassword(newPassword);
    {
        std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
        auto stmt = m_db.prepare("UPDATE Admin SET password_hash = ? WHERE admin_id = ?;");
        if (!stmt.valid()) {
            return {false, "Database error updating password."};
        }
        stmt.bindText(1, newHash);
        stmt.bindInt64(2, m_sessionAdmin->adminId);
        if (stmt.step() != SQLITE_DONE) {
            return {false, "Failed to save new password."};
        }
    }

    m_db.logAuditEvent("PASSWORD_CHANGED", m_sessionAdmin->username, "Admin password updated");
    return {true, "Password updated successfully."};
}

bool AuthManager::isAuthenticated() const {
    return m_sessionAdmin.has_value();
}

bool AuthManager::isSessionExpired(std::chrono::minutes timeout) const {
    if (!m_sessionAdmin) return true;
    return (std::chrono::steady_clock::now() - m_lastActivity) > timeout;
}

void AuthManager::touchSession() {
    if (m_sessionAdmin) {
        m_lastActivity = std::chrono::steady_clock::now();
    }
}

std::optional<AdminUser> AuthManager::currentAdmin() const {
    return m_sessionAdmin;
}

bool AuthManager::isUsingDefaultCredentials(const std::string& defaultPassword) const {
    if (!m_sessionAdmin) return false;
    std::string storedHash;
    {
        std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
        auto stmt = m_db.prepare("SELECT password_hash FROM Admin WHERE admin_id = ? LIMIT 1;");
        if (!stmt.valid()) return false;
        stmt.bindInt64(1, m_sessionAdmin->adminId);
        if (stmt.step() != SQLITE_ROW) return false;
        storedHash = stmt.columnText(0);
    }
    return Security::verifyPassword(defaultPassword, storedHash);
}

} // namespace fas
