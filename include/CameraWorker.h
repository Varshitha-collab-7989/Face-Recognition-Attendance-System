#pragma once

#include "AttendanceManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "Types.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <QImage>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QTimer>

#include <opencv2/videoio.hpp>

namespace fas {

enum class CameraMode {
    Idle,
    Recognition,
    Registration
};

struct FaceOverlayInfo {
    QString userId;
    QString fullName;
    QString status;
    float similarity = 0.0f;
    bool matched = false;
    bool live = true;
};

struct CapturedSample {
    std::vector<float> embedding;
    QImage thumbnail;
    double qualityScore = 0.0;
    QString feedback;
};

class CameraWorker : public QObject {
    Q_OBJECT

public:
    CameraWorker(FaceDetector& detector,
                 FaceRecognizer& recognizer,
                 AttendanceManager& attendanceManager,
                 QObject* parent = nullptr);
    ~CameraWorker() override;

    void setSettings(const AppSettings& settings);

public slots:
    void startStream(int cameraIndex, CameraMode mode);
    void stopStream();
    void requestSampleCapture();
    void updateCameraIndex(int cameraIndex);
    void updateRecognitionThreshold(double threshold);
    void updateLivenessEnabled(bool enabled, double minSharpness);
    void updateLateCutoff(const QString& cutoffTime);

signals:
    void frameReady(const QImage& frame,
                    int detectedFaceCount,
                    const QString& statusSummary,
                    double fps,
                    double latencyMs);
    void cameraStatusChanged(bool connected, const QString& message);
    void attendanceEvent(const QString& userId,
                         const QString& fullName,
                         const QString& status,
                         const QString& timeStr,
                         const QString& message,
                         bool isDuplicate,
                         float similarity);
    void sampleCaptured(const QImage& thumbnail,
                        const QVector<float>& embedding,
                        double qualityScore,
                        const QString& feedback);
    void captureRejected(const QString& reason);
    void registrationQualityUpdate(double qualityScore,
                                   bool acceptable,
                                   const QString& feedback,
                                   int faceCount);

private slots:
    void processNextFrame();

private:
    bool openCamera(int cameraIndex);
    void closeCamera();
    static QImage matBgrToQImage(const cv::Mat& mat);

    FaceDetector& m_detector;
    FaceRecognizer& m_recognizer;
    AttendanceManager& m_attendanceManager;

    QTimer* m_timer = nullptr;
    cv::VideoCapture m_capture;
    int m_cameraIndex = 0;
    CameraMode m_mode = CameraMode::Idle;
    bool m_cameraOpen = false;
    int m_consecutiveReadFailures = 0;
    std::chrono::steady_clock::time_point m_lastReconnectAttempt{};

    std::mutex m_settingsMutex;
    AppSettings m_settings;

    std::atomic<bool> m_captureRequested{false};
    LivenessHistory m_livenessHistory;

    // Cooldown map so we don't spam attendance queries every frame for the same person
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> m_lastAttendanceAttempt;
    std::unordered_map<std::string, AttendanceMarkResult> m_recentMarkCache;

    // FPS measurement
    int m_frameCounter = 0;
    double m_currentFps = 0.0;
    std::chrono::steady_clock::time_point m_fpsStartTime{};
};

} // namespace fas

Q_DECLARE_METATYPE(fas::CameraMode)
