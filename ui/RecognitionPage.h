#pragma once

#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>

namespace fas {

class RecognitionPage : public QWidget {
    Q_OBJECT

public:
    explicit RecognitionPage(QWidget* parent = nullptr);

    void setCameraIndex(int index);
    bool isStreaming() const { return m_streaming; }

public slots:
    void startRecognition();
    void stopRecognition();
    void onFrameReady(const QImage& frame,
                      int detectedFaceCount,
                      const QString& statusSummary,
                      double fps,
                      double latencyMs);
    void onCameraStatusChanged(bool connected, const QString& message);
    void onAttendanceEvent(const QString& userId,
                           const QString& fullName,
                           const QString& status,
                           const QString& timeStr,
                           const QString& message,
                           bool isDuplicate,
                           float similarity);
    void setIndexedStats(int userCount, int embeddingCount);

signals:
    void startRequested(int cameraIndex);
    void stopRequested();

private:
    QLabel* m_videoLabel = nullptr;
    QLabel* m_cameraBadge = nullptr;
    QLabel* m_faceCountLabel = nullptr;
    QLabel* m_perfLabel = nullptr;
    QLabel* m_indexInfoLabel = nullptr;
    QLabel* m_bannerLabel = nullptr;
    QSpinBox* m_cameraSpin = nullptr;
    QPushButton* m_startBtn = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QListWidget* m_eventList = nullptr;

    bool m_streaming = false;
};

} // namespace fas
