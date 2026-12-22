#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

namespace fas {

struct AdminUser {
    int64_t adminId = 0;
    std::string username;
    std::string createdAt;
};

struct UserRecord {
    std::string userId;
    std::string fullName;
    std::string department;
    std::string email;
    std::string phone;
    bool consentGiven = false;
    std::string consentAt;
    std::string registeredAt;
    int embeddingCount = 0;
};

struct UserFilter {
    std::string searchText;
    std::string department;
};

struct EmbeddingRecord {
    int64_t embeddingId = 0;
    std::string userId;
    std::vector<float> values; // 128-dim L2-normalized SFace embedding
    double qualityScore = 0.0;
    std::string modelVersion = "sface_2021dec";
    std::string createdAt;
};

struct DetectedFace {
    cv::Rect2f box;
    std::array<cv::Point2f, 5> landmarks; // right eye, left eye, nose tip, right mouth, left mouth
    cv::Mat rawDetectionRow;              // 1x15 CV_32F row expected by FaceRecognizerSF::alignCrop
    float confidence = 0.0f;
};

struct QualityMetrics {
    double brightness = 0.0;       // Mean grayscale intensity [0..255]
    double sharpness = 0.0;        // Laplacian variance
    double faceSizeRatio = 0.0;    // Face min dim relative to frame min dim
    double score = 0.0;            // Composite quality [0..1]
    bool acceptable = false;
    std::string feedback;          // User-facing hint
};

struct LivenessResult {
    bool isLive = true;
    double score = 1.0;            // Heuristic score [0..1]
    std::string reason = "OK";
};

struct MatchResult {
    bool matched = false;
    std::string userId;
    std::string fullName;
    std::string department;
    float similarity = 0.0f;       // Cosine similarity [-1..1]
    std::string statusMessage;
};

enum class AttendanceMarkOutcome {
    Marked,
    AlreadyMarked,
    UserNotFound,
    DatabaseError
};

struct AttendanceMarkResult {
    AttendanceMarkOutcome outcome = AttendanceMarkOutcome::DatabaseError;
    int64_t attendanceId = 0;
    std::string userId;
    std::string fullName;
    std::string date;
    std::string checkInTime;
    std::string status;            // "Present" or "Late"
    std::string message;
};

struct AttendanceRecord {
    int64_t attendanceId = 0;
    std::string userId;
    std::string fullName;
    std::string department;
    std::string attendanceDate;    // YYYY-MM-DD
    std::string checkInTime;       // HH:MM:SS
    std::string status;            // Present / Late / Excused
    double similarityScore = 0.0;
};

struct AttendanceFilter {
    std::string searchText;
    std::string startDate;         // YYYY-MM-DD (optional)
    std::string endDate;           // YYYY-MM-DD (optional)
    std::string department;        // optional
    std::string status;            // optional
    std::string userId;            // optional exact match
};

struct DailyStat {
    std::string date;              // YYYY-MM-DD
    int presentCount = 0;
    int lateCount = 0;
    int totalRegistered = 0;
};

struct DepartmentStat {
    std::string department;
    int totalUsers = 0;
    int presentToday = 0;
};

struct DashboardStats {
    int totalUsers = 0;
    int presentToday = 0;
    int lateToday = 0;
    int absentToday = 0;
    double attendancePercentage = 0.0;
    std::vector<AttendanceRecord> recentActivity;
    std::vector<DailyStat> last7Days;
    std::vector<DailyStat> last30Days;
    std::vector<DepartmentStat> departmentBreakdown;
};

struct AppSettings {
    double recognitionThreshold = 0.363; // Official SFace cosine threshold recommendation
    double detectionScoreThreshold = 0.70;
    double nmsThreshold = 0.30;
    int cameraIndex = 0;
    int autoAttendanceCooldownSec = 8;
    std::string lateCutoffTime = "09:15:00"; // HH:MM:SS
    bool livenessCheckEnabled = true;
    double livenessMinSharpness = 45.0;
    std::string theme = "dark";              // "dark" or "light"
    std::string yunetModelPath = "models/yunet.onnx";
    std::string sfaceModelPath = "models/sface.onnx";
};

struct OperationResult {
    bool ok = false;
    std::string message;
};

} // namespace fas
