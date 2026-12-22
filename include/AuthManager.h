#pragma once

#include "DatabaseManager.h"
#include "Types.h"

#include <chrono>
#include <optional>
#include <string>

namespace fas {

class AuthManager {
public:
    explicit AuthManager(DatabaseManager& db);

    // Ensures at least one administrator exists using caller-supplied credentials.
    // Never hardcodes default credentials in production.
    bool ensureDefaultAdmin(const std::string& defaultUsername,
                            const std::string& defaultPassword);

    bool hasAnyAdmin() const;

    OperationResult createAdmin(const std::string& username, const std::string& password);
    OperationResult login(const std::string& username, const std::string& password);
    void logout();

    OperationResult changePassword(const std::string& currentPassword,
                                   const std::string& newPassword);

    bool isAuthenticated() const;
    bool isSessionExpired(std::chrono::minutes timeout = std::chrono::minutes(60)) const;
    void touchSession();
    std::optional<AdminUser> currentAdmin() const;

    // Convenience helper to verify whether a given password matches the current session admin.
    bool isUsingDefaultCredentials(const std::string& candidatePassword) const;

private:
    DatabaseManager& m_db;
    std::optional<AdminUser> m_sessionAdmin;
    std::chrono::steady_clock::time_point m_lastActivity{};
    int m_failedAttempts = 0;
    std::chrono::steady_clock::time_point m_lockoutUntil{};
};

} // namespace fas
