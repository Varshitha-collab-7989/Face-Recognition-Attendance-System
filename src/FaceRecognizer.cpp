#include "FaceRecognizer.h"
#include "FaceDetector.h"
#include "Logger.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <unordered_map>

namespace fas {

bool FaceRecognizer::loadModel(const std::string& modelPath) {
    std::lock_guard<std::mutex> lock(m_modelMutex);
    m_recognizer.release();
    m_lastError.clear();

    std::string resolved = FaceDetector::resolveModelPath(modelPath, "face_recognition_sface_2021dec.onnx");
    if (!std::filesystem::exists(resolved)) {
        m_lastError = "SFace model file not found: " + resolved;
        Logger::error("FaceRecognizer", m_lastError);
        return false;
    }

    try {
        m_recognizer = cv::FaceRecognizerSF::create(
            resolved,
            "",
            cv::dnn::DNN_BACKEND_OPENCV,
            cv::dnn::DNN_TARGET_CPU
        );
        if (!m_recognizer) {
            m_lastError = "OpenCV failed to create FaceRecognizerSF instance.";
            Logger::error("FaceRecognizer", m_lastError);
            return false;
        }
    } catch (const cv::Exception& ex) {
        m_lastError = std::string("OpenCV exception loading SFace: ") + ex.what();
        Logger::error("FaceRecognizer", m_lastError);
        m_recognizer.release();
        return false;
    }

    Logger::info("FaceRecognizer", "Loaded SFace model from: " + resolved);
    return true;
}

bool FaceRecognizer::isLoaded() const {
    std::lock_guard<std::mutex> lock(m_modelMutex);
    return !m_recognizer.empty();
}

void FaceRecognizer::setThreshold(double cosineThreshold) {
    std::unique_lock<std::shared_mutex> lock(m_indexMutex);
    m_threshold = std::clamp(cosineThreshold, 0.10, 0.95);
}

double FaceRecognizer::threshold() const {
    std::shared_lock<std::shared_mutex> lock(m_indexMutex);
    return m_threshold;
}

bool FaceRecognizer::l2Normalize(std::vector<float>& embedding) {
    if (embedding.empty()) return false;
    double sumSq = 0.0;
    for (float v : embedding) {
        if (!std::isfinite(v)) return false;
        sumSq += static_cast<double>(v) * static_cast<double>(v);
    }
    if (sumSq <= 1e-12) return false;
    float invNorm = static_cast<float>(1.0 / std::sqrt(sumSq));
    for (float& v : embedding) {
        v *= invNorm;
    }
    return true;
}

float FaceRecognizer::cosineSimilarity(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size() || a.empty()) return -1.0f;
    double dot = 0.0, normA = 0.0, normB = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        dot += static_cast<double>(a[i]) * static_cast<double>(b[i]);
        normA += static_cast<double>(a[i]) * static_cast<double>(a[i]);
        normB += static_cast<double>(b[i]) * static_cast<double>(b[i]);
    }
    if (normA <= 1e-12 || normB <= 1e-12) return -1.0f;
    return static_cast<float>(dot / (std::sqrt(normA) * std::sqrt(normB)));
}

std::vector<float> FaceRecognizer::extractEmbedding(const cv::Mat& frameBgr, const DetectedFace& face) {
    if (frameBgr.empty() || face.rawDetectionRow.empty()) {
        return {};
    }

    std::lock_guard<std::mutex> lock(m_modelMutex);
    if (!m_recognizer) {
        return {};
    }

    try {
        cv::Mat alignedFace;
        m_recognizer->alignCrop(frameBgr, face.rawDetectionRow, alignedFace);
        if (alignedFace.empty()) {
            return {};
        }

        cv::Mat feature;
        m_recognizer->feature(alignedFace, feature);
        if (feature.empty()) {
            return {};
        }

        cv::Mat continuous = feature.reshape(1, 1);
        if (continuous.type() != CV_32F) {
            continuous.convertTo(continuous, CV_32F);
        }
        if (!continuous.isContinuous()) {
            continuous = continuous.clone();
        }

        std::vector<float> emb(static_cast<size_t>(continuous.cols));
        std::memcpy(emb.data(), continuous.ptr<float>(0), emb.size() * sizeof(float));
        if (!l2Normalize(emb)) {
            return {};
        }
        return emb;
    } catch (const cv::Exception& ex) {
        Logger::error("FaceRecognizer", std::string("Feature extraction error: ") + ex.what());
        return {};
    }
}

void FaceRecognizer::rebuildMatrixLocked() {
    m_indexMeta.clear();
    m_embeddingMatrix.release();

    if (m_rawEntries.empty()) {
        return;
    }

    const int dim = static_cast<int>(m_rawEntries.front().second.size());
    if (dim <= 0) {
        return;
    }

    // Count valid entries matching dim
    int validRows = 0;
    for (const auto& [uid, vec] : m_rawEntries) {
        if (static_cast<int>(vec.size()) == dim && m_users.count(uid) > 0) {
            ++validRows;
        }
    }
    if (validRows == 0) {
        return;
    }

    m_embeddingMatrix.create(validRows, dim, CV_32F);
    m_indexMeta.reserve(static_cast<size_t>(validRows));

    int r = 0;
    for (const auto& [uid, vec] : m_rawEntries) {
        if (static_cast<int>(vec.size()) != dim) continue;
        auto it = m_users.find(uid);
        if (it == m_users.end()) continue;

        std::memcpy(m_embeddingMatrix.ptr<float>(r), vec.data(), static_cast<size_t>(dim) * sizeof(float));
        IndexEntry meta;
        meta.userId = it->second.userId;
        meta.fullName = it->second.fullName;
        meta.department = it->second.department;
        m_indexMeta.push_back(std::move(meta));
        ++r;
    }
}

void FaceRecognizer::rebuildIndex(const std::vector<UserRecord>& users,
                                  const std::vector<EmbeddingRecord>& embeddings) {
    std::unique_lock<std::shared_mutex> lock(m_indexMutex);
    m_users.clear();
    m_rawEntries.clear();

    for (const auto& u : users) {
        m_users[u.userId] = u;
    }

    m_rawEntries.reserve(embeddings.size());
    for (const auto& e : embeddings) {
        if (e.values.empty()) continue;
        std::vector<float> norm = e.values;
        if (!l2Normalize(norm)) continue;
        m_rawEntries.emplace_back(e.userId, std::move(norm));
    }

    rebuildMatrixLocked();
    Logger::info("FaceRecognizer", "Rebuilt embedding index: " +
                                   std::to_string(m_users.size()) + " user(s), " +
                                   std::to_string(m_indexMeta.size()) + " embedding(s).");
}

void FaceRecognizer::upsertUser(const UserRecord& user,
                                const std::vector<std::vector<float>>& embeddings) {
    std::unique_lock<std::shared_mutex> lock(m_indexMutex);
    m_users[user.userId] = user;

    // Replace existing entries for this user
    m_rawEntries.erase(
        std::remove_if(m_rawEntries.begin(), m_rawEntries.end(),
                       [&](const auto& pair) { return pair.first == user.userId; }),
        m_rawEntries.end()
    );

    for (const auto& emb : embeddings) {
        std::vector<float> norm = emb;
        if (l2Normalize(norm)) {
            m_rawEntries.emplace_back(user.userId, std::move(norm));
        }
    }

    rebuildMatrixLocked();
}

void FaceRecognizer::removeUser(const std::string& userId) {
    std::unique_lock<std::shared_mutex> lock(m_indexMutex);
    m_users.erase(userId);
    m_rawEntries.erase(
        std::remove_if(m_rawEntries.begin(), m_rawEntries.end(),
                       [&](const auto& pair) { return pair.first == userId; }),
        m_rawEntries.end()
    );
    rebuildMatrixLocked();
}

void FaceRecognizer::clearIndex() {
    std::unique_lock<std::shared_mutex> lock(m_indexMutex);
    m_users.clear();
    m_rawEntries.clear();
    m_indexMeta.clear();
    m_embeddingMatrix.release();
}

size_t FaceRecognizer::indexedEmbeddingCount() const {
    std::shared_lock<std::shared_mutex> lock(m_indexMutex);
    return m_indexMeta.size();
}

size_t FaceRecognizer::indexedUserCount() const {
    std::shared_lock<std::shared_mutex> lock(m_indexMutex);
    return m_users.size();
}

MatchResult FaceRecognizer::identify(const std::vector<float>& queryEmbedding) const {
    MatchResult res;
    if (queryEmbedding.empty()) {
        res.statusMessage = "Invalid embedding";
        return res;
    }

    std::vector<float> q = queryEmbedding;
    if (!l2Normalize(q)) {
        res.statusMessage = "Zero-norm embedding";
        return res;
    }

    std::shared_lock<std::shared_mutex> lock(m_indexMutex);
    if (m_embeddingMatrix.empty() || m_indexMeta.empty()) {
        res.statusMessage = "No registered users";
        return res;
    }
    if (static_cast<int>(q.size()) != m_embeddingMatrix.cols) {
        res.statusMessage = "Embedding dimension mismatch";
        return res;
    }

    // Vectorized matrix-vector dot product: scores[i] = cosine_similarity(entry_i, query)
    cv::Mat queryCol(static_cast<int>(q.size()), 1, CV_32F, q.data());
    cv::Mat scores = m_embeddingMatrix * queryCol; // (N x 1) CV_32F

    // Aggregate best similarity per user (multi-pose enrollment boosts robustness)
    const float* scorePtr = scores.ptr<float>(0);
    int bestRow = -1;
    float bestScore = -1.0f;

    std::unordered_map<std::string, std::pair<float, float>> userTopTwo; // best, secondBest
    for (int i = 0; i < scores.rows; ++i) {
        float s = scorePtr[i];
        if (s > bestScore) {
            bestScore = s;
            bestRow = i;
        }
        const auto& uid = m_indexMeta[static_cast<size_t>(i)].userId;
        auto it = userTopTwo.find(uid);
        if (it == userTopTwo.end()) {
            userTopTwo.emplace(uid, std::make_pair(s, -1.0f));
        } else if (s > it->second.first) {
            it->second.second = it->second.first;
            it->second.first = s;
        } else if (s > it->second.second) {
            it->second.second = s;
        }
    }

    if (bestRow < 0) {
        res.statusMessage = "No match";
        return res;
    }

    // Pick best user considering top-2 consensus if available (weighted 80% best, 20% 2nd best)
    std::string consensusUserId = m_indexMeta[static_cast<size_t>(bestRow)].userId;
    float consensusScore = bestScore;
    for (const auto& [uid, top2] : userTopTwo) {
        float blended = (top2.second > -0.5f) ? (0.80f * top2.first + 0.20f * top2.second) : top2.first;
        if (blended > consensusScore + 0.015f) {
            consensusScore = blended;
            consensusUserId = uid;
        }
    }

    res.similarity = bestScore;
    auto uIt = m_users.find(consensusUserId);
    if (bestScore >= static_cast<float>(m_threshold) && uIt != m_users.end()) {
        res.matched = true;
        res.userId = uIt->second.userId;
        res.fullName = uIt->second.fullName;
        res.department = uIt->second.department;
        res.statusMessage = "Recognized";
    } else {
        res.matched = false;
        res.statusMessage = "Unknown Person";
    }
    return res;
}

MatchResult FaceRecognizer::recognizeFace(const cv::Mat& frameBgr, const DetectedFace& face) {
    auto emb = extractEmbedding(frameBgr, face);
    if (emb.empty()) {
        MatchResult res;
        res.statusMessage = "Feature extraction failed";
        return res;
    }
    return identify(emb);
}

} // namespace fas
