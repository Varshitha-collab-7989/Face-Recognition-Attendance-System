#include "SettingsPage.h"

#include <QDateTime>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTime>
#include <QVBoxLayout>

namespace fas {

SettingsPage::SettingsPage(DatabaseManager& db,
                           AuthManager& authManager,
                           FaceDetector& detector,
                           FaceRecognizer& recognizer,
                           const AppSettings& initialSettings,
                           QWidget* parent)
    : QWidget(parent),
      m_db(db),
      m_authManager(authManager),
      m_detector(detector),
      m_recognizer(recognizer) {
    auto* mainLay = new QVBoxLayout(this);
    mainLay->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    auto* root = new QVBoxLayout(container);
    root->setContentsMargins(24, 20, 24, 24);
    root->setSpacing(16);

    auto* title = new QLabel("Settings & Security", container);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Configure recognition thresholds, liveness checks, theme, administrator password, and database backups", container);
    sub->setObjectName("pageSubtitle");
    root->addWidget(title);
    root->addWidget(sub);

    // Recognition & Camera Settings
    auto* recGroup = new QGroupBox("Recognition & Attendance Configuration", container);
    auto* recForm = new QFormLayout(recGroup);
    recForm->setSpacing(10);

    m_recThresholdSpin = new QDoubleSpinBox(recGroup);
    m_recThresholdSpin->setRange(0.20, 0.85);
    m_recThresholdSpin->setSingleStep(0.01);
    m_recThresholdSpin->setDecimals(3);
    m_recThresholdSpin->setToolTip("Official OpenCV SFace cosine similarity recommendation is 0.363.");
    recForm->addRow("SFace Cosine Threshold:", m_recThresholdSpin);

    m_detThresholdSpin = new QDoubleSpinBox(recGroup);
    m_detThresholdSpin->setRange(0.40, 0.95);
    m_detThresholdSpin->setSingleStep(0.05);
    m_detThresholdSpin->setDecimals(2);
    recForm->addRow("YuNet Detection Confidence:", m_detThresholdSpin);

    m_cameraSpin = new QSpinBox(recGroup);
    m_cameraSpin->setRange(0, 10);
    recForm->addRow("Default Camera Index:", m_cameraSpin);

    m_cooldownSpin = new QSpinBox(recGroup);
    m_cooldownSpin->setRange(2, 60);
    m_cooldownSpin->setSuffix(" sec");
    recForm->addRow("Notification Cooldown:", m_cooldownSpin);

    m_lateCutoffEdit = new QTimeEdit(recGroup);
    m_lateCutoffEdit->setDisplayFormat("HH:mm:ss");
    recForm->addRow("Late Arrival Cutoff Time:", m_lateCutoffEdit);

    m_livenessCheck = new QCheckBox("Enable basic passive liveness check (texture, glare & micro-motion)", recGroup);
    recForm->addRow("Anti-Spoofing:", m_livenessCheck);

    m_sharpnessSpin = new QDoubleSpinBox(recGroup);
    m_sharpnessSpin->setRange(15.0, 200.0);
    m_sharpnessSpin->setSingleStep(5.0);
    recForm->addRow("Min Liveness Sharpness:", m_sharpnessSpin);

    auto* livenessNote = new QLabel(
        "Note: Passive RGB liveness helps deter static photos, but cannot guarantee immunity against "
        "high-resolution video replay or 3D masks. Combine with physical supervision where required.",
        recGroup);
    livenessNote->setObjectName("transparentLabel");
    livenessNote->setWordWrap(true);
    livenessNote->setStyleSheet("color: #94A3B8; font-size: 11px;");
    recForm->addRow("", livenessNote);

    m_themeCombo = new QComboBox(recGroup);
    m_themeCombo->addItem("Dark Theme", "dark");
    m_themeCombo->addItem("Light Theme", "light");
    recForm->addRow("Application Theme:", m_themeCombo);

    auto* saveBtn = new QPushButton("Save Settings", recGroup);
    saveBtn->setObjectName("primaryBtn");
    saveBtn->setFixedWidth(160);
    connect(saveBtn, &QPushButton::clicked, this, &SettingsPage::saveSettingsClicked);
    recForm->addRow("", saveBtn);

    root->addWidget(recGroup);

    // Admin Password Change
    auto* pwGroup = new QGroupBox("Change Administrator Password", container);
    auto* pwForm = new QFormLayout(pwGroup);
    pwForm->setSpacing(10);

    m_currentPwEdit = new QLineEdit(pwGroup);
    m_currentPwEdit->setEchoMode(QLineEdit::Password);
    m_newPwEdit = new QLineEdit(pwGroup);
    m_newPwEdit->setEchoMode(QLineEdit::Password);
    m_newPwEdit->setPlaceholderText("Min 8 chars, upper, lower, and digit");
    m_confirmPwEdit = new QLineEdit(pwGroup);
    m_confirmPwEdit->setEchoMode(QLineEdit::Password);

    pwForm->addRow("Current Password:", m_currentPwEdit);
    pwForm->addRow("New Password:", m_newPwEdit);
    pwForm->addRow("Confirm New Password:", m_confirmPwEdit);

    auto* pwBtn = new QPushButton("Update Password", pwGroup);
    pwBtn->setObjectName("primaryBtn");
    pwBtn->setFixedWidth(160);
    connect(pwBtn, &QPushButton::clicked, this, &SettingsPage::changePasswordClicked);
    pwForm->addRow("", pwBtn);

    root->addWidget(pwGroup);

    // System Diagnostics & Backup
    auto* sysGroup = new QGroupBox("System Status & Database Maintenance", container);
    auto* sysLay = new QVBoxLayout(sysGroup);
    sysLay->setSpacing(8);

    m_yunetStatusLabel = new QLabel(sysGroup);
    m_yunetStatusLabel->setObjectName("transparentLabel");
    m_sfaceStatusLabel = new QLabel(sysGroup);
    m_sfaceStatusLabel->setObjectName("transparentLabel");
    m_dbStatusLabel = new QLabel(sysGroup);
    m_dbStatusLabel->setObjectName("transparentLabel");

    sysLay->addWidget(m_yunetStatusLabel);
    sysLay->addWidget(m_sfaceStatusLabel);
    sysLay->addWidget(m_dbStatusLabel);

    auto* backupRow = new QHBoxLayout();
    auto* backupBtn = new QPushButton("Backup SQLite Database...", sysGroup);
    connect(backupBtn, &QPushButton::clicked, this, &SettingsPage::backupDatabaseClicked);
    backupRow->addWidget(backupBtn);
    backupRow->addStretch();
    sysLay->addLayout(backupRow);

    root->addWidget(sysGroup);
    root->addStretch();

    scroll->setWidget(container);
    mainLay->addWidget(scroll);

    loadFromSettings(initialSettings);
    refreshSystemStatus();
}

void SettingsPage::loadFromSettings(const AppSettings& s) {
    m_recThresholdSpin->setValue(s.recognitionThreshold);
    m_detThresholdSpin->setValue(s.detectionScoreThreshold);
    m_cameraSpin->setValue(s.cameraIndex);
    m_cooldownSpin->setValue(s.autoAttendanceCooldownSec);
    QTime t = QTime::fromString(QString::fromStdString(s.lateCutoffTime), "HH:mm:ss");
    m_lateCutoffEdit->setTime(t.isValid() ? t : QTime(9, 15, 0));
    m_livenessCheck->setChecked(s.livenessCheckEnabled);
    m_sharpnessSpin->setValue(s.livenessMinSharpness);
    int themeIdx = m_themeCombo->findData(QString::fromStdString(s.theme));
    m_themeCombo->setCurrentIndex(themeIdx >= 0 ? themeIdx : 0);
}

void SettingsPage::refreshSystemStatus() {
    m_yunetStatusLabel->setText(m_detector.isLoaded()
        ? "YuNet Face Detector: <b style='color:#10B981;'>Loaded</b>"
        : QString("YuNet Face Detector: <b style='color:#EF4444;'>Not Loaded</b> (%1)")
              .arg(QString::fromStdString(m_detector.lastError())));
    m_sfaceStatusLabel->setText(m_recognizer.isLoaded()
        ? QString("SFace Recognizer: <b style='color:#10B981;'>Loaded</b> (%1 users, %2 embeddings cached)")
              .arg(m_recognizer.indexedUserCount())
              .arg(m_recognizer.indexedEmbeddingCount())
        : QString("SFace Recognizer: <b style='color:#EF4444;'>Not Loaded</b> (%1)")
              .arg(QString::fromStdString(m_recognizer.lastError())));
    m_dbStatusLabel->setText(m_db.isOpen()
        ? QString("SQLite Database: <b style='color:#10B981;'>Connected</b> (%1)")
              .arg(QString::fromStdString(m_db.dbPath()))
        : "SQLite Database: <b style='color:#EF4444;'>Disconnected</b>");
}

void SettingsPage::saveSettingsClicked() {
    AppSettings s = m_db.loadSettings();
    s.recognitionThreshold = m_recThresholdSpin->value();
    s.detectionScoreThreshold = m_detThresholdSpin->value();
    s.cameraIndex = m_cameraSpin->value();
    s.autoAttendanceCooldownSec = m_cooldownSpin->value();
    s.lateCutoffTime = m_lateCutoffEdit->time().toString("HH:mm:ss").toStdString();
    s.livenessCheckEnabled = m_livenessCheck->isChecked();
    s.livenessMinSharpness = m_sharpnessSpin->value();
    s.theme = m_themeCombo->currentData().toString().toStdString();

    if (!m_db.saveSettings(s)) {
        QMessageBox::warning(this, "Save Failed", "Could not persist settings to SQLite.");
        return;
    }

    m_detector.setScoreThreshold(static_cast<float>(s.detectionScoreThreshold));
    m_recognizer.setThreshold(s.recognitionThreshold);

    emit settingsChanged(s);
    emit themeChangeRequested(QString::fromStdString(s.theme));
    QMessageBox::information(this, "Settings Saved", "Configuration updated successfully.");
}

void SettingsPage::changePasswordClicked() {
    if (m_newPwEdit->text() != m_confirmPwEdit->text()) {
        QMessageBox::warning(this, "Mismatch", "New password and confirmation do not match.");
        return;
    }
    auto res = m_authManager.changePassword(
        m_currentPwEdit->text().toStdString(),
        m_newPwEdit->text().toStdString()
    );
    if (!res.ok) {
        QMessageBox::warning(this, "Password Change Failed", QString::fromStdString(res.message));
        return;
    }
    m_currentPwEdit->clear();
    m_newPwEdit->clear();
    m_confirmPwEdit->clear();
    QMessageBox::information(this, "Success", QString::fromStdString(res.message));
}

void SettingsPage::backupDatabaseClicked() {
    QString defaultName = QString("data/backup_%1.db")
                              .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    QString dest = QFileDialog::getSaveFileName(this, "Backup SQLite Database", defaultName, "SQLite DB (*.db)");
    if (dest.isEmpty()) return;

    if (m_db.backupTo(dest.toStdString())) {
        QMessageBox::information(this, "Backup Complete", "Database backed up safely to:\n" + dest);
    } else {
        QMessageBox::warning(this, "Backup Failed", "Could not back up the database.");
    }
}

} // namespace fas
