#include "RegistrationPage.h"
#include "Logger.h"
#include "Security.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPixmap>
#include <QScrollArea>
#include <QStyle>
#include <QVBoxLayout>

#include <cmath>
#include <exception>

namespace fas {

RegistrationPage::RegistrationPage(UserManager& userManager,
                                   FaceRecognizer& recognizer,
                                   QWidget* parent)
    : QWidget(parent), m_userManager(userManager), m_recognizer(recognizer) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 20, 24, 20);
    outer->setSpacing(14);

    // Header
    auto* headerCol = new QVBoxLayout();
    auto* title = new QLabel("Register User", this);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Capture 3–5 well-lit face samples with slight angle variations for accurate SFace recognition", this);
    sub->setObjectName("pageSubtitle");
    headerCol->addWidget(title);
    headerCol->addWidget(sub);
    outer->addLayout(headerCol);

    m_modeBanner = new QLabel("", this);
    m_modeBanner->setObjectName("transparentLabel");
    m_modeBanner->setVisible(false);
    m_modeBanner->setStyleSheet(
        "background-color: rgba(245, 158, 11, 0.16); color: #FBBF24; "
        "border: 1px solid rgba(245, 158, 11, 0.4); border-radius: 7px; padding: 8px 12px; font-weight: 600;"
    );
    outer->addWidget(m_modeBanner);

    auto* body = new QHBoxLayout();
    body->setSpacing(16);

    // Left: User Details Form
    auto* formCard = new QFrame(this);
    formCard->setObjectName("card");
    formCard->setMinimumWidth(330);
    formCard->setMaximumWidth(400);
    auto* formOuter = new QVBoxLayout(formCard);
    formOuter->setContentsMargins(20, 18, 20, 18);
    formOuter->setSpacing(12);

    auto* formTitle = new QLabel("User Information", formCard);
    formTitle->setObjectName("cardTitle");
    formOuter->addWidget(formTitle);

    auto* form = new QFormLayout();
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignLeft);

    m_userIdEdit = new QLineEdit(formCard);
    m_userIdEdit->setPlaceholderText("e.g., EMP-1001 or STU-2026-01");
    connect(m_userIdEdit, &QLineEdit::textChanged, this, &RegistrationPage::updateSaveButtonState);
    m_fullNameEdit = new QLineEdit(formCard);
    m_fullNameEdit->setPlaceholderText("Full legal name");
    connect(m_fullNameEdit, &QLineEdit::textChanged, this, &RegistrationPage::updateSaveButtonState);
    m_departmentEdit = new QLineEdit(formCard);
    m_departmentEdit->setPlaceholderText("e.g., Engineering, CS, HR");
    m_emailEdit = new QLineEdit(formCard);
    m_emailEdit->setPlaceholderText("name@organization.com");
    m_phoneEdit = new QLineEdit(formCard);
    m_phoneEdit->setPlaceholderText("+1 555 0100");

    form->addRow("User ID *", m_userIdEdit);
    form->addRow("Full Name *", m_fullNameEdit);
    form->addRow("Department", m_departmentEdit);
    form->addRow("Email", m_emailEdit);
    form->addRow("Phone", m_phoneEdit);
    formOuter->addLayout(form);

    m_consentCheck = new QCheckBox(
        "User has provided informed consent to collect\n"
        "and store encrypted facial biometric embeddings.", formCard);
    m_consentCheck->setStyleSheet("font-size: 12px;");
    connect(m_consentCheck, &QCheckBox::toggled, this, &RegistrationPage::updateSaveButtonState);
    formOuter->addWidget(m_consentCheck);

    formOuter->addSpacing(6);

    m_feedbackLabel = new QLabel("", formCard);
    m_feedbackLabel->setObjectName("transparentLabel");
    m_feedbackLabel->setWordWrap(true);
    m_feedbackLabel->setVisible(false);
    formOuter->addWidget(m_feedbackLabel);

    formOuter->addStretch();

    m_readinessLabel = new QLabel("", formCard);
    m_readinessLabel->setObjectName("transparentLabel");
    m_readinessLabel->setWordWrap(true);
    m_readinessLabel->setStyleSheet("color: #94A3B8; font-size: 11px;");
    formOuter->addWidget(m_readinessLabel);

    m_saveBtn = new QPushButton("Save User & Biometrics", formCard);
    m_saveBtn->setObjectName("primaryBtn");
    m_saveBtn->setMinimumHeight(40);
    m_saveBtn->setEnabled(true); // Always clickable so missing requirements produce explicit feedback
    m_saveBtn->setCursor(Qt::PointingHandCursor);
    connect(m_saveBtn, &QPushButton::clicked, this, &RegistrationPage::saveUser);
    formOuter->addWidget(m_saveBtn);

    m_resetBtn = new QPushButton("Reset Form", formCard);
    connect(m_resetBtn, &QPushButton::clicked, this, &RegistrationPage::resetForm);
    formOuter->addWidget(m_resetBtn);

    body->addWidget(formCard, 1);

    // Right: Live Webcam Capture & Samples
    auto* camCard = new QFrame(this);
    camCard->setObjectName("card");
    auto* camLay = new QVBoxLayout(camCard);
    camLay->setContentsMargins(16, 16, 16, 16);
    camLay->setSpacing(10);

    auto* camTop = new QHBoxLayout();
    auto* camTitle = new QLabel("Facial Biometric Capture", camCard);
    camTitle->setObjectName("cardTitle");
    camTop->addWidget(camTitle);
    camTop->addStretch();

    m_cameraToggleBtn = new QPushButton("Open Webcam", camCard);
    m_cameraToggleBtn->setObjectName("successBtn");
    connect(m_cameraToggleBtn, &QPushButton::clicked, this, &RegistrationPage::toggleCamera);
    camTop->addWidget(m_cameraToggleBtn);

    m_captureBtn = new QPushButton("Capture Face Sample", camCard);
    m_captureBtn->setObjectName("primaryBtn");
    m_captureBtn->setEnabled(false);
    connect(m_captureBtn, &QPushButton::clicked, this, [this]() {
        if (static_cast<int>(m_capturedEmbeddings.size()) >= kMaxSamples) {
            m_feedbackLabel->setText("Maximum 5 samples captured. Click Save or Clear Samples.");
            m_feedbackLabel->setStyleSheet("color: #F59E0B; font-size: 12px;");
            m_feedbackLabel->setVisible(true);
            return;
        }
        emit captureSampleRequested();
    });
    camTop->addWidget(m_captureBtn);
    camLay->addLayout(camTop);

    m_videoLabel = new QLabel("Click 'Open Webcam' to capture face samples.\n\n"
                              "Recommended poses:\n1. Straight ahead  2. Slight left  3. Slight right  4. Smiling  5. Slight tilt",
                              camCard);
    m_videoLabel->setObjectName("videoSurface");
    m_videoLabel->setAlignment(Qt::AlignCenter);
    m_videoLabel->setMinimumSize(480, 320);
    m_videoLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    camLay->addWidget(m_videoLabel, 1);

    // Quality bar
    auto* qRow = new QHBoxLayout();
    m_qualityLabel = new QLabel("Image Quality: --", camCard);
    m_qualityLabel->setObjectName("transparentLabel");
    m_qualityBar = new QProgressBar(camCard);
    m_qualityBar->setRange(0, 100);
    m_qualityBar->setValue(0);
    m_qualityBar->setFixedWidth(180);
    qRow->addWidget(m_qualityLabel, 1);
    qRow->addWidget(m_qualityBar);
    camLay->addLayout(qRow);

    // Thumbnail strip
    auto* sampleHeader = new QHBoxLayout();
    m_sampleCountLabel = new QLabel(QString("Captured Samples: 0 / %1").arg(kMaxSamples), camCard);
    m_sampleCountLabel->setObjectName("transparentLabel");
    m_sampleCountLabel->setStyleSheet("font-weight: 600;");
    m_clearSamplesBtn = new QPushButton("Clear Samples", camCard);
    connect(m_clearSamplesBtn, &QPushButton::clicked, this, &RegistrationPage::clearSamples);
    sampleHeader->addWidget(m_sampleCountLabel);
    sampleHeader->addStretch();
    sampleHeader->addWidget(m_clearSamplesBtn);
    camLay->addLayout(sampleHeader);

    auto* thumbRow = new QHBoxLayout();
    thumbRow->setSpacing(10);
    for (int i = 0; i < kMaxSamples; ++i) {
        auto* lbl = new QLabel(QString("#%1").arg(i + 1), camCard);
        lbl->setFixedSize(88, 88);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setStyleSheet("background-color: rgba(15, 23, 42, 0.7); border: 1px dashed #475569; border-radius: 8px; color: #64748B;");
        m_thumbLabels.push_back(lbl);
        thumbRow->addWidget(lbl);
    }
    thumbRow->addStretch();
    camLay->addLayout(thumbRow);

    body->addWidget(camCard, 2);
    outer->addLayout(body, 1);

    updateSaveButtonState();
}

void RegistrationPage::prepareForReRegistration(const UserRecord& user) {
    resetForm();
    m_reRegisterMode = true;
    m_userIdEdit->setText(QString::fromStdString(user.userId));
    m_userIdEdit->setReadOnly(true);
    m_fullNameEdit->setText(QString::fromStdString(user.fullName));
    m_fullNameEdit->setReadOnly(true);
    m_departmentEdit->setText(QString::fromStdString(user.department));
    m_departmentEdit->setReadOnly(true);
    m_emailEdit->setText(QString::fromStdString(user.email));
    m_emailEdit->setReadOnly(true);
    m_phoneEdit->setText(QString::fromStdString(user.phone));
    m_phoneEdit->setReadOnly(true);
    m_consentCheck->setChecked(user.consentGiven);

    m_modeBanner->setText(QString("Re-registration mode for %1 (%2). Capturing and saving will replace their stored face templates.")
                              .arg(QString::fromStdString(user.fullName), QString::fromStdString(user.userId)));
    m_modeBanner->setVisible(true);
    m_saveBtn->setText("Update Facial Data");
    updateSaveButtonState();
}

void RegistrationPage::resetForm() {
    m_reRegisterMode = false;
    m_userIdEdit->clear();
    m_userIdEdit->setReadOnly(false);
    m_fullNameEdit->clear();
    m_fullNameEdit->setReadOnly(false);
    m_departmentEdit->clear();
    m_departmentEdit->setReadOnly(false);
    m_emailEdit->clear();
    m_emailEdit->setReadOnly(false);
    m_phoneEdit->clear();
    m_phoneEdit->setReadOnly(false);
    m_consentCheck->setChecked(false);
    m_modeBanner->setVisible(false);
    m_feedbackLabel->setVisible(false);
    m_saveBtn->setText("Save User & Biometrics");
    clearSamples();
}

void RegistrationPage::stopCameraIfActive() {
    if (m_cameraActive) {
        m_cameraActive = false;
        m_cameraToggleBtn->setText("Open Webcam");
        m_cameraToggleBtn->setObjectName("successBtn");
        m_cameraToggleBtn->style()->unpolish(m_cameraToggleBtn);
        m_cameraToggleBtn->style()->polish(m_cameraToggleBtn);
        m_captureBtn->setEnabled(false);
        m_videoLabel->setPixmap(QPixmap());
        m_videoLabel->setText("Webcam closed. Click 'Open Webcam' to capture samples.");
        emit stopCameraRequested();
    }
}

void RegistrationPage::toggleCamera() {
    if (m_cameraActive) {
        stopCameraIfActive();
    } else {
        m_cameraActive = true;
        m_cameraToggleBtn->setText("Close Webcam");
        m_cameraToggleBtn->setObjectName("dangerBtn");
        m_cameraToggleBtn->style()->unpolish(m_cameraToggleBtn);
        m_cameraToggleBtn->style()->polish(m_cameraToggleBtn);
        m_captureBtn->setEnabled(true);
        emit startCaptureCameraRequested(m_cameraIndex);
    }
}

void RegistrationPage::clearSamples() {
    m_capturedEmbeddings.clear();
    m_capturedQualities.clear();
    m_capturedThumbs.clear();
    updateThumbnailStrip();
    updateSaveButtonState();
}

void RegistrationPage::updateThumbnailStrip() {
    m_sampleCountLabel->setText(QString("Captured Samples: %1 / %2")
                                    .arg(m_capturedEmbeddings.size())
                                    .arg(kMaxSamples));
    for (int i = 0; i < kMaxSamples; ++i) {
        if (i < static_cast<int>(m_capturedThumbs.size())) {
            m_thumbLabels[i]->setPixmap(QPixmap::fromImage(m_capturedThumbs[static_cast<size_t>(i)])
                                            .scaled(84, 84, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            m_thumbLabels[i]->setStyleSheet("border: 2px solid #10B981; border-radius: 8px;");
        } else {
            m_thumbLabels[i]->setPixmap(QPixmap());
            m_thumbLabels[i]->setText(QString("#%1").arg(i + 1));
            m_thumbLabels[i]->setStyleSheet("background-color: rgba(15, 23, 42, 0.7); border: 1px dashed #475569; border-radius: 8px; color: #64748B;");
        }
    }
}

void RegistrationPage::updateSaveButtonState() {
    QStringList missing;
    if (m_userIdEdit->text().trimmed().isEmpty()) {
        missing << "User ID";
    }
    if (m_fullNameEdit->text().trimmed().isEmpty()) {
        missing << "Full Name";
    }
    if (!m_consentCheck->isChecked()) {
        missing << "Biometric consent";
    }
    if (m_capturedEmbeddings.empty()) {
        missing << "Face sample (0/" + QString::number(kMaxSamples) + ")";
    }

    // Keep button clickable so users always receive explicit QMessageBox guidance instead of silent no-ops.
    m_saveBtn->setEnabled(true);
    if (missing.isEmpty()) {
        m_readinessLabel->setText(QString("Ready to save (%1 face sample(s) captured).")
                                      .arg(m_capturedEmbeddings.size()));
        m_readinessLabel->setStyleSheet("color: #10B981; font-size: 11px; font-weight: 600;");
        m_saveBtn->setToolTip("Save user details and encrypted face embeddings to SQLite.");
    } else {
        QString hint = "Required before saving: " + missing.join(", ");
        m_readinessLabel->setText(hint);
        m_readinessLabel->setStyleSheet("color: #F59E0B; font-size: 11px;");
        m_saveBtn->setToolTip(hint);
    }
}

void RegistrationPage::showUserMessage(int severity, const QString& title, const QString& message) {
    m_lastMessageTitle = title;
    m_lastMessageText = message;

    if (!m_interactiveDialogs) {
        return;
    }

    if (severity == 0) {
        QMessageBox::information(this, title, message);
    } else if (severity == 1) {
        QMessageBox::warning(this, title, message);
    } else {
        QMessageBox::critical(this, title, message);
    }
}

void RegistrationPage::onFrameReady(const QImage& frame, int, const QString&, double, double) {
    if (!m_cameraActive || frame.isNull()) return;
    m_videoLabel->setPixmap(QPixmap::fromImage(frame).scaled(
        m_videoLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void RegistrationPage::onCameraStatusChanged(bool connected, const QString& message) {
    if (!connected && m_cameraActive) {
        m_feedbackLabel->setText(message);
        m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
        m_feedbackLabel->setVisible(true);
    }
}

void RegistrationPage::onRegistrationQualityUpdate(double qualityScore,
                                                   bool acceptable,
                                                   const QString& feedback,
                                                   int /*faceCount*/) {
    if (!m_cameraActive) return;
    int pct = static_cast<int>(qualityScore * 100.0);
    m_qualityBar->setValue(pct);
    m_qualityLabel->setText(QString("Image Quality: %1 (%2%)").arg(feedback).arg(pct));
    m_qualityLabel->setStyleSheet(acceptable ? "color: #10B981; font-weight: 600;"
                                             : "color: #F59E0B; font-weight: 600;");
}

void RegistrationPage::onSampleCaptured(const QImage& thumbnail,
                                        const QVector<float>& embedding,
                                        double qualityScore,
                                        const QString& feedback) {
    if (static_cast<int>(m_capturedEmbeddings.size()) >= kMaxSamples) {
        onCaptureRejected("Maximum 5 face samples already captured. Click Save or Clear Samples.");
        return;
    }
    if (embedding.size() != FaceRecognizer::kEmbeddingDim) {
        Logger::error("RegistrationPage",
                      "Rejected captured embedding with invalid dimension: " + std::to_string(embedding.size()));
        onCaptureRejected(QString("Invalid face embedding size (%1). Expected %2-dim SFace embedding.")
                              .arg(embedding.size())
                              .arg(FaceRecognizer::kEmbeddingDim));
        return;
    }
    for (float v : embedding) {
        if (!std::isfinite(v)) {
            Logger::error("RegistrationPage", "Rejected captured embedding containing non-finite value.");
            onCaptureRejected("Captured embedding contains invalid numeric values. Please recapture.");
            return;
        }
    }

    std::vector<float> vec(embedding.begin(), embedding.end());
    m_capturedEmbeddings.push_back(std::move(vec));
    m_capturedQualities.push_back(qualityScore);
    m_capturedThumbs.push_back(thumbnail);

    m_feedbackLabel->setText(QString("Captured sample #%1 (%2). Vary angle slightly for the next sample.")
                                 .arg(m_capturedEmbeddings.size())
                                 .arg(feedback));
    m_feedbackLabel->setStyleSheet("color: #10B981; font-size: 12px; font-weight: 600;");
    m_feedbackLabel->setVisible(true);

    updateThumbnailStrip();
    updateSaveButtonState();
}

void RegistrationPage::onCaptureRejected(const QString& reason) {
    m_feedbackLabel->setText(reason);
    m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
    m_feedbackLabel->setVisible(true);
}

void RegistrationPage::saveUser() {
    UserRecord user;
    user.userId = m_userIdEdit->text().trimmed().toStdString();
    user.fullName = m_fullNameEdit->text().trimmed().toStdString();
    user.department = m_departmentEdit->text().trimmed().toStdString();
    user.email = m_emailEdit->text().trimmed().toStdString();
    user.phone = m_phoneEdit->text().trimmed().toStdString();
    user.consentGiven = m_consentCheck->isChecked();

    Logger::info("RegistrationPage",
                 "Save clicked (mode=" + std::string(m_reRegisterMode ? "re-register" : "new") +
                 ", user_id='" + user.userId +
                 "', samples=" + std::to_string(m_capturedEmbeddings.size()) +
                 ", consent=" + std::string(user.consentGiven ? "true" : "false") + ")");

    // Explicit pre-save validation so missing fields, consent, or samples never fail silently
    QStringList issues;
    if (!Security::isValidUserId(user.userId)) {
        issues << "• Enter a valid User ID (1–64 letters, digits, '-', '_', or '.').";
    }
    if (!m_reRegisterMode && (user.fullName.size() < 2 || user.fullName.size() > 120)) {
        issues << "• Enter a valid Full Name (2–120 characters).";
    }
    if (!m_reRegisterMode && !Security::isValidEmail(user.email)) {
        issues << "• Enter a valid Email address (or leave it blank).";
    }
    if (!m_reRegisterMode && !Security::isValidPhone(user.phone)) {
        issues << "• Enter a valid Phone number with 7–15 digits (or leave it blank).";
    }
    if (!user.consentGiven) {
        issues << "• Confirm biometric data collection consent before saving.";
    }
    if (m_capturedEmbeddings.empty()) {
        issues << "• Capture at least 1 valid face sample using the webcam.";
    } else {
        for (size_t i = 0; i < m_capturedEmbeddings.size(); ++i) {
            if (static_cast<int>(m_capturedEmbeddings[i].size()) != FaceRecognizer::kEmbeddingDim) {
                issues << QString("• Sample #%1 has an invalid embedding dimension (%2).")
                              .arg(i + 1)
                              .arg(m_capturedEmbeddings[i].size());
            }
        }
    }

    if (!issues.isEmpty()) {
        QString msg = "Cannot save user biometrics yet:\n\n" + issues.join("\n");
        Logger::warning("RegistrationPage", "Validation failed for user_id='" + user.userId + "'");
        m_feedbackLabel->setText(issues.join(" "));
        m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
        m_feedbackLabel->setVisible(true);
        showUserMessage(1, "Incomplete Registration", msg);
        return;
    }

    OperationResult res;
    try {
        if (m_reRegisterMode) {
            res = m_userManager.replaceEmbeddings(user.userId, m_capturedEmbeddings, m_capturedQualities);
        } else {
            res = m_userManager.registerUserWithEmbeddings(user, m_capturedEmbeddings, m_capturedQualities);
        }
    } catch (const std::exception& ex) {
        QString errMsg = QString("Unexpected error while saving user biometrics:\n%1").arg(ex.what());
        Logger::error("RegistrationPage", errMsg.toStdString());
        m_feedbackLabel->setText(errMsg);
        m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
        m_feedbackLabel->setVisible(true);
        showUserMessage(2, "Registration Error", errMsg);
        return;
    }

    if (!res.ok) {
        Logger::warning("RegistrationPage", "Save failed for user_id='" + user.userId + "': " + res.message);
        m_feedbackLabel->setText(QString::fromStdString(res.message));
        m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
        m_feedbackLabel->setVisible(true);
        showUserMessage(1, "Registration Error", QString::fromStdString(res.message));
        return;
    }

    // Verify record persistence and update live recognition index immediately
    auto storedUser = m_userManager.getUser(user.userId);
    if (!storedUser.has_value()) {
        QString errMsg = "User record could not be verified after saving to SQLite.";
        Logger::error("RegistrationPage", errMsg.toStdString());
        m_feedbackLabel->setText(errMsg);
        m_feedbackLabel->setStyleSheet("color: #EF4444; font-size: 12px; font-weight: 600;");
        m_feedbackLabel->setVisible(true);
        showUserMessage(2, "Verification Error", errMsg);
        return;
    }

    m_recognizer.upsertUser(*storedUser, m_capturedEmbeddings);
    Logger::info("RegistrationPage",
                 "Saved and indexed user_id='" + storedUser->userId +
                 "' (db_samples=" + std::to_string(storedUser->embeddingCount) +
                 ", index_users=" + std::to_string(m_recognizer.indexedUserCount()) +
                 ", index_embeddings=" + std::to_string(m_recognizer.indexedEmbeddingCount()) + ")");

    QString successDetails = QString("%1\n\nUser ID: %2\nStored Face Samples: %3\nActive Recognition Index: %4 user(s)")
                                 .arg(QString::fromStdString(res.message))
                                 .arg(QString::fromStdString(storedUser->userId))
                                 .arg(storedUser->embeddingCount)
                                 .arg(m_recognizer.indexedUserCount());

    stopCameraIfActive();
    showUserMessage(0, "Registration Successful", successDetails);
    QString uid = QString::fromStdString(storedUser->userId);
    resetForm();
    emit userRegisteredOrUpdated(uid);
}

} // namespace fas
