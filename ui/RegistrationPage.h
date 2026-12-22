#pragma once

#include "FaceRecognizer.h"
#include "UserManager.h"

#include <QCheckBox>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVector>
#include <QWidget>

#include <vector>

namespace fas {

class RegistrationPage : public QWidget {
    Q_OBJECT

public:
    RegistrationPage(UserManager& userManager,
                     FaceRecognizer& recognizer,
                     QWidget* parent = nullptr);

    void prepareForReRegistration(const UserRecord& user);
    void resetForm();
    void stopCameraIfActive();
    void setCameraIndex(int index) { m_cameraIndex = index; }

    // Controls modal QMessageBox display (always true in production; can be disabled in automated UI tests).
    void setInteractiveDialogs(bool enabled) { m_interactiveDialogs = enabled; }
    QString lastMessageTitle() const { return m_lastMessageTitle; }
    QString lastMessageText() const { return m_lastMessageText; }
    int capturedSampleCount() const { return static_cast<int>(m_capturedEmbeddings.size()); }

public slots:
    void onFrameReady(const QImage& frame,
                      int detectedFaceCount,
                      const QString& statusSummary,
                      double fps,
                      double latencyMs);
    void onCameraStatusChanged(bool connected, const QString& message);
    void onRegistrationQualityUpdate(double qualityScore,
                                     bool acceptable,
                                     const QString& feedback,
                                     int faceCount);
    void onSampleCaptured(const QImage& thumbnail,
                          const QVector<float>& embedding,
                          double qualityScore,
                          const QString& feedback);
    void onCaptureRejected(const QString& reason);

signals:
    void startCaptureCameraRequested(int cameraIndex);
    void stopCameraRequested();
    void captureSampleRequested();
    void userRegisteredOrUpdated(const QString& userId);

private slots:
    void toggleCamera();
    void saveUser();
    void clearSamples();

private:
    void updateThumbnailStrip();
    void updateSaveButtonState();
    void showUserMessage(int severity, const QString& title, const QString& message);

    UserManager& m_userManager;
    FaceRecognizer& m_recognizer;

    int m_cameraIndex = 0;
    bool m_cameraActive = false;
    bool m_reRegisterMode = false;
    bool m_interactiveDialogs = true;
    QString m_lastMessageTitle;
    QString m_lastMessageText;

    QLineEdit* m_userIdEdit = nullptr;
    QLineEdit* m_fullNameEdit = nullptr;
    QLineEdit* m_departmentEdit = nullptr;
    QLineEdit* m_emailEdit = nullptr;
    QLineEdit* m_phoneEdit = nullptr;
    QCheckBox* m_consentCheck = nullptr;

    QLabel* m_videoLabel = nullptr;
    QLabel* m_qualityLabel = nullptr;
    QProgressBar* m_qualityBar = nullptr;
    QLabel* m_feedbackLabel = nullptr;
    QLabel* m_readinessLabel = nullptr;
    QLabel* m_sampleCountLabel = nullptr;
    QLabel* m_modeBanner = nullptr;

    QVector<QLabel*> m_thumbLabels;
    QPushButton* m_cameraToggleBtn = nullptr;
    QPushButton* m_captureBtn = nullptr;
    QPushButton* m_clearSamplesBtn = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_resetBtn = nullptr;

    static constexpr int kMaxSamples = 5;
    std::vector<std::vector<float>> m_capturedEmbeddings;
    std::vector<double> m_capturedQualities;
    std::vector<QImage> m_capturedThumbs;
};

} // namespace fas
