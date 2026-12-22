#pragma once

#include "Types.h"

#include <array>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/objdetect.hpp>

namespace fas {

// Tracks recent landmark geometry across frames for a simple passive liveness heuristic.
// NOTE: Passive RGB liveness is a basic anti-spoofing deterrent (e.g., against static prints)
// and CANNOT guarantee protection against high-resolution video replay or 3D masks.
struct LivenessHistory {
    std::deque<cv::Point2f> nosePositions;
    std::deque<float> eyeNoseRatios;
    int staticFrames = 0;

    void reset() {
        nosePositions.clear();
        eyeNoseRatios.clear();
        staticFrames = 0;
    }
};

class FaceDetector {
public:
    FaceDetector() = default;

    // Loads official OpenCV Zoo YuNet ONNX model.
    // Returns true on success; populates lastError() on failure.
    bool loadModel(const std::string& modelPath,
                   float scoreThreshold = 0.70f,
                   float nmsThreshold = 0.30f,
                   int topK = 5000);

    bool isLoaded() const;
    std::string lastError() const { return m_lastError; }

    void setScoreThreshold(float scoreThreshold);
    void setNmsThreshold(float nmsThreshold);

    // Detects all faces in a BGR image frame. Thread-safe.
    std::vector<DetectedFace> detect(const cv::Mat& frameBgr);

    // Evaluates lighting, blur/sharpness, face size, and frontal orientation for enrollment quality.
    static QualityMetrics assessQuality(const cv::Mat& frameBgr, const DetectedFace& face);

    // Evaluates basic passive liveness heuristics (texture sharpness, glare/moiré, micro-motion).
    static LivenessResult assessLiveness(const cv::Mat& frameBgr,
                                         const DetectedFace& face,
                                         LivenessHistory& history,
                                         double minSharpness = 45.0);

    // Resolves model path checking candidate fallback names (e.g., yunet.onnx or face_detection_yunet_2023mar.onnx).
    static std::string resolveModelPath(const std::string& configuredPath,
                                        const std::string& fallbackFileName);

private:
    mutable std::mutex m_mutex;
    cv::Ptr<cv::FaceDetectorYN> m_detector;
    cv::Size m_currentInputSize{0, 0};
    float m_scoreThreshold = 0.70f;
    float m_nmsThreshold = 0.30f;
    std::string m_lastError;
};

} // namespace fas
