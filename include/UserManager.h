#pragma once

#include "DatabaseManager.h"
#include "Types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fas {

class UserManager {
public:
    UserManager(DatabaseManager& db, std::vector<uint8_t> masterKey);

    // Registration (inserts user + encrypted face embeddings atomically)
    OperationResult registerUserWithEmbeddings(
        const UserRecord& user,
        const std::vector<std::vector<float>>& embeddings,
        const std::vector<double>& qualityScores = {},
        const std::string& actor = "admin");

    // Add user without embeddings (can capture face later)
    OperationResult addUser(const UserRecord& user, const std::string& actor = "admin");

    // Update user profile metadata (does not touch biometric embeddings)
    OperationResult updateUser(const UserRecord& user, const std::string& actor = "admin");

    // Delete user; when deleteBiometrics is true (default), FK CASCADE deletes embeddings.
    // Note: if deleteBiometrics is false, we only retain anonymized option? To honor schema FK,
    // we also offer explicit deleteBiometricData(userId) for GDPR/biometric erasure.
    OperationResult deleteUser(const std::string& userId,
                               bool deleteBiometrics = true,
                               const std::string& actor = "admin");

    // Replaces all stored face embeddings for an existing user (re-registration)
    OperationResult replaceEmbeddings(
        const std::string& userId,
        const std::vector<std::vector<float>>& embeddings,
        const std::vector<double>& qualityScores = {},
        const std::string& actor = "admin");

    // Deletes only the biometric embeddings for a user while preserving attendance history
    OperationResult deleteBiometricData(const std::string& userId,
                                        const std::string& actor = "admin");

    bool userExists(const std::string& userId) const;
    std::optional<UserRecord> getUser(const std::string& userId) const;
    std::vector<UserRecord> listUsers(const UserFilter& filter = {}) const;
    std::vector<std::string> listDepartments() const;
    int totalUserCount() const;

    // Loads decrypted embeddings for the recognition index ONLY (never expose to UI/logs)
    std::vector<EmbeddingRecord> loadAllEmbeddingsForIndex() const;
    std::vector<EmbeddingRecord> loadUserEmbeddingsForIndex(const std::string& userId) const;

private:
    static std::string validateUserInput(const UserRecord& user, bool requireConsent);

    DatabaseManager& m_db;
    std::vector<uint8_t> m_masterKey;
};

} // namespace fas
