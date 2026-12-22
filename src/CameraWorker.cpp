#include "CameraWorker.h"
#include "Logger.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

#include <opencv2/imgproc.hpp>

namespace fas {

CameraWorker::CameraWorker(FaceDetector& detector,
                           FaceRecognizer& recognizer,
                           AttendanceManager& attendanceManager,
                           QObject* parent)
    : QObject(parent),
      m_detector(detector),
      m_recognizer(recognizer),
      m_attendanceManager(attendanceManager) {}

CameraWorker::~CameraWorker() {
    stopStream();
}

void CameraWorker::setSettings(const AppSettings& settings) {
    std::lock_guard<std::mutex> lock(m_settingsMutex);
    m_settings = settings;
    m_cameraIndex = settings.cameraIndex;
}

void CameraWorker::updateCameraIndex(int cameraIndex) {
    {
        std::lock_guard<std::mutex> lock(m_settingsMutex);
        m_settings.cameraIndex = cameraIndex;
    }
    if (m_cameraIndex != cameraIndex && m_mode != CameraMode::Idle) {
        m_cameraIndex = cameraIndex;
        closeCamera();
        openCamera(m_cameraIndex);
    } else {
        m_cameraIndex = cameraIndex;
    }
}

void CameraWorker::updateRecognitionThreshold(double threshold) {
    std::lock_guard<std::mutex> lock(m_settingsMutex);
    m_settings.recognitionThreshold = threshold;
    m_recognizer.setThreshold(threshold);
}

void CameraWorker::updateLivenessEnabled(bool enabled, double minSharpness) {
    std::lock_guard<std::mutex> lock(m_settingsMutex);
    m_settings.livenessCheckEnabled = enabled;
    m_settings.livenessMinSharpness = minSharpness;
}

void CameraWorker::updateLateCutoff(const QString& cutoffTime) {
    std::lock_guard<std::mutex> lock(m_settingsMutex);
    m_settings.lateCutoffTime = cutoffTime.toStdString();
}

bool CameraWorker::openCamera(int cameraIndex) {
    closeCamera();

#ifdef _WIN32
    m_capture.open(cameraIndex, cv::CAP_DSHOW);
    if (!m_capture.isOpened()) {
        m_capture.open(cameraIndex, cv::CAP_ANY);
    }
#else
    m_capture.open(cameraIndex);
#endif

    if (!m_capture.isOpened()) {
        m_cameraOpen = false;
        emit cameraStatusChanged(false, QString("Unable to open camera #%1. Connect a webcam or try another camera index.").arg(cameraIndex));
        return false;
    }

    m_capture.set(cv::CAP_PROP_FRAME_WIDTH, 640);
    m_capture.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
    m_capture.set(cv::CAP_PROP_BUFFERSIZE, 1);

    m_cameraOpen = true;
    m_consecutiveReadFailures = 0;
    m_livenessHistory.reset();
    emit cameraStatusChanged(true, QString("Camera #%1 connected").arg(cameraIndex));
    Logger::info("CameraWorker", "Opened webcam index " + std::to_string(cameraIndex));
    return true;
}

void CameraWorker::closeCamera() {
    if (m_capture.isOpened()) {
        m_capture.release();
    }
    m_cameraOpen = false;
}

void CameraWorker::startStream(int cameraIndex, CameraMode mode) {
    if (!m_timer) {
        m_timer = new QTimer(this);
        m_timer->setTimerType(Qt::PreciseTimer);
        connect(m_timer, &QTimer::timeout, this, &CameraWorker::processNextFrame);
    }

    m_mode = mode;
    m_captureRequested.store(false);
    m_livenessHistory.reset();
    m_frameCounter = 0;
    m_currentFps = 0.0;
    m_fpsStartTime = std::chrono::steady_clock::now();

    if (!m_cameraOpen || m_cameraIndex != cameraIndex) {
        m_cameraIndex = cameraIndex;
        openCamera(cameraIndex);
    } else {
        emit cameraStatusChanged(true, QString("Camera #%1 active").arg(cameraIndex));
    }

    m_timer->start(33); // ~30 FPS target polling
}

void CameraWorker::stopStream() {
    if (m_timer && m_timer->isActive()) {
        m_timer->stop();
    }
    m_mode = CameraMode::Idle;
    m_captureRequested.store(false);
    closeCamera();
    emit cameraStatusChanged(false, "Camera stopped");
}

void CameraWorker::requestSampleCapture() {
    m_captureRequested.store(true);
}

QImage CameraWorker::matBgrToQImage(const cv::Mat& mat) {
    if (mat.empty()) return {};
    cv::Mat rgb;
    cv::cvtColor(mat, rgb, cv::COLOR_BGR2RGB);
    return QImage(rgb.data, rgb.cols, rgb.rows, static_cast<int>(rgb.step), QImage::Format_RGB888).copy();
}

void CameraWorker::processNextFrame() {
    if (m_mode == CameraMode::Idle) {
        return;
    }

    auto now = std::chrono::steady_clock::now();

    // Auto-reconnect if camera is disconnected
    if (!m_cameraOpen) {
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - m_lastReconnectAttempt).count();
        if (elapsed >= 3) {
            m_lastReconnectAttempt = now;
            openCamera(m_cameraIndex);
        }
        return;
    }

    cv::Mat frame;
    if (!m_capture.read(frame) || frame.empty()) {
        ++m_consecutiveReadFailures;
        if (m_consecutiveReadFailures >= 15) {
            Logger::warning("CameraWorker", "Webcam disconnected or stopped returning frames. Attempting reconnect...");
            closeCamera();
            m_lastReconnectAttempt = now;
            emit cameraStatusChanged(false, QString("Camera #%1 disconnected. Reconnecting...").arg(m_cameraIndex));
        }
        return;
    }
    m_consecutiveReadFailures = 0;

    // Mirror horizontally for natural webcam experience
    cv::flip(frame, frame, 1);

    AppSettings settings;
    {
        std::lock_guard<std::mutex> lock(m_settingsMutex);
        settings = m_settings;
    }

    auto startProc = std::chrono::steady_clock::now();
    auto faces = m_detector.detect(frame);
    cv::Mat annotated = frame.clone();

    QString summary;

    if (m_mode == CameraMode::Registration) {
        bool wantCapture = m_captureRequested.exchange(false);

        if (faces.empty()) {
            emit registrationQualityUpdate(0.0, false, "No face detected — position your face in the frame", 0);
            if (wantCapture) {
                emit captureRejected("No face detected. Please face the camera clearly.");
            }
            summary = "Waiting for face...";
        } else if (faces.size() > 1) {
            for (const auto& f : faces) {
                cv::rectangle(annotated, f.box, cv::Scalar(0, 140, 255), 2);
            }
            emit registrationQualityUpdate(0.0, false, "Multiple faces detected — only one person should be in frame",
                                           static_cast<int>(faces.size()));
            if (wantCapture) {
                emit captureRejected("Multiple faces detected. Ensure only the registering user is visible.");
            }
            summary = "Multiple faces detected";
        } else {
            const auto& face = faces.front();
            QualityMetrics q = FaceDetector::assessQuality(frame, face);
            cv::Scalar color = q.acceptable ? cv::Scalar(76, 200, 110) : cv::Scalar(0, 165, 255);
            cv::rectangle(annotated, face.box, color, 2);

            // Draw facial landmarks
            for (const auto& pt : face.landmarks) {
                cv::circle(annotated, pt, 2, cv::Scalar(255, 220, 80), -1);
            }

            std::string qLabel = q.feedback + " (" + std::to_string(static_cast<int>(q.score * 100.0)) + "%)";
            int textY = std::max(22, static_cast<int>(face.box.y) - 10);
            cv::putText(annotated, qLabel, cv::Point(static_cast<int>(face.box.x), textY),
                        cv::FONT_HERSHEY_SIMPLEX, 0.58, color, 2, cv::LINE_AA);

            emit registrationQualityUpdate(q.score, q.acceptable, QString::fromStdString(q.feedback), 1);
            summary = QString::fromStdString(q.feedback);

            if (wantCapture) {
                if (!q.acceptable) {
                    QString reason = QString("Sample rejected: %1").arg(QString::fromStdString(q.feedback));
                    Logger::warning("CameraWorker", reason.toStdString());
                    emit captureRejected(reason);
                } else if (!m_recognizer.isLoaded()) {
                    const QString reason = "SFace recognition model is not loaded. Verify models/sface.onnx.";
                    Logger::error("CameraWorker", reason.toStdString());
                    emit captureRejected(reason);
                } else {
                    auto emb = m_recognizer.extractEmbedding(frame, face);
                    if (emb.size() != FaceRecognizer::kEmbeddingDim) {
                        const QString reason = QString("Could not extract valid 128-dim SFace embedding (got %1). Ensure SFace model is loaded.")
                                                   .arg(emb.size());
                        Logger::error("CameraWorker", reason.toStdString());
                        emit captureRejected(reason);
                    } else {
                        cv::Rect roi(
                            static_cast<int>(std::floor(face.box.x)),
                            static_cast<int>(std::floor(face.box.y)),
                            static_cast<int>(std::ceil(face.box.width)),
                            static_cast<int>(std::ceil(face.box.height))
                        );
                        roi &= cv::Rect(0, 0, frame.cols, frame.rows);
                        cv::Mat thumbMat;
                        cv::resize(frame(roi), thumbMat, cv::Size(112, 112));

                        QVector<float> qEmb;
                        qEmb.reserve(static_cast<int>(emb.size()));
                        for (float v : emb) qEmb.push_back(v);

                        Logger::info("CameraWorker",
                                     "Captured valid face sample (dim=" + std::to_string(emb.size()) +
                                     ", quality=" + std::to_string(static_cast<int>(q.score * 100.0)) + "%)");
                        emit sampleCaptured(matBgrToQImage(thumbMat), qEmb, q.score,
                                            QString::fromStdString(q.feedback));
                    }
                }
            }
        }
    } else if (m_mode == CameraMode::Recognition) {
        if (faces.empty()) {
            m_livenessHistory.reset();
            summary = "Scanning — no face in frame";
        } else {
            int recognizedCount = 0;
            for (size_t i = 0; i < faces.size(); ++i) {
                const auto& face = faces[i];

                // Basic passive liveness check runs on the primary (largest) face to avoid cross-face noise
                LivenessResult live;
                if (settings.livenessCheckEnabled && i == 0) {
                    live = FaceDetector::assessLiveness(frame, face, m_livenessHistory,
                                                        settings.livenessMinSharpness);
                }

                MatchResult match = m_recognizer.recognizeFace(frame, face);

                cv::Scalar boxColor;
                std::string labelTop;
                std::string labelBottom;

                if (settings.livenessCheckEnabled && i == 0 && !live.isLive) {
                    boxColor = cv::Scalar(0, 140, 255); // Orange warning
                    labelTop = "Liveness Check Pending";
                    labelBottom = live.reason;
                } else if (match.matched) {
                    ++recognizedCount;
                    std::ostringstream scoreOss;
                    scoreOss << std::fixed << std::setprecision(1) << (match.similarity * 100.0f) << "%";

                    // Check cooldown so we mark atomically once and show status smoothly
                    bool onCooldown = false;
                    auto it = m_lastAttendanceAttempt.find(match.userId);
                    if (it != m_lastAttendanceAttempt.end()) {
                        auto sec = std::chrono::duration_cast<std::chrono::seconds>(now - it->second).count();
                        onCooldown = (sec < settings.autoAttendanceCooldownSec);
                    }

                    AttendanceMarkResult markRes;
                    if (!onCooldown) {
                        markRes = m_attendanceManager.markAttendance(
                            match.userId,
                            static_cast<double>(match.similarity),
                            settings.lateCutoffTime
                        );
                        m_lastAttendanceAttempt[match.userId] = now;
                        m_recentMarkCache[match.userId] = markRes;

                        bool isDup = (markRes.outcome == AttendanceMarkOutcome::AlreadyMarked);
                        emit attendanceEvent(
                            QString::fromStdString(match.userId),
                            QString::fromStdString(match.fullName),
                            QString::fromStdString(markRes.status),
                            QString::fromStdString(markRes.checkInTime),
                            QString::fromStdString(markRes.message),
                            isDup,
                            match.similarity
                        );
                    } else if (m_recentMarkCache.count(match.userId)) {
                        markRes = m_recentMarkCache[match.userId];
                    }

                    if (markRes.outcome == AttendanceMarkOutcome::AlreadyMarked) {
                        boxColor = cv::Scalar(235, 175, 55); // Blue-cyan for already marked
                        labelBottom = "Attendance Already Marked";
                    } else {
                        boxColor = cv::Scalar(80, 210, 120); // Emerald green for marked
                        labelBottom = (markRes.status == "Late") ? "Marked: LATE" : "Marked: PRESENT";
                    }
                    labelTop = match.fullName + " [" + match.userId + "] " + scoreOss.str();
                } else {
                    boxColor = cv::Scalar(75, 80, 235); // Red for unknown
                    std::ostringstream scoreOss;
                    scoreOss << "sim " << std::fixed << std::setprecision(2) << std::max(0.0f, match.similarity);
                    labelTop = "Unknown Person";
                    labelBottom = scoreOss.str();
                }

                // Draw crisp bounding box with subtle corner accents
                cv::rectangle(annotated, face.box, boxColor, 2);

                int x = static_cast<int>(face.box.x);
                int y = static_cast<int>(face.box.y);
                int bottomY = static_cast<int>(face.box.y + face.box.height);

                // Label pill background (top)
                int baseline = 0;
                cv::Size topSize = cv::getTextSize(labelTop, cv::FONT_HERSHEY_SIMPLEX, 0.55, 1, &baseline);
                int pillTop = std::max(0, y - topSize.height - 12);
                cv::rectangle(annotated,
                              cv::Rect(x, pillTop, std::min(annotated.cols - x, topSize.width + 12), topSize.height + 10),
                              boxColor, cv::FILLED);
                cv::putText(annotated, labelTop, cv::Point(x + 6, pillTop + topSize.height + 4),
                            cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(20, 20, 20), 1, cv::LINE_AA);

                // Status pill background (bottom)
                cv::Size botSize = cv::getTextSize(labelBottom, cv::FONT_HERSHEY_SIMPLEX, 0.48, 1, &baseline);
                int pillBot = std::min(annotated.rows - botSize.height - 10, bottomY + 4);
                cv::rectangle(annotated,
                              cv::Rect(x, pillBot, std::min(annotated.cols - x, botSize.width + 12), botSize.height + 8),
                              cv::Scalar(24, 28, 36), cv::FILLED);
                cv::putText(annotated, labelBottom, cv::Point(x + 6, pillBot + botSize.height + 3),
                            cv::FONT_HERSHEY_SIMPLEX, 0.48, boxColor, 1, cv::LINE_AA);
            }

            summary = QString("Detected %1 face(s) | %2 recognized")
                          .arg(faces.size())
                          .arg(recognizedCount);
        }
    }

    auto endProc = std::chrono::steady_clock::now();
    double latencyMs = std::chrono::duration<double, std::milli>(endProc - startProc).count();

    ++m_frameCounter;
    double fpsElapsed = std::chrono::duration<double>(endProc - m_fpsStartTime).count();
    if (fpsElapsed >= 0.75) {
        m_currentFps = static_cast<double>(m_frameCounter) / fpsElapsed;
        m_frameCounter = 0;
        m_fpsStartTime = endProc;
    }

    emit frameReady(matBgrToQImage(annotated), static_cast<int>(faces.size()),
                    summary, m_currentFps, latencyMs);
}

} // namespace fas
