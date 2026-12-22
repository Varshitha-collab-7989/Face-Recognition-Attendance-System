#include "RecognitionPage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QPixmap>
#include <QVBoxLayout>

namespace fas {

RecognitionPage::RecognitionPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);

    // Header row
    auto* headerRow = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* title = new QLabel("Live Face Recognition", this);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Automatic contactless attendance using OpenCV YuNet detection & SFace recognition", this);
    sub->setObjectName("pageSubtitle");
    titleCol->addWidget(title);
    titleCol->addWidget(sub);
    headerRow->addLayout(titleCol);
    headerRow->addStretch();

    auto* camLbl = new QLabel("Camera Index:", this);
    camLbl->setObjectName("transparentLabel");
    m_cameraSpin = new QSpinBox(this);
    m_cameraSpin->setRange(0, 10);
    m_cameraSpin->setValue(0);
    m_cameraSpin->setFixedWidth(70);

    m_startBtn = new QPushButton("Start Camera", this);
    m_startBtn->setObjectName("successBtn");
    connect(m_startBtn, &QPushButton::clicked, this, &RecognitionPage::startRecognition);

    m_stopBtn = new QPushButton("Stop Camera", this);
    m_stopBtn->setObjectName("dangerBtn");
    m_stopBtn->setEnabled(false);
    connect(m_stopBtn, &QPushButton::clicked, this, &RecognitionPage::stopRecognition);

    headerRow->addWidget(camLbl);
    headerRow->addWidget(m_cameraSpin);
    headerRow->addWidget(m_startBtn);
    headerRow->addWidget(m_stopBtn);
    root->addLayout(headerRow);

    // Main split: live feed + right status panel
    auto* body = new QHBoxLayout();
    body->setSpacing(16);

    auto* videoCard = new QFrame(this);
    videoCard->setObjectName("card");
    auto* videoLay = new QVBoxLayout(videoCard);
    videoLay->setContentsMargins(14, 14, 14, 14);
    videoLay->setSpacing(10);

    m_bannerLabel = new QLabel("Ready — click 'Start Camera' to begin automatic attendance marking.", videoCard);
    m_bannerLabel->setObjectName("transparentLabel");
    m_bannerLabel->setAlignment(Qt::AlignCenter);
    m_bannerLabel->setStyleSheet(
        "background-color: rgba(59, 130, 246, 0.14); color: #60A5FA; "
        "border: 1px solid rgba(59, 130, 246, 0.35); border-radius: 7px; "
        "padding: 8px 12px; font-weight: 600;"
    );
    videoLay->addWidget(m_bannerLabel);

    m_videoLabel = new QLabel("Camera feed inactive.\n\nConnect a webcam and press 'Start Camera'.", videoCard);
    m_videoLabel->setObjectName("videoSurface");
    m_videoLabel->setAlignment(Qt::AlignCenter);
    m_videoLabel->setMinimumSize(640, 440);
    m_videoLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    videoLay->addWidget(m_videoLabel, 1);

    // Bottom metrics strip
    auto* metricsRow = new QHBoxLayout();
    m_cameraBadge = new QLabel("Camera: Disconnected", videoCard);
    m_cameraBadge->setObjectName("transparentLabel");
    m_cameraBadge->setStyleSheet("color: #94A3B8; font-weight: 600;");

    m_faceCountLabel = new QLabel("Detected Faces: 0", videoCard);
    m_faceCountLabel->setObjectName("transparentLabel");

    m_perfLabel = new QLabel("FPS: -- | Latency: -- ms", videoCard);
    m_perfLabel->setObjectName("transparentLabel");
    m_perfLabel->setStyleSheet("color: #94A3B8;");

    metricsRow->addWidget(m_cameraBadge);
    metricsRow->addStretch();
    metricsRow->addWidget(m_faceCountLabel);
    metricsRow->addStretch();
    metricsRow->addWidget(m_perfLabel);
    videoLay->addLayout(metricsRow);

    body->addWidget(videoCard, 3);

    // Right status / live feed log
    auto* sideCard = new QFrame(this);
    sideCard->setObjectName("card");
    sideCard->setMinimumWidth(290);
    sideCard->setMaximumWidth(360);
    auto* sideLay = new QVBoxLayout(sideCard);
    sideLay->setContentsMargins(16, 14, 16, 14);
    sideLay->setSpacing(10);

    auto* sideTitle = new QLabel("Recognition Activity", sideCard);
    sideTitle->setObjectName("cardTitle");
    sideLay->addWidget(sideTitle);

    m_indexInfoLabel = new QLabel("Indexed: 0 users (0 samples)", sideCard);
    m_indexInfoLabel->setObjectName("pageSubtitle");
    sideLay->addWidget(m_indexInfoLabel);

    m_eventList = new QListWidget(sideCard);
    m_eventList->setSpacing(4);
    m_eventList->setStyleSheet("QListWidget { border-radius: 7px; padding: 4px; }");
    sideLay->addWidget(m_eventList, 1);

    auto* clearBtn = new QPushButton("Clear Session Log", sideCard);
    connect(clearBtn, &QPushButton::clicked, m_eventList, &QListWidget::clear);
    sideLay->addWidget(clearBtn);

    auto* legend = new QLabel(
        "<span style='color:#10B981;'>&#9632;</span> Attendance Marked &nbsp; "
        "<span style='color:#F59E0B;'>&#9632;</span> Already Marked<br>"
        "<span style='color:#EF4444;'>&#9632;</span> Unknown Face &nbsp; "
        "<span style='color:#FB923C;'>&#9632;</span> Liveness Pending",
        sideCard);
    legend->setObjectName("transparentLabel");
    legend->setStyleSheet("font-size: 11px; color: #94A3B8;");
    sideLay->addWidget(legend);

    body->addWidget(sideCard, 1);
    root->addLayout(body, 1);
}

void RecognitionPage::setCameraIndex(int index) {
    m_cameraSpin->setValue(index);
}

void RecognitionPage::startRecognition() {
    m_streaming = true;
    m_startBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_cameraSpin->setEnabled(false);
    emit startRequested(m_cameraSpin->value());
}

void RecognitionPage::stopRecognition() {
    m_streaming = false;
    m_startBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);
    m_cameraSpin->setEnabled(true);
    m_videoLabel->setPixmap(QPixmap());
    m_videoLabel->setText("Camera stopped.\n\nPress 'Start Camera' to resume recognition.");
    m_faceCountLabel->setText("Detected Faces: 0");
    m_perfLabel->setText("FPS: -- | Latency: -- ms");
    emit stopRequested();
}

void RecognitionPage::onFrameReady(const QImage& frame,
                                   int detectedFaceCount,
                                   const QString& /*statusSummary*/,
                                   double fps,
                                   double latencyMs) {
    if (!m_streaming || frame.isNull()) return;
    QPixmap pix = QPixmap::fromImage(frame);
    m_videoLabel->setPixmap(pix.scaled(m_videoLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    m_faceCountLabel->setText(QString("Detected Faces: %1").arg(detectedFaceCount));
    m_perfLabel->setText(QString("FPS: %1 | Latency: %2 ms")
                             .arg(fps, 0, 'f', 1)
                             .arg(latencyMs, 0, 'f', 1));
}

void RecognitionPage::onCameraStatusChanged(bool connected, const QString& message) {
    m_cameraBadge->setText(connected ? "Camera: Connected" : "Camera: Disconnected");
    m_cameraBadge->setStyleSheet(connected
        ? "color: #10B981; font-weight: 600;"
        : "color: #EF4444; font-weight: 600;");
    if (!connected && m_streaming) {
        m_bannerLabel->setText(message);
        m_bannerLabel->setStyleSheet(
            "background-color: rgba(239, 68, 68, 0.16); color: #F87171; "
            "border: 1px solid rgba(239, 68, 68, 0.4); border-radius: 7px; "
            "padding: 8px 12px; font-weight: 600;"
        );
    }
}

void RecognitionPage::onAttendanceEvent(const QString& userId,
                                        const QString& fullName,
                                        const QString& status,
                                        const QString& timeStr,
                                        const QString& message,
                                        bool isDuplicate,
                                        float similarity) {
    QString text;
    if (isDuplicate) {
        text = QString("[%1] %2 (%3) — Attendance Already Marked").arg(timeStr, fullName, userId);
        m_bannerLabel->setText(QString("Attendance Already Marked: %1 (%2) • %3")
                                   .arg(fullName, userId, message));
        m_bannerLabel->setStyleSheet(
            "background-color: rgba(245, 158, 11, 0.18); color: #FBBF24; "
            "border: 1px solid rgba(245, 158, 11, 0.45); border-radius: 7px; "
            "padding: 8px 12px; font-weight: 600;"
        );
    } else {
        text = QString("[%1] %2 (%3) — %4 (%5%)")
                   .arg(timeStr, fullName, userId, status)
                   .arg(similarity * 100.0f, 0, 'f', 1);
        m_bannerLabel->setText(QString("Marked %1: %2 (%3) at %4 • Score %5%")
                                   .arg(status.toUpper(), fullName, userId, timeStr)
                                   .arg(similarity * 100.0f, 0, 'f', 1));
        m_bannerLabel->setStyleSheet(
            "background-color: rgba(16, 185, 129, 0.18); color: #34D399; "
            "border: 1px solid rgba(16, 185, 129, 0.45); border-radius: 7px; "
            "padding: 8px 12px; font-weight: 600;"
        );
    }

    auto* item = new QListWidgetItem(text);
    item->setForeground(isDuplicate ? QColor("#F59E0B") : QColor("#10B981"));
    m_eventList->insertItem(0, item);
    while (m_eventList->count() > 80) {
        delete m_eventList->takeItem(m_eventList->count() - 1);
    }
}

void RecognitionPage::setIndexedStats(int userCount, int embeddingCount) {
    m_indexInfoLabel->setText(QString("Indexed: %1 user(s) • %2 embedding(s)")
                                  .arg(userCount)
                                  .arg(embeddingCount));
}

} // namespace fas
