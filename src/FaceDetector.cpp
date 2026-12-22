#include "FaceDetector.h"
#include "Logger.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include <opencv2/imgproc.hpp>

namespace fas {

std::string FaceDetector::resolveModelPath(const std::string& configuredPath,
                                           const std::string& fallbackFileName) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (!configuredPath.empty()) {
        candidates.emplace_back(configuredPath);
    }
    candidates.emplace_back("models/" + fallbackFileName);
    candidates.emplace_back("../models/" + fallbackFileName);
    candidates.emplace_back("../../models/" + fallbackFileName);

    fs::path cfg(configuredPath);
    if (!cfg.filename().empty()) {
        candidates.emplace_back("models" / cfg.filename());
        candidates.emplace_back(".." / fs::path("models") / cfg.filename());
    }

    for (const auto& c : candidates) {
        std::error_code ec;
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec) && fs::file_size(c, ec) > 1024) {
            return c.string();
        }
    }
    return configuredPath;
}

bool FaceDetector::loadModel(const std::string& modelPath,
                             float scoreThreshold,
                             float nmsThreshold,
                             int topK) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_detector.release();
    m_lastError.clear();

    std::string resolved = resolveModelPath(modelPath, "face_detection_yunet_2023mar.onnx");
    if (!std::filesystem::exists(resolved)) {
        m_lastError = "YuNet model file not found: " + resolved;
        Logger::error("FaceDetector", m_lastError);
        return false;
    }

    try {
        m_scoreThreshold = scoreThreshold;
        m_nmsThreshold = nmsThreshold;
        m_currentInputSize = cv::Size(320, 320);
        m_detector = cv::FaceDetectorYN::create(
            resolved,
            "",
            m_currentInputSize,
            scoreThreshold,
            nmsThreshold,
            topK,
            cv::dnn::DNN_BACKEND_OPENCV,
            cv::dnn::DNN_TARGET_CPU
        );
        if (!m_detector) {
            m_lastError = "OpenCV failed to create FaceDetectorYN instance.";
            Logger::error("FaceDetector", m_lastError);
            return false;
        }
    } catch (const cv::Exception& ex) {
        m_lastError = std::string("OpenCV exception loading YuNet: ") + ex.what();
        Logger::error("FaceDetector", m_lastError);
        m_detector.release();
        return false;
    }

    Logger::info("FaceDetector", "Loaded YuNet model from: " + resolved);
    return true;
}

bool FaceDetector::isLoaded() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_detector.empty();
}

void FaceDetector::setScoreThreshold(float scoreThreshold) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_scoreThreshold = std::clamp(scoreThreshold, 0.1f, 0.99f);
    if (m_detector) {
        m_detector->setScoreThreshold(m_scoreThreshold);
    }
}

void FaceDetector::setNmsThreshold(float nmsThreshold) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_nmsThreshold = std::clamp(nmsThreshold, 0.05f, 0.95f);
    if (m_detector) {
        m_detector->setNMSThreshold(m_nmsThreshold);
    }
}

std::vector<DetectedFace> FaceDetector::detect(const cv::Mat& frameBgr) {
    std::vector<DetectedFace> results;
    if (frameBgr.empty()) {
        return results;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_detector) {
        return results;
    }

    cv::Mat input = frameBgr;
    if (input.channels() == 1) {
        cv::cvtColor(frameBgr, input, cv::COLOR_GRAY2BGR);
    } else if (input.channels() == 4) {
        cv::cvtColor(frameBgr, input, cv::COLOR_BGRA2BGR);
    }

    try {
        if (input.size() != m_currentInputSize) {
            m_detector->setInputSize(input.size());
            m_currentInputSize = input.size();
        }

        cv::Mat rawFaces;
        m_detector->detect(input, rawFaces);
        if (rawFaces.empty() || rawFaces.cols < 15) {
            return results;
        }

        results.reserve(static_cast<size_t>(rawFaces.rows));
        for (int i = 0; i < rawFaces.rows; ++i) {
            DetectedFace face;
            const float* row = rawFaces.ptr<float>(i);

            // Clamp bounding box inside frame boundaries
            float x = std::max(0.0f, row[0]);
            float y = std::max(0.0f, row[1]);
            float w = std::min(row[2], static_cast<float>(input.cols) - x);
            float h = std::min(row[3], static_cast<float>(input.rows) - y);
            if (w < 12.0f || h < 12.0f) {
                continue;
            }

            face.box = cv::Rect2f(x, y, w, h);
            face.landmarks[0] = cv::Point2f(row[4], row[5]);   // right eye
            face.landmarks[1] = cv::Point2f(row[6], row[7]);   // left eye
            face.landmarks[2] = cv::Point2f(row[8], row[9]);   // nose tip
            face.landmarks[3] = cv::Point2f(row[10], row[11]); // right mouth
            face.landmarks[4] = cv::Point2f(row[12], row[13]); // left mouth
            face.confidence = row[14];
            face.rawDetectionRow = rawFaces.row(i).clone();
            results.push_back(std::move(face));
        }

        // Sort largest/most prominent faces first
        std::sort(results.begin(), results.end(), [](const DetectedFace& a, const DetectedFace& b) {
            return a.box.area() > b.box.area();
        });
    } catch (const cv::Exception& ex) {
        Logger::error("FaceDetector", std::string("Detection error: ") + ex.what());
    }

    return results;
}

QualityMetrics FaceDetector::assessQuality(const cv::Mat& frameBgr, const DetectedFace& face) {
    QualityMetrics q;
    if (frameBgr.empty()) {
        q.feedback = "Empty camera frame";
        return q;
    }

    cv::Rect roi(
        static_cast<int>(std::floor(face.box.x)),
        static_cast<int>(std::floor(face.box.y)),
        static_cast<int>(std::ceil(face.box.width)),
        static_cast<int>(std::ceil(face.box.height))
    );
    roi &= cv::Rect(0, 0, frameBgr.cols, frameBgr.rows);
    if (roi.width < 20 || roi.height < 20) {
        q.feedback = "Face too small — move closer";
        return q;
    }

    cv::Mat faceCrop = frameBgr(roi);
    cv::Mat gray;
    if (faceCrop.channels() == 3) {
        cv::cvtColor(faceCrop, gray, cv::COLOR_BGR2GRAY);
    } else if (faceCrop.channels() == 4) {
        cv::cvtColor(faceCrop, gray, cv::COLOR_BGRA2GRAY);
    } else {
        gray = faceCrop;
    }

    // Brightness
    cv::Scalar meanVal = cv::mean(gray);
    q.brightness = meanVal[0];

    // Sharpness via Laplacian variance
    cv::Mat lap;
    cv::Laplacian(gray, lap, CV_64F);
    cv::Scalar mu, sigma;
    cv::meanStdDev(lap, mu, sigma);
    q.sharpness = sigma[0] * sigma[0];

    // Relative face size
    double frameMin = static_cast<double>(std::min(frameBgr.cols, frameBgr.rows));
    double faceMin = static_cast<double>(std::min(roi.width, roi.height));
    q.faceSizeRatio = (frameMin > 0.0) ? (faceMin / frameMin) : 0.0;

    // Score components [0..1]
    double brightnessScore = 1.0 - std::min(1.0, std::abs(q.brightness - 128.0) / 110.0);
    double sharpnessScore = std::min(1.0, q.sharpness / 180.0);
    double sizeScore = std::min(1.0, q.faceSizeRatio / 0.25);

    q.score = 0.35 * brightnessScore + 0.40 * sharpnessScore + 0.25 * sizeScore;

    if (q.faceSizeRatio < 0.14) {
        q.acceptable = false;
        q.feedback = "Move closer to the camera";
    } else if (q.brightness < 55.0) {
        q.acceptable = false;
        q.feedback = "Too dark — improve lighting";
    } else if (q.brightness > 220.0) {
        q.acceptable = false;
        q.feedback = "Overexposed — reduce direct glare";
    } else if (q.sharpness < 45.0) {
        q.acceptable = false;
        q.feedback = "Blurry — hold steady";
    } else {
        q.acceptable = true;
        q.feedback = (q.score >= 0.72) ? "Excellent quality" : "Good quality";
    }

    return q;
}

LivenessResult FaceDetector::assessLiveness(const cv::Mat& frameBgr,
                                            const DetectedFace& face,
                                            LivenessHistory& history,
                                            double minSharpness) {
    LivenessResult res;
    if (frameBgr.empty()) {
        res.isLive = false;
        res.score = 0.0;
        res.reason = "No frame";
        return res;
    }

    cv::Rect roi(
        static_cast<int>(std::floor(face.box.x)),
        static_cast<int>(std::floor(face.box.y)),
        static_cast<int>(std::ceil(face.box.width)),
        static_cast<int>(std::ceil(face.box.height))
    );
    roi &= cv::Rect(0, 0, frameBgr.cols, frameBgr.rows);
    if (roi.width < 24 || roi.height < 24) {
        res.isLive = false;
        res.score = 0.1;
        res.reason = "Face too far";
        return res;
    }

    cv::Mat crop = frameBgr(roi);
    cv::Mat gray;
    cv::cvtColor(crop, gray, cv::COLOR_BGR2GRAY);

    // 1. Texture / blur analysis (printed photos or low-res screens tend to lose high-frequency detail)
    cv::Mat lap;
    cv::Laplacian(gray, lap, CV_64F);
    cv::Scalar mu, sigma;
    cv::meanStdDev(lap, mu, sigma);
    double sharpness = sigma[0] * sigma[0];

    // 2. Specular glare / blown-out screen reflection ratio
    cv::Mat hsv;
    cv::cvtColor(crop, hsv, cv::COLOR_BGR2HSV);
    std::vector<cv::Mat> hsvChannels;
    cv::split(hsv, hsvChannels);
    cv::Mat glareMask;
    cv::threshold(hsvChannels[2], glareMask, 248, 255, cv::THRESH_BINARY);
    double glareRatio = static_cast<double>(cv::countNonZero(glareMask)) /
                        static_cast<double>(glareMask.rows * glareMask.cols);

    // 3. Landmark micro-motion across recent frames
    cv::Point2f rightEye = face.landmarks[0];
    cv::Point2f leftEye = face.landmarks[1];
    cv::Point2f nose = face.landmarks[2];
    float eyeDist = std::max(1.0f, static_cast<float>(cv::norm(leftEye - rightEye)));
    float eyeNoseRatio = std::abs(nose.y - 0.5f * (rightEye.y + leftEye.y)) / eyeDist;

    history.nosePositions.push_back(nose);
    history.eyeNoseRatios.push_back(eyeNoseRatio);
    while (history.nosePositions.size() > 15) history.nosePositions.pop_front();
    while (history.eyeNoseRatios.size() > 15) history.eyeNoseRatios.pop_front();

    double motionScore = 0.7; // Neutral before enough frames accumulate
    if (history.nosePositions.size() >= 8) {
        double maxDisp = 0.0;
        const cv::Point2f ref = history.nosePositions.front();
        for (const auto& p : history.nosePositions) {
            maxDisp = std::max(maxDisp, cv::norm(p - ref) / static_cast<double>(eyeDist));
        }
        double minRatio = *std::min_element(history.eyeNoseRatios.begin(), history.eyeNoseRatios.end());
        double maxRatio = *std::max_element(history.eyeNoseRatios.begin(), history.eyeNoseRatios.end());
        double ratioSpread = static_cast<double>(maxRatio - minRatio);

        if (maxDisp < 0.004 && ratioSpread < 0.004) {
            ++history.staticFrames;
            motionScore = 0.25;
        } else {
            history.staticFrames = 0;
            motionScore = std::min(1.0, 0.55 + (maxDisp * 12.0));
        }
    }

    double textureScore = std::min(1.0, sharpness / std::max(1.0, minSharpness * 2.5));
    double glareScore = (glareRatio < 0.18) ? 1.0 : std::max(0.0, 1.0 - (glareRatio - 0.18) * 4.0);

    res.score = std::clamp(0.45 * textureScore + 0.25 * glareScore + 0.30 * motionScore, 0.0, 1.0);

    if (sharpness < minSharpness * 0.55) {
        res.isLive = false;
        res.reason = "Low texture sharpness (possible blur or spoof)";
    } else if (glareRatio > 0.28) {
        res.isLive = false;
        res.reason = "Excessive screen glare detected";
    } else if (history.staticFrames >= 12) {
        res.isLive = false;
        res.reason = "No natural motion detected — blink or move slightly";
    } else {
        res.isLive = res.score >= 0.42;
        res.reason = res.isLive ? "Live check passed" : "Liveness score low";
    }
    return res;
}

} // namespace fas
