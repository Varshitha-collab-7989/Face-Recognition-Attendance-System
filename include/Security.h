#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fas {

class Security {
public:
    // Password hashing using PBKDF2-HMAC-SHA256 with random 16-byte salt.
    // Stored format: pbkdf2_sha256$<iterations>$<salt_hex>$<hash_hex>
    static constexpr int kDefaultIterations = 200000;
    static std::string hashPassword(const std::string& password, int iterations = kDefaultIterations);
    static bool verifyPassword(const std::string& password, const std::string& storedHash);

    // Input validation helpers
    static bool isValidUserId(const std::string& userId);
    static bool isValidEmail(const std::string& email);
    static bool isValidPhone(const std::string& phone);
    static std::string validatePasswordStrength(const std::string& password);
    static std::string escapeCsvField(const std::string& field);

    // Biometric encryption at rest (AES-256-GCM)
    // Load existing 32-byte key from keyFilePath or generate & persist a new CSPRNG key.
    // Environment variable FAS_BIOMETRIC_KEY (64 hex chars) overrides key file if set.
    static std::vector<uint8_t> loadOrCreateMasterKey(const std::string& keyFilePath);

    static bool encryptBytes(const std::vector<uint8_t>& plaintext,
                             const std::vector<uint8_t>& key,
                             std::vector<uint8_t>& outBlob);

    static bool decryptBytes(const std::vector<uint8_t>& blob,
                             const std::vector<uint8_t>& key,
                             std::vector<uint8_t>& outPlaintext);

    static bool encryptEmbedding(const std::vector<float>& embedding,
                                 const std::vector<uint8_t>& key,
                                 std::vector<uint8_t>& outBlob);

    static bool decryptEmbedding(const std::vector<uint8_t>& blob,
                                 const std::vector<uint8_t>& key,
                                 std::vector<float>& outEmbedding);

    // Hex helpers
    static std::string toHex(const std::vector<uint8_t>& data);
    static bool fromHex(const std::string& hex, std::vector<uint8_t>& out);
};

} // namespace fas
