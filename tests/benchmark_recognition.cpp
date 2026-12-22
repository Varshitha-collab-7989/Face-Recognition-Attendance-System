#include "FaceRecognizer.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using namespace fas;

int main() {
    std::cout << "========================================================\n";
    std::cout << "  SFace Embedding Index Lookup Benchmark (CPU)\n";
    std::cout << "  Measures in-memory L2-normalized matrix dot-product\n";
    std::cout << "========================================================\n\n";

    std::mt19937 rng(2026);
    std::normal_distribution<float> dist(0.0f, 1.0f);

    auto randomVec = [&]() {
        std::vector<float> v(128);
        for (float& x : v) x = dist(rng);
        FaceRecognizer::l2Normalize(v);
        return v;
    };

    const std::vector<int> userCounts = {100, 1000, 2000, 5000};
    const int samplesPerUser = 3;
    const int queries = 500;

    std::cout << std::left
              << std::setw(12) << "Users"
              << std::setw(14) << "Embeddings"
              << std::setw(16) << "Build (ms)"
              << std::setw(18) << "Avg Query (us)"
              << std::setw(16) << "QPS"
              << '\n';
    std::cout << std::string(76, '-') << '\n';

    for (int nUsers : userCounts) {
        std::vector<UserRecord> users;
        std::vector<EmbeddingRecord> embeddings;
        users.reserve(static_cast<size_t>(nUsers));
        embeddings.reserve(static_cast<size_t>(nUsers * samplesPerUser));

        for (int u = 0; u < nUsers; ++u) {
            UserRecord ur;
            ur.userId = "U" + std::to_string(u);
            ur.fullName = "User " + std::to_string(u);
            ur.department = "Dept" + std::to_string(u % 8);
            users.push_back(ur);

            auto base = randomVec();
            for (int s = 0; s < samplesPerUser; ++s) {
                EmbeddingRecord er;
                er.userId = ur.userId;
                er.values = base;
                for (float& x : er.values) x += dist(rng) * 0.02f;
                FaceRecognizer::l2Normalize(er.values);
                embeddings.push_back(std::move(er));
            }
        }

        FaceRecognizer rec;
        auto t0 = std::chrono::steady_clock::now();
        rec.rebuildIndex(users, embeddings);
        auto t1 = std::chrono::steady_clock::now();
        double buildMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

        std::vector<std::vector<float>> probes;
        probes.reserve(queries);
        for (int q = 0; q < queries; ++q) {
            probes.push_back(embeddings[static_cast<size_t>((q * 13) % embeddings.size())].values);
        }

        int correct = 0;
        auto q0 = std::chrono::steady_clock::now();
        for (const auto& p : probes) {
            auto m = rec.identify(p);
            if (m.matched) ++correct;
        }
        auto q1 = std::chrono::steady_clock::now();
        double totalUs = std::chrono::duration<double, std::micro>(q1 - q0).count();
        double avgUs = totalUs / queries;
        double qps = (avgUs > 0.0) ? (1e6 / avgUs) : 0.0;

        std::cout << std::left
                  << std::setw(12) << nUsers
                  << std::setw(14) << (nUsers * samplesPerUser)
                  << std::setw(16) << std::fixed << std::setprecision(2) << buildMs
                  << std::setw(18) << std::fixed << std::setprecision(1) << avgUs
                  << std::setw(16) << std::fixed << std::setprecision(0) << qps
                  << "  (matched " << correct << "/" << queries << ")\n";
    }

    return 0;
}
