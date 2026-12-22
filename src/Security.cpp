#include "Security.h"
#include "Logger.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace fas {

namespace {
constexpr std::array<uint8_t, 4> kEncMagic = {'E', 'N', 'C', '1'};
constexpr size_t kGcmIvLen = 12;
constexpr size_t kGcmTagLen = 16;
constexpr size_t kKeyLen = 32;
constexpr size_t kSaltLen = 16;
constexpr size_t kHashLen = 32;
} // namespace

std::string Security::toHex(const std::vector<uint8_t>& data) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (uint8_t b : data) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

bool Security::fromHex(const std::string& hex, std::vector<uint8_t>& out) {
    if (hex.size() % 2 != 0) {
        return false;
    }
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = nibble(hex[i]);
        int lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

std::string Security::hashPassword(const std::string& password, int iterations) {
    if (iterations < 10000) {
        iterations = kDefaultIterations;
    }
    std::vector<uint8_t> salt(kSaltLen);
    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1) {
        throw std::runtime_error("CSPRNG failure while generating password salt");
    }
    std::vector<uint8_t> derived(kHashLen);
    if (PKCS5_PBKDF2_HMAC(password.c_str(),
                          static_cast<int>(password.size()),
                          salt.data(),
                          static_cast<int>(salt.size()),
                          iterations,
                          EVP_sha256(),
                          static_cast<int>(derived.size()),
                          derived.data()) != 1) {
        throw std::runtime_error("PBKDF2-HMAC-SHA256 failed");
    }

    std::ostringstream oss;
    oss << "pbkdf2_sha256$" << iterations << "$" << toHex(salt) << "$" << toHex(derived);
    OPENSSL_cleanse(derived.data(), derived.size());
    return oss.str();
}

bool Security::verifyPassword(const std::string& password, const std::string& storedHash) {
    std::istringstream iss(storedHash);
    std::string algo, iterStr, saltHex, hashHex;
    if (!std::getline(iss, algo, '$') ||
        !std::getline(iss, iterStr, '$') ||
        !std::getline(iss, saltHex, '$') ||
        !std::getline(iss, hashHex, '$')) {
        return false;
    }
    if (algo != "pbkdf2_sha256") {
        return false;
    }
    int iterations = 0;
    try {
        iterations = std::stoi(iterStr);
    } catch (...) {
        return false;
    }
    if (iterations <= 0) {
        return false;
    }

    std::vector<uint8_t> salt, expectedHash;
    if (!fromHex(saltHex, salt) || !fromHex(hashHex, expectedHash) || expectedHash.empty()) {
        return false;
    }

    std::vector<uint8_t> derived(expectedHash.size());
    if (PKCS5_PBKDF2_HMAC(password.c_str(),
                          static_cast<int>(password.size()),
                          salt.data(),
                          static_cast<int>(salt.size()),
                          iterations,
                          EVP_sha256(),
                          static_cast<int>(derived.size()),
                          derived.data()) != 1) {
        return false;
    }

    bool match = (CRYPTO_memcmp(derived.data(), expectedHash.data(), expectedHash.size()) == 0);
    OPENSSL_cleanse(derived.data(), derived.size());
    return match;
}

bool Security::isValidUserId(const std::string& userId) {
    if (userId.empty() || userId.size() > 64) {
        return false;
    }
    return std::all_of(userId.begin(), userId.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '-' || c == '_' || c == '.';
    });
}

bool Security::isValidEmail(const std::string& email) {
    if (email.empty()) {
        return true; // Optional field
    }
    static const std::regex kEmailRegex(R"(^[A-Za-z0-9._%+\-]+@[A-Za-z0-9.\-]+\.[A-Za-z]{2,}$)");
    return std::regex_match(email, kEmailRegex);
}

bool Security::isValidPhone(const std::string& phone) {
    if (phone.empty()) {
        return true; // Optional field
    }
    int digits = 0;
    for (unsigned char c : phone) {
        if (std::isdigit(c)) {
            ++digits;
        } else if (c != '+' && c != '-' && c != ' ' && c != '(' && c != ')') {
            return false;
        }
    }
    return digits >= 7 && digits <= 15;
}

std::string Security::validatePasswordStrength(const std::string& password) {
    if (password.size() < 8) {
        return "Password must be at least 8 characters long.";
    }
    bool hasUpper = false, hasLower = false, hasDigit = false;
    for (unsigned char c : password) {
        if (std::isupper(c)) hasUpper = true;
        else if (std::islower(c)) hasLower = true;
        else if (std::isdigit(c)) hasDigit = true;
    }
    if (!hasUpper || !hasLower || !hasDigit) {
        return "Password must contain at least one uppercase letter, one lowercase letter, and one digit.";
    }
    return "";
}

std::string Security::escapeCsvField(const std::string& field) {
    // Mitigate CSV formula injection (Excel/Sheets DDE) when exporting untrusted strings.
    std::string sanitized = field;
    if (!sanitized.empty() &&
        (sanitized[0] == '=' || sanitized[0] == '+' || sanitized[0] == '-' || sanitized[0] == '@')) {
        sanitized = "'" + sanitized;
    }
    bool needsQuotes = sanitized.find_first_of(",\"\r\n") != std::string::npos;
    if (!needsQuotes) {
        return sanitized;
    }
    std::string out;
    out.reserve(sanitized.size() + 2);
    out.push_back('"');
    for (char c : sanitized) {
        if (c == '"') {
            out.push_back('"');
        }
        out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::vector<uint8_t> Security::loadOrCreateMasterKey(const std::string& keyFilePath) {
    if (const char* envKey = std::getenv("FAS_BIOMETRIC_KEY")) {
        std::vector<uint8_t> decoded;
        if (fromHex(envKey, decoded) && decoded.size() == kKeyLen) {
            return decoded;
        }
        Logger::warning("Security", "FAS_BIOMETRIC_KEY is invalid; falling back to local keystore.");
    }

    std::filesystem::path p(keyFilePath);
    if (std::filesystem::exists(p)) {
        std::ifstream in(p, std::ios::binary);
        std::vector<uint8_t> key((std::istreambuf_iterator<char>(in)),
                                 std::istreambuf_iterator<char>());
        if (key.size() == kKeyLen) {
            return key;
        }
        // If file stored hex text
        std::string hexStr(key.begin(), key.end());
        hexStr.erase(std::remove_if(hexStr.begin(), hexStr.end(), [](unsigned char c) {
            return std::isspace(c);
        }), hexStr.end());
        std::vector<uint8_t> decoded;
        if (fromHex(hexStr, decoded) && decoded.size() == kKeyLen) {
            return decoded;
        }
        Logger::warning("Security", "Key file had unexpected length; regenerating keystore.");
    }

    std::vector<uint8_t> key(kKeyLen);
    if (RAND_bytes(key.data(), static_cast<int>(key.size())) != 1) {
        throw std::runtime_error("CSPRNG failure while generating biometric master key");
    }

    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(reinterpret_cast<const char*>(key.data()), static_cast<std::streamsize>(key.size()));
        out.close();
#ifndef _WIN32
        std::error_code ec;
        std::filesystem::permissions(p,
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
            std::filesystem::perm_options::replace, ec);
#endif
    } else {
        Logger::warning("Security", "Could not persist master key file; key lives in memory only.");
    }
    return key;
}

bool Security::encryptBytes(const std::vector<uint8_t>& plaintext,
                            const std::vector<uint8_t>& key,
                            std::vector<uint8_t>& outBlob) {
    if (key.size() != kKeyLen) {
        return false;
    }
    std::array<uint8_t, kGcmIvLen> iv{};
    if (RAND_bytes(iv.data(), static_cast<int>(iv.size())) != 1) {
        return false;
    }

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;

    std::vector<uint8_t> ciphertext(plaintext.size() + 16);
    int len = 0;
    int ciphertextLen = 0;
    std::array<uint8_t, kGcmTagLen> tag{};
    bool ok = false;

    do {
        if (EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) break;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(iv.size()), nullptr) != 1) break;
        if (EVP_EncryptInit_ex(ctx, nullptr, nullptr, key.data(), iv.data()) != 1) break;
        if (!plaintext.empty()) {
            if (EVP_EncryptUpdate(ctx, ciphertext.data(), &len, plaintext.data(),
                                  static_cast<int>(plaintext.size())) != 1) break;
            ciphertextLen = len;
        }
        if (EVP_EncryptFinal_ex(ctx, ciphertext.data() + ciphertextLen, &len) != 1) break;
        ciphertextLen += len;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, static_cast<int>(tag.size()), tag.data()) != 1) break;
        ok = true;
    } while (false);

    EVP_CIPHER_CTX_free(ctx);
    if (!ok) return false;

    outBlob.clear();
    outBlob.reserve(kEncMagic.size() + kGcmIvLen + kGcmTagLen + static_cast<size_t>(ciphertextLen));
    outBlob.insert(outBlob.end(), kEncMagic.begin(), kEncMagic.end());
    outBlob.insert(outBlob.end(), iv.begin(), iv.end());
    outBlob.insert(outBlob.end(), tag.begin(), tag.end());
    outBlob.insert(outBlob.end(), ciphertext.begin(), ciphertext.begin() + ciphertextLen);
    return true;
}

bool Security::decryptBytes(const std::vector<uint8_t>& blob,
                            const std::vector<uint8_t>& key,
                            std::vector<uint8_t>& outPlaintext) {
    if (key.size() != kKeyLen) {
        return false;
    }
    const size_t headerLen = kEncMagic.size() + kGcmIvLen + kGcmTagLen;
    if (blob.size() < headerLen) {
        return false;
    }
    if (!std::equal(kEncMagic.begin(), kEncMagic.end(), blob.begin())) {
        return false;
    }

    const uint8_t* iv = blob.data() + kEncMagic.size();
    const uint8_t* tag = iv + kGcmIvLen;
    const uint8_t* ct = tag + kGcmTagLen;
    int ctLen = static_cast<int>(blob.size() - headerLen);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;

    outPlaintext.assign(static_cast<size_t>(ctLen), 0);
    int len = 0;
    int ptLen = 0;
    bool ok = false;

    do {
        if (EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) break;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(kGcmIvLen), nullptr) != 1) break;
        if (EVP_DecryptInit_ex(ctx, nullptr, nullptr, key.data(), iv) != 1) break;
        if (ctLen > 0) {
            if (EVP_DecryptUpdate(ctx, outPlaintext.data(), &len, ct, ctLen) != 1) break;
            ptLen = len;
        }
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, static_cast<int>(kGcmTagLen),
                                const_cast<uint8_t*>(tag)) != 1) break;
        if (EVP_DecryptFinal_ex(ctx, outPlaintext.data() + ptLen, &len) <= 0) break;
        ptLen += len;
        outPlaintext.resize(static_cast<size_t>(ptLen));
        ok = true;
    } while (false);

    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        OPENSSL_cleanse(outPlaintext.data(), outPlaintext.size());
        outPlaintext.clear();
    }
    return ok;
}

bool Security::encryptEmbedding(const std::vector<float>& embedding,
                                const std::vector<uint8_t>& key,
                                std::vector<uint8_t>& outBlob) {
    if (embedding.empty()) return false;
    const size_t byteCount = embedding.size() * sizeof(float);
    std::vector<uint8_t> raw(byteCount);
    std::memcpy(raw.data(), embedding.data(), byteCount);
    bool ok = encryptBytes(raw, key, outBlob);
    OPENSSL_cleanse(raw.data(), raw.size());
    return ok;
}

bool Security::decryptEmbedding(const std::vector<uint8_t>& blob,
                                const std::vector<uint8_t>& key,
                                std::vector<float>& outEmbedding) {
    std::vector<uint8_t> raw;
    if (!decryptBytes(blob, key, raw)) {
        return false;
    }
    if (raw.empty() || (raw.size() % sizeof(float)) != 0) {
        OPENSSL_cleanse(raw.data(), raw.size());
        return false;
    }
    outEmbedding.resize(raw.size() / sizeof(float));
    std::memcpy(outEmbedding.data(), raw.data(), raw.size());
    OPENSSL_cleanse(raw.data(), raw.size());
    return true;
}

} // namespace fas
