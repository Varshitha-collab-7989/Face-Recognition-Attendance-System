#pragma once

#include "AuthManager.h"
#include "DatabaseManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "Types.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QTimeEdit>
#include <QWidget>

namespace fas {

class SettingsPage : public QWidget {
    Q_OBJECT

public:
    SettingsPage(DatabaseManager& db,
                 AuthManager& authManager,
                 FaceDetector& detector,
                 FaceRecognizer& recognizer,
                 const AppSettings& initialSettings,
                 QWidget* parent = nullptr);

public slots:
    void loadFromSettings(const AppSettings& settings);
    void refreshSystemStatus();

signals:
    void settingsChanged(const AppSettings& settings);
    void themeChangeRequested(const QString& themeName);

private slots:
    void saveSettingsClicked();
    void changePasswordClicked();
    void backupDatabaseClicked();

private:
    DatabaseManager& m_db;
    AuthManager& m_authManager;
    FaceDetector& m_detector;
    FaceRecognizer& m_recognizer;

    QDoubleSpinBox* m_recThresholdSpin = nullptr;
    QDoubleSpinBox* m_detThresholdSpin = nullptr;
    QSpinBox* m_cameraSpin = nullptr;
    QSpinBox* m_cooldownSpin = nullptr;
    QTimeEdit* m_lateCutoffEdit = nullptr;
    QCheckBox* m_livenessCheck = nullptr;
    QDoubleSpinBox* m_sharpnessSpin = nullptr;
    QComboBox* m_themeCombo = nullptr;

    QLineEdit* m_currentPwEdit = nullptr;
    QLineEdit* m_newPwEdit = nullptr;
    QLineEdit* m_confirmPwEdit = nullptr;

    QLabel* m_yunetStatusLabel = nullptr;
    QLabel* m_sfaceStatusLabel = nullptr;
    QLabel* m_dbStatusLabel = nullptr;
};

} // namespace fas
