#pragma once

#include "AttendanceManager.h"
#include "AuthManager.h"
#include "CameraWorker.h"
#include "DatabaseManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "UserManager.h"

#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QStackedWidget>
#include <QThread>
#include <QVector>

namespace fas {

class DashboardPage;
class RecognitionPage;
class RegistrationPage;
class UserManagementPage;
class AttendanceRecordsPage;
class ReportsPage;
class SettingsPage;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(DatabaseManager& db,
               AuthManager& authManager,
               UserManager& userManager,
               AttendanceManager& attendanceManager,
               FaceDetector& detector,
               FaceRecognizer& recognizer,
               const AppSettings& initialSettings,
               QWidget* parent = nullptr);
    ~MainWindow() override;

signals:
    void logoutRequested();
    void workerStartStream(int cameraIndex, CameraMode mode);
    void workerStopStream();
    void workerCaptureSample();
    void workerUpdateThreshold(double threshold);
    void workerUpdateLiveness(bool enabled, double minSharpness);
    void workerUpdateLateCutoff(const QString& cutoff);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void navigateTo(int pageIndex);
    void applyTheme(const QString& themeName);
    void onSettingsUpdated(const AppSettings& settings);
    void onUsersChanged();
    void onAttendanceMarked(const QString& userId,
                            const QString& fullName,
                            const QString& status,
                            const QString& timeStr,
                            const QString& message,
                            bool isDuplicate,
                            float similarity);

private:
    void updateSidebarActiveState(int activeIndex);
    void refreshNavIcons();
    void syncIndexStats();

    DatabaseManager& m_db;
    AuthManager& m_authManager;
    UserManager& m_userManager;
    AttendanceManager& m_attendanceManager;
    FaceDetector& m_detector;
    FaceRecognizer& m_recognizer;
    AppSettings m_settings;

    QThread m_cameraThread;
    CameraWorker* m_cameraWorker = nullptr;

    QStackedWidget* m_stack = nullptr;
    QVector<QPushButton*> m_navButtons;
    QLabel* m_headerAdminLabel = nullptr;
    QLabel* m_headerModelStatus = nullptr;

    DashboardPage* m_dashboardPage = nullptr;
    RecognitionPage* m_recognitionPage = nullptr;
    RegistrationPage* m_registrationPage = nullptr;
    UserManagementPage* m_userMgmtPage = nullptr;
    AttendanceRecordsPage* m_recordsPage = nullptr;
    ReportsPage* m_reportsPage = nullptr;
    SettingsPage* m_settingsPage = nullptr;

    int m_currentPageIndex = 0;
};

} // namespace fas
