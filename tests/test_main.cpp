#include "AttendanceManager.h"
#include "AuthManager.h"
#include "DatabaseManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "Security.h"
#include "UserManager.h"

#include <atomic>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <opencv2/imgproc.hpp>

using namespace fas;

namespace {
int g_passed = 0;
int g_failed = 0;

void check(bool cond, const std::string& name) {
    if (cond) {
        ++g_passed;
        std::cout << "  [PASS] " << name << '\n';
    } else {
        ++g_failed;
        std::cerr << "  [FAIL] " << name << '\n';
    }
}

std::vector<float> makeRandomUnitEmbedding(int seed, int dim = 128) {
    std::mt19937 rng(static_cast<unsigned>(seed));
    std::normal_distribution<float> dist(0.0f, 1.0f);
    std::vector<float> v(static_cast<size_t>(dim));
    for (float& x : v) x = dist(rng);
    FaceRecognizer::l2Normalize(v);
    return v;
}

std::vector<float> perturbUnitEmbedding(const std::vector<float>& base, float noiseScale, int seed) {
    std::mt19937 rng(static_cast<unsigned>(seed));
    std::normal_distribution<float> dist(0.0f, noiseScale);
    std::vector<float> v = base;
    for (float& x : v) x += dist(rng);
    FaceRecognizer::l2Normalize(v);
    return v;
}

} // namespace

int main() {
    std::cout << "========================================================\n";
    std::cout << "  FaceAttendanceSystem Automated Test Suite\n";
    std::cout << "========================================================\n";

    // Temporary test directory
    namespace fs = std::filesystem;
    fs::path tempDir = fs::temp_directory_path() / "fas_test_suite";
    std::error_code ec;
    fs::remove_all(tempDir, ec);
    fs::create_directories(tempDir, ec);

    // ------------------------------------------------------------------
    // 1. Admin Authentication
    // ------------------------------------------------------------------
    std::cout << "\n[1] Admin Authentication Tests\n";
    DatabaseManager db;
    check(db.open((tempDir / "test.db").string()), "Open SQLite database and apply schema");

    AuthManager auth(db);
    const std::string testAdminPass = "TestPass@2026";
    const std::string testNewPass = "Stronger@2027";
    check(auth.ensureDefaultAdmin("testadmin", testAdminPass), "Bootstrap test admin account");
    check(!auth.login("testadmin", "WrongPassword1").ok, "Reject wrong admin password");
    check(!auth.login("nonexistent", testAdminPass).ok, "Reject unknown username");
    check(auth.login("testadmin", testAdminPass).ok, "Accept valid admin credentials");
    check(auth.isAuthenticated(), "Session is active after login");
    check(!auth.changePassword("WrongCurr1", testNewPass).ok, "Reject password change with wrong current password");
    check(!auth.changePassword(testAdminPass, "weak").ok, "Reject weak new password");
    check(auth.changePassword(testAdminPass, testNewPass).ok, "Change admin password successfully");
    auth.logout();
    check(!auth.isAuthenticated(), "Session cleared after logout");
    check(!auth.login("testadmin", testAdminPass).ok, "Old password no longer works");
    check(auth.login("testadmin", testNewPass).ok, "New password works");

    // ------------------------------------------------------------------
    // 2. Security: PBKDF2 & AES-256-GCM Biometric Encryption
    // ------------------------------------------------------------------
    std::cout << "\n[2] Biometric Encryption & Security Tests\n";
    std::vector<uint8_t> key = Security::loadOrCreateMasterKey((tempDir / "test.key").string());
    check(key.size() == 32, "Generated 256-bit master key");
    auto sampleEmb = makeRandomUnitEmbedding(42);
    std::vector<uint8_t> encryptedBlob;
    check(Security::encryptEmbedding(sampleEmb, key, encryptedBlob), "Encrypt 128-dim embedding with AES-256-GCM");
    check(encryptedBlob.size() > sampleEmb.size() * sizeof(float), "Encrypted blob contains magic/IV/tag overhead");
    std::vector<float> decryptedEmb;
    check(Security::decryptEmbedding(encryptedBlob, key, decryptedEmb), "Decrypt embedding back with valid key");
    check(FaceRecognizer::cosineSimilarity(sampleEmb, decryptedEmb) > 0.99999f, "Decrypted embedding matches original");
    // Tamper check (GCM auth tag must reject corruption)
    encryptedBlob.back() ^= 0xFF;
    std::vector<float> tamperedOut;
    check(!Security::decryptEmbedding(encryptedBlob, key, tamperedOut), "Tampered encrypted embedding rejected by GCM tag");
    check(Security::escapeCsvField("=CMD|' /C calc'!A0").rfind("'=", 0) == 0, "CSV formula injection neutralized");

    // ------------------------------------------------------------------
    // 3. New User Registration & Duplicate Prevention
    // ------------------------------------------------------------------
    std::cout << "\n[3] User Registration & Duplicate Prevention Tests\n";
    UserManager userMgr(db, key);
    UserRecord alice;
    alice.userId = "EMP-001";
    alice.fullName = "Alice Johnson";
    alice.department = "Engineering";
    alice.email = "alice@example.com";
    alice.phone = "+1 555 1234";
    alice.consentGiven = false;

    auto aliceEmb1 = makeRandomUnitEmbedding(101);
    auto aliceEmb2 = perturbUnitEmbedding(aliceEmb1, 0.02f, 102);

    check(!userMgr.registerUserWithEmbeddings(alice, {aliceEmb1, aliceEmb2}).ok,
          "Reject registration without biometric consent");
    alice.consentGiven = true;
    check(userMgr.registerUserWithEmbeddings(alice, {aliceEmb1, aliceEmb2}, {0.91, 0.88}).ok,
          "Register Alice with 2 encrypted embeddings");
    check(!userMgr.registerUserWithEmbeddings(alice, {aliceEmb1}).ok,
          "Reject duplicate User ID registration");

    UserRecord bob;
    bob.userId = "EMP-002";
    bob.fullName = "Bob Smith";
    bob.department = "Operations";
    bob.email = "bob@example.com";
    bob.consentGiven = true;
    auto bobEmb1 = makeRandomUnitEmbedding(201);
    check(userMgr.registerUserWithEmbeddings(bob, {bobEmb1}, {0.85}).ok,
          "Register Bob with 1 encrypted embedding");

    UserRecord carol;
    carol.userId = "EMP-003";
    carol.fullName = "Carol White";
    carol.department = "Engineering";
    carol.email = "carol@example.com";
    carol.consentGiven = true;
    auto carolEmb1 = makeRandomUnitEmbedding(301);
    check(userMgr.registerUserWithEmbeddings(carol, {carolEmb1}, {0.87}).ok,
          "Register Carol with 1 encrypted embedding");

    check(userMgr.totalUserCount() == 3, "Total user count is 3");
    check(userMgr.loadAllEmbeddingsForIndex().size() == 4, "Loaded 4 decrypted embeddings for recognition index");

    // ------------------------------------------------------------------
    // 4. Recognition Index: Registered Match, Unknown Rejection, Multi-face
    // ------------------------------------------------------------------
    std::cout << "\n[4] Recognition Index Matching Tests\n";
    FaceRecognizer recognizer;
    recognizer.setThreshold(0.363);
    recognizer.rebuildIndex(userMgr.listUsers(), userMgr.loadAllEmbeddingsForIndex());

    auto aliceProbe = perturbUnitEmbedding(aliceEmb1, 0.03f, 999);
    auto matchAlice = recognizer.identify(aliceProbe);
    check(matchAlice.matched && matchAlice.userId == "EMP-001", "Recognize registered user Alice");

    auto bobProbe = perturbUnitEmbedding(bobEmb1, 0.03f, 998);
    auto matchBob = recognizer.identify(bobProbe);
    check(matchBob.matched && matchBob.userId == "EMP-002", "Recognize registered user Bob (multi-user separation)");

    auto unknownProbe = makeRandomUnitEmbedding(7777);
    auto matchUnknown = recognizer.identify(unknownProbe);
    check(!matchUnknown.matched, "Reject unknown face embedding below cosine threshold");

    // Verify multi-face batch identification (simulating 3 faces in one frame)
    std::vector<std::vector<float>> frameFaces = {aliceProbe, unknownProbe, bobProbe};
    int recognizedInFrame = 0;
    for (const auto& fEmb : frameFaces) {
        if (recognizer.identify(fEmb).matched) ++recognizedInFrame;
    }
    check(recognizedInFrame == 2, "Multi-face batch identifies 2 known and rejects 1 unknown");

    // ------------------------------------------------------------------
    // 5. Real ONNX Model Loading Check (YuNet & SFace)
    // ------------------------------------------------------------------
    std::cout << "\n[5] OpenCV YuNet & SFace ONNX Model Tests\n";
    FaceDetector detector;
    bool yunetLoaded = detector.loadModel("models/yunet.onnx");
    bool sfaceLoaded = recognizer.loadModel("models/sface.onnx");
    if (yunetLoaded && sfaceLoaded) {
        check(true, "Loaded official YuNet & SFace ONNX models");
        // Verify blank frame returns 0 faces cleanly without crashing
        cv::Mat blankFrame(480, 640, CV_8UC3, cv::Scalar(30, 30, 30));
        check(detector.detect(blankFrame).empty(), "YuNet returns 0 faces on blank frame");
    } else {
        std::cout << "  [SKIP] ONNX models not found relative to CWD (run from repo root after download)\n";
    }

    // ------------------------------------------------------------------
    // 6. Attendance Marking, Duplicate Prevention & Concurrency
    // ------------------------------------------------------------------
    std::cout << "\n[6] Attendance Marking & Concurrency Tests\n";
    AttendanceManager attMgr(db);

    auto m1 = attMgr.markAttendance("EMP-001", 0.78, "09:15:00", "2026-12-22", "09:05:00");
    check(m1.outcome == AttendanceMarkOutcome::Marked && m1.status == "Present",
          "Mark Alice as Present before cutoff");

    auto m1Dup = attMgr.markAttendance("EMP-001", 0.81, "09:15:00", "2026-12-22", "09:10:00");
    check(m1Dup.outcome == AttendanceMarkOutcome::AlreadyMarked,
          "Prevent duplicate attendance for Alice on same day");

    auto m2 = attMgr.markAttendance("EMP-002", 0.72, "09:15:00", "2026-12-22", "09:30:00");
    check(m2.outcome == AttendanceMarkOutcome::Marked && m2.status == "Late",
          "Mark Bob as Late after cutoff");

    auto mUnknown = attMgr.markAttendance("DOES-NOT-EXIST", 0.90, "09:15:00", "2026-12-22", "09:00:00");
    check(mUnknown.outcome == AttendanceMarkOutcome::UserNotFound,
          "Reject attendance for unregistered user ID");

    // Concurrent race test: 8 threads simultaneously trying to mark Carol
    std::atomic<int> markedCount{0};
    std::atomic<int> alreadyCount{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&]() {
            auto r = attMgr.markAttendance("EMP-003", 0.75, "09:15:00", "2026-12-22", "09:12:00");
            if (r.outcome == AttendanceMarkOutcome::Marked) ++markedCount;
            else if (r.outcome == AttendanceMarkOutcome::AlreadyMarked) ++alreadyCount;
        });
    }
    for (auto& th : threads) th.join();
    check(markedCount == 1 && alreadyCount == 7,
          "Concurrent attendance marking creates exactly 1 row (7 rejected as duplicate)");

    // ------------------------------------------------------------------
    // 7. Filtering, Dashboard Stats & CSV Export
    // ------------------------------------------------------------------
    std::cout << "\n[7] Filtering, Dashboard Stats & CSV Export Tests\n";
    AttendanceFilter engFilter;
    engFilter.department = "Engineering";
    auto engRecs = attMgr.queryRecords(engFilter);
    check(engRecs.size() == 2, "Filter attendance by department (Engineering = 2)");

    AttendanceFilter lateFilter;
    lateFilter.status = "Late";
    auto lateRecs = attMgr.queryRecords(lateFilter);
    check(lateRecs.size() == 1 && lateRecs[0].userId == "EMP-002", "Filter attendance by status (Late = Bob)");

    auto stats = attMgr.getDashboardStats("2026-12-22");
    check(stats.totalUsers == 3 && stats.presentToday == 2 && stats.lateToday == 1 && stats.absentToday == 0,
          "Dashboard stats reflect exact daily counts");

    fs::path csvPath = tempDir / "export.csv";
    check(attMgr.exportToCsv(engRecs, csvPath.string()).ok, "Export filtered records to CSV");
    std::ifstream csvIn(csvPath);
    std::string headerLine;
    std::getline(csvIn, headerLine);
    int dataLines = 0;
    std::string line;
    while (std::getline(csvIn, line)) {
        if (!line.empty()) ++dataLines;
    }
    check(headerLine.find("Attendance ID") == 0 && dataLines == 2, "CSV contains valid header and 2 data rows");

    // ------------------------------------------------------------------
    // 8. Biometric Deletion & Database Error Handling
    // ------------------------------------------------------------------
    std::cout << "\n[8] Biometric Erasure & Error Handling Tests\n";
    check(userMgr.deleteBiometricData("EMP-001").ok, "Delete biometric embeddings for Alice");
    auto aliceAfter = userMgr.getUser("EMP-001");
    check(aliceAfter.has_value() && aliceAfter->embeddingCount == 0, "Alice profile preserved with 0 embeddings");
    check(attMgr.getUserHistory("EMP-001").size() == 1, "Alice attendance history preserved after biometric wipe");

    DatabaseManager badDb;
    check(!badDb.open(std::string("?:<>|*/invalid/db.sqlite")), "Handle invalid database path gracefully");

    // Cleanup temp folder
    db.close();
    fs::remove_all(tempDir, ec);

    std::cout << "\n========================================================\n";
    std::cout << "  Results: " << g_passed << " passed, " << g_failed << " failed\n";
    std::cout << "========================================================\n";
    return g_failed == 0 ? 0 : 1;
}
