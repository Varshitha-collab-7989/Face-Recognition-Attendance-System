#include "UserManager.h"
#include "Logger.h"
#include "Security.h"

#include <sqlite3.h>

namespace fas {

UserManager::UserManager(DatabaseManager& db, std::vector<uint8_t> masterKey)
    : m_db(db), m_masterKey(std::move(masterKey)) {}

std::string UserManager::validateUserInput(const UserRecord& user, bool requireConsent) {
    if (!Security::isValidUserId(user.userId)) {
        return "Invalid User ID. Use 1-64 alphanumeric characters, '-', '_', or '.'.";
    }
    if (user.fullName.size() < 2 || user.fullName.size() > 120) {
        return "Full name must be between 2 and 120 characters.";
    }
    if (!Security::isValidEmail(user.email)) {
        return "Please provide a valid email address.";
    }
    if (!Security::isValidPhone(user.phone)) {
        return "Please provide a valid contact phone number (7-15 digits).";
    }
    if (requireConsent && !user.consentGiven) {
        return "Biometric data collection consent is required before saving face data.";
    }
    return "";
}

OperationResult UserManager::registerUserWithEmbeddings(
    const UserRecord& user,
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<double>& qualityScores,
    const std::string& actor) {

    std::string valErr = validateUserInput(user, !embeddings.empty());
    if (!valErr.empty()) {
        return {false, valErr};
    }
    if (embeddings.empty()) {
        return {false, "At least one face embedding is required for biometric registration."};
    }
    if (userExists(user.userId)) {
        return {false, "User ID '" + user.userId + "' is already registered."};
    }

    // Encrypt all embeddings before entering the DB write transaction
    std::vector<std::vector<uint8_t>> encryptedBlobs;
    encryptedBlobs.reserve(embeddings.size());
    for (const auto& emb : embeddings) {
        if (emb.empty()) {
            return {false, "Encountered an empty face embedding during registration."};
        }
        std::vector<uint8_t> blob;
        if (!Security::encryptEmbedding(emb, m_masterKey, blob)) {
            return {false, "Failed to encrypt biometric embedding."};
        }
        encryptedBlobs.push_back(std::move(blob));
    }

    std::string consentTimestamp = user.consentGiven ? DatabaseManager::currentDateTimeIso() : "";
    bool duplicateError = false;
    std::string dbError;

    bool ok = m_db.runInTransaction([&](DatabaseManager& db) {
        auto uStmt = db.prepare(
            "INSERT INTO Users (user_id, full_name, department, email, phone, consent_given, consent_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?);"
        );
        if (!uStmt.valid()) {
            dbError = "Failed to prepare user insert statement.";
            return false;
        }
        uStmt.bindText(1, user.userId);
        uStmt.bindText(2, user.fullName);
        uStmt.bindText(3, user.department);
        uStmt.bindText(4, user.email);
        uStmt.bindText(5, user.phone);
        uStmt.bindInt(6, user.consentGiven ? 1 : 0);
        if (user.consentGiven) {
            uStmt.bindText(7, consentTimestamp);
        } else {
            uStmt.bindNull(7);
        }

        int rc = uStmt.step();
        if (rc == SQLITE_CONSTRAINT || rc == SQLITE_CONSTRAINT_PRIMARYKEY || rc == SQLITE_CONSTRAINT_UNIQUE) {
            duplicateError = true;
            return false;
        }
        if (rc != SQLITE_DONE) {
            dbError = db.lastError();
            return false;
        }

        auto eStmt = db.prepare(
            "INSERT INTO Face_Embeddings (user_id, embedding_data, embedding_dim, quality_score, model_version) "
            "VALUES (?, ?, ?, ?, 'sface_2021dec');"
        );
        if (!eStmt.valid()) {
            dbError = "Failed to prepare embedding insert statement.";
            return false;
        }

        for (size_t i = 0; i < encryptedBlobs.size(); ++i) {
            eStmt.reset();
            double q = (i < qualityScores.size()) ? qualityScores[i] : 0.0;
            eStmt.bindText(1, user.userId);
            eStmt.bindBlob(2, encryptedBlobs[i].data(), encryptedBlobs[i].size());
            eStmt.bindInt(3, static_cast<int>(embeddings[i].size()));
            eStmt.bindDouble(4, q);
            if (eStmt.step() != SQLITE_DONE) {
                dbError = db.lastError();
                return false;
            }
        }

        db.logAuditEvent("USER_REGISTERED", actor,
                         "Registered user " + user.userId + " with " +
                         std::to_string(embeddings.size()) + " encrypted face sample(s)");
        return true;
    });

    if (duplicateError) {
        return {false, "User ID '" + user.userId + "' is already registered."};
    }
    if (!ok) {
        return {false, "Failed to register user: " + dbError};
    }

    Logger::info("UserManager", "Registered user " + user.userId + " (" + std::to_string(embeddings.size()) + " samples)");
    return {true, "User '" + user.fullName + "' registered successfully."};
}

OperationResult UserManager::addUser(const UserRecord& user, const std::string& actor) {
    std::string valErr = validateUserInput(user, false);
    if (!valErr.empty()) {
        return {false, valErr};
    }

    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "INSERT INTO Users (user_id, full_name, department, email, phone, consent_given, consent_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?);"
    );
    if (!stmt.valid()) {
        return {false, "Database error preparing user insert."};
    }
    stmt.bindText(1, user.userId);
    stmt.bindText(2, user.fullName);
    stmt.bindText(3, user.department);
    stmt.bindText(4, user.email);
    stmt.bindText(5, user.phone);
    stmt.bindInt(6, user.consentGiven ? 1 : 0);
    if (user.consentGiven) {
        stmt.bindText(7, DatabaseManager::currentDateTimeIso());
    } else {
        stmt.bindNull(7);
    }

    int rc = stmt.step();
    if (rc == SQLITE_CONSTRAINT || rc == SQLITE_CONSTRAINT_PRIMARYKEY) {
        return {false, "User ID '" + user.userId + "' already exists."};
    }
    if (rc != SQLITE_DONE) {
        return {false, "Failed to add user: " + m_db.lastError()};
    }

    m_db.logAuditEvent("USER_ADDED", actor, "Added user profile: " + user.userId);
    return {true, "User profile added."};
}

OperationResult UserManager::updateUser(const UserRecord& user, const std::string& actor) {
    std::string valErr = validateUserInput(user, false);
    if (!valErr.empty()) {
        return {false, valErr};
    }
    if (!userExists(user.userId)) {
        return {false, "User '" + user.userId + "' not found."};
    }

    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "UPDATE Users SET full_name = ?, department = ?, email = ?, phone = ? "
        "WHERE user_id = ?;"
    );
    if (!stmt.valid()) {
        return {false, "Database error preparing user update."};
    }
    stmt.bindText(1, user.fullName);
    stmt.bindText(2, user.department);
    stmt.bindText(3, user.email);
    stmt.bindText(4, user.phone);
    stmt.bindText(5, user.userId);

    if (stmt.step() != SQLITE_DONE) {
        return {false, "Failed to update user: " + m_db.lastError()};
    }

    m_db.logAuditEvent("USER_UPDATED", actor, "Updated profile for user: " + user.userId);
    return {true, "User updated successfully."};
}

OperationResult UserManager::deleteUser(const std::string& userId,
                                        bool deleteBiometrics,
                                        const std::string& actor) {
    if (!userExists(userId)) {
        return {false, "User '" + userId + "' not found."};
    }

    bool ok = m_db.runInTransaction([&](DatabaseManager& db) {
        if (deleteBiometrics) {
            auto delEmb = db.prepare("DELETE FROM Face_Embeddings WHERE user_id = ?;");
            if (!delEmb.valid()) return false;
            delEmb.bindText(1, userId);
            if (delEmb.step() != SQLITE_DONE) return false;
        }
        auto delUser = db.prepare("DELETE FROM Users WHERE user_id = ?;");
        if (!delUser.valid()) return false;
        delUser.bindText(1, userId);
        if (delUser.step() != SQLITE_DONE) return false;

        db.logAuditEvent("USER_DELETED", actor,
                         "Deleted user " + userId + (deleteBiometrics ? " (biometrics purged)" : ""));
        return true;
    });

    if (!ok) {
        return {false, "Failed to delete user: " + m_db.lastError()};
    }
    return {true, "User deleted successfully."};
}

OperationResult UserManager::replaceEmbeddings(
    const std::string& userId,
    const std::vector<std::vector<float>>& embeddings,
    const std::vector<double>& qualityScores,
    const std::string& actor) {

    if (!userExists(userId)) {
        return {false, "User '" + userId + "' not found."};
    }
    if (embeddings.empty()) {
        return {false, "At least one face sample is required to update facial data."};
    }

    std::vector<std::vector<uint8_t>> encryptedBlobs;
    encryptedBlobs.reserve(embeddings.size());
    for (const auto& emb : embeddings) {
        std::vector<uint8_t> blob;
        if (!Security::encryptEmbedding(emb, m_masterKey, blob)) {
            return {false, "Failed to encrypt biometric embedding."};
        }
        encryptedBlobs.push_back(std::move(blob));
    }

    bool ok = m_db.runInTransaction([&](DatabaseManager& db) {
        auto del = db.prepare("DELETE FROM Face_Embeddings WHERE user_id = ?;");
        if (!del.valid()) return false;
        del.bindText(1, userId);
        if (del.step() != SQLITE_DONE) return false;

        auto ins = db.prepare(
            "INSERT INTO Face_Embeddings (user_id, embedding_data, embedding_dim, quality_score, model_version) "
            "VALUES (?, ?, ?, ?, 'sface_2021dec');"
        );
        if (!ins.valid()) return false;

        for (size_t i = 0; i < encryptedBlobs.size(); ++i) {
            ins.reset();
            double q = (i < qualityScores.size()) ? qualityScores[i] : 0.0;
            ins.bindText(1, userId);
            ins.bindBlob(2, encryptedBlobs[i].data(), encryptedBlobs[i].size());
            ins.bindInt(3, static_cast<int>(embeddings[i].size()));
            ins.bindDouble(4, q);
            if (ins.step() != SQLITE_DONE) return false;
        }

        auto consent = db.prepare(
            "UPDATE Users SET consent_given = 1, consent_at = strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime') "
            "WHERE user_id = ?;"
        );
        if (!consent.valid()) return false;
        consent.bindText(1, userId);
        if (consent.step() != SQLITE_DONE) return false;

        db.logAuditEvent("BIOMETRICS_UPDATED", actor,
                         "Re-registered " + std::to_string(embeddings.size()) + " face sample(s) for " + userId);
        return true;
    });

    if (!ok) {
        return {false, "Failed to update facial embeddings: " + m_db.lastError()};
    }
    return {true, "Facial biometric data updated successfully."};
}

OperationResult UserManager::deleteBiometricData(const std::string& userId, const std::string& actor) {
    if (!userExists(userId)) {
        return {false, "User '" + userId + "' not found."};
    }

    bool ok = m_db.runInTransaction([&](DatabaseManager& db) {
        auto del = db.prepare("DELETE FROM Face_Embeddings WHERE user_id = ?;");
        if (!del.valid()) return false;
        del.bindText(1, userId);
        if (del.step() != SQLITE_DONE) return false;

        auto upd = db.prepare("UPDATE Users SET consent_given = 0, consent_at = NULL WHERE user_id = ?;");
        if (!upd.valid()) return false;
        upd.bindText(1, userId);
        if (upd.step() != SQLITE_DONE) return false;

        db.logAuditEvent("BIOMETRICS_DELETED", actor, "Purged biometric templates for " + userId);
        return true;
    });

    if (!ok) {
        return {false, "Failed to delete biometric data: " + m_db.lastError()};
    }
    return {true, "Biometric data deleted successfully."};
}

bool UserManager::userExists(const std::string& userId) const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare("SELECT 1 FROM Users WHERE user_id = ? LIMIT 1;");
    if (!stmt.valid()) return false;
    stmt.bindText(1, userId);
    return stmt.step() == SQLITE_ROW;
}

std::optional<UserRecord> UserManager::getUser(const std::string& userId) const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT u.user_id, u.full_name, u.department, u.email, u.phone, "
        "       u.consent_given, COALESCE(u.consent_at, ''), u.registered_at, "
        "       COUNT(e.embedding_id) "
        "FROM Users u "
        "LEFT JOIN Face_Embeddings e ON u.user_id = e.user_id "
        "WHERE u.user_id = ? "
        "GROUP BY u.user_id;"
    );
    if (!stmt.valid()) return std::nullopt;
    stmt.bindText(1, userId);
    if (stmt.step() != SQLITE_ROW) return std::nullopt;

    UserRecord rec;
    rec.userId = stmt.columnText(0);
    rec.fullName = stmt.columnText(1);
    rec.department = stmt.columnText(2);
    rec.email = stmt.columnText(3);
    rec.phone = stmt.columnText(4);
    rec.consentGiven = stmt.columnInt(5) != 0;
    rec.consentAt = stmt.columnText(6);
    rec.registeredAt = stmt.columnText(7);
    rec.embeddingCount = stmt.columnInt(8);
    return rec;
}

std::vector<UserRecord> UserManager::listUsers(const UserFilter& filter) const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    std::string sql =
        "SELECT u.user_id, u.full_name, u.department, u.email, u.phone, "
        "       u.consent_given, COALESCE(u.consent_at, ''), u.registered_at, "
        "       COUNT(e.embedding_id) "
        "FROM Users u "
        "LEFT JOIN Face_Embeddings e ON u.user_id = e.user_id "
        "WHERE 1=1 ";

    if (!filter.searchText.empty()) {
        sql += "AND (u.user_id LIKE ? OR u.full_name LIKE ? OR u.email LIKE ?) ";
    }
    if (!filter.department.empty()) {
        sql += "AND u.department = ? ";
    }
    sql += "GROUP BY u.user_id ORDER BY u.full_name COLLATE NOCASE ASC;";

    auto stmt = m_db.prepare(sql);
    if (!stmt.valid()) return {};

    int idx = 1;
    if (!filter.searchText.empty()) {
        std::string pattern = "%" + filter.searchText + "%";
        stmt.bindText(idx++, pattern);
        stmt.bindText(idx++, pattern);
        stmt.bindText(idx++, pattern);
    }
    if (!filter.department.empty()) {
        stmt.bindText(idx++, filter.department);
    }

    std::vector<UserRecord> users;
    while (stmt.step() == SQLITE_ROW) {
        UserRecord rec;
        rec.userId = stmt.columnText(0);
        rec.fullName = stmt.columnText(1);
        rec.department = stmt.columnText(2);
        rec.email = stmt.columnText(3);
        rec.phone = stmt.columnText(4);
        rec.consentGiven = stmt.columnInt(5) != 0;
        rec.consentAt = stmt.columnText(6);
        rec.registeredAt = stmt.columnText(7);
        rec.embeddingCount = stmt.columnInt(8);
        users.push_back(std::move(rec));
    }
    return users;
}

std::vector<std::string> UserManager::listDepartments() const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT DISTINCT department FROM Users WHERE department <> '' ORDER BY department COLLATE NOCASE ASC;"
    );
    std::vector<std::string> depts;
    if (!stmt.valid()) return depts;
    while (stmt.step() == SQLITE_ROW) {
        depts.push_back(stmt.columnText(0));
    }
    return depts;
}

int UserManager::totalUserCount() const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare("SELECT COUNT(*) FROM Users;");
    if (!stmt.valid()) return 0;
    return (stmt.step() == SQLITE_ROW) ? stmt.columnInt(0) : 0;
}

std::vector<EmbeddingRecord> UserManager::loadAllEmbeddingsForIndex() const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT embedding_id, user_id, embedding_data, quality_score, model_version, created_at "
        "FROM Face_Embeddings ORDER BY user_id ASC, embedding_id ASC;"
    );
    std::vector<EmbeddingRecord> result;
    if (!stmt.valid()) return result;

    int skipped = 0;
    while (stmt.step() == SQLITE_ROW) {
        auto blob = stmt.columnBlob(2);
        std::vector<float> vec;
        if (!Security::decryptEmbedding(blob, m_masterKey, vec)) {
            ++skipped;
            continue;
        }
        EmbeddingRecord rec;
        rec.embeddingId = stmt.columnInt64(0);
        rec.userId = stmt.columnText(1);
        rec.values = std::move(vec);
        rec.qualityScore = stmt.columnDouble(3);
        rec.modelVersion = stmt.columnText(4);
        rec.createdAt = stmt.columnText(5);
        result.push_back(std::move(rec));
    }

    if (skipped > 0) {
        Logger::warning("UserManager", "Skipped " + std::to_string(skipped) +
                                       " embedding(s) that could not be decrypted with the current key.");
    }
    return result;
}

std::vector<EmbeddingRecord> UserManager::loadUserEmbeddingsForIndex(const std::string& userId) const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT embedding_id, user_id, embedding_data, quality_score, model_version, created_at "
        "FROM Face_Embeddings WHERE user_id = ? ORDER BY embedding_id ASC;"
    );
    std::vector<EmbeddingRecord> result;
    if (!stmt.valid()) return result;
    stmt.bindText(1, userId);

    while (stmt.step() == SQLITE_ROW) {
        auto blob = stmt.columnBlob(2);
        std::vector<float> vec;
        if (!Security::decryptEmbedding(blob, m_masterKey, vec)) {
            continue;
        }
        EmbeddingRecord rec;
        rec.embeddingId = stmt.columnInt64(0);
        rec.userId = stmt.columnText(1);
        rec.values = std::move(vec);
        rec.qualityScore = stmt.columnDouble(3);
        rec.modelVersion = stmt.columnText(4);
        rec.createdAt = stmt.columnText(5);
        result.push_back(std::move(rec));
    }
    return result;
}

} // namespace fas
