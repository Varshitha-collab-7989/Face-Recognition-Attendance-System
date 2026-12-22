#pragma once

#include "Types.h"

#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/objdetect.hpp>

namespace fas {

// Wraps OpenCV FaceRecognizerSF (SFace ONNX model) and maintains an in-memory,
// L2-normalized contiguous float matrix index (N x 128) for fast cosine similarity
// matching across 1,000+ registered users without repeated database queries.
class FaceRecognizer {
public:
    static constexpr int kEmbeddingDim = 128;

    FaceRecognizer() = default;

    bool loadModel(const std::string& modelPath);
    bool isLoaded() const;
    std::string lastError() const { return m_lastError; }

    void setThreshold(double cosineThreshold);
    double threshold() const;

    // Aligns & crops a detected face and extracts an L2-normalized 128-dim SFace embedding.
    std::vector<float> extractEmbedding(const cv::Mat& frameBgr, const DetectedFace& face);

    // Direct cosine similarity between two L2-normalized (or raw) embeddings.
    static float cosineSimilarity(const std::vector<float>& a, const std::vector<float>& b);

    // Normalizes an embedding in place to unit L2 length. Returns false if zero/invalid.
    static bool l2Normalize(std::vector<float>& embedding);

    // Index management (thread-safe; supports incremental updates)
    void rebuildIndex(const std::vector<UserRecord>& users,
                      const std::vector<EmbeddingRecord>& embeddings);
    void upsertUser(const UserRecord& user, const std::vector<std::vector<float>>& embeddings);
    void removeUser(const std::string& userId);
    void clearIndex();

    size_t indexedEmbeddingCount() const;
    size_t indexedUserCount() const;

    // Fast vectorized cosine similarity search via matrix-vector product (O(N * 128), SIMD-friendly).
    MatchResult identify(const std::vector<float>& queryEmbedding) const;

    // Convenience: extract embedding and identify in one call.
    MatchResult recognizeFace(const cv::Mat& frameBgr, const DetectedFace& face);

private:
    struct IndexEntry {
        std::string userId;
        std::string fullName;
        std::string department;
    };

    void rebuildMatrixLocked();

    mutable std::mutex m_modelMutex;
    cv::Ptr<cv::FaceRecognizerSF> m_recognizer;
    std::string m_lastError;

    mutable std::shared_mutex m_indexMutex;
    double m_threshold = 0.363; // Official OpenCV SFace cosine similarity threshold

    // Storage for incremental rebuilds
    std::unordered_map<std::string, UserRecord> m_users;
    std::vector<std::pair<std::string, std::vector<float>>> m_rawEntries;

    // Contiguous normalized matrix (rows = embeddings, cols = 128, CV_32F)
    cv::Mat m_embeddingMatrix;
    std::vector<IndexEntry> m_indexMeta;
};

} // namespace fas
