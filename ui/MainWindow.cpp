#include "MainWindow.h"
#include "AttendanceRecordsPage.h"
#include "DashboardPage.h"
#include "RecognitionPage.h"
#include "RegistrationPage.h"
#include "ReportsPage.h"
#include "SettingsPage.h"
#include "ThemeManager.h"
#include "UserManagementPage.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QStatusBar>
#include <QStyle>
#include <QVBoxLayout>

namespace fas {

namespace {
constexpr int kPageDashboard    = 0;
constexpr int kPageRecognition  = 1;
constexpr int kPageRegistration = 2;
constexpr int kPageUsers        = 3;
constexpr int kPageRecords      = 4;
constexpr int kPageReports      = 5;
constexpr int kPageSettings     = 6;

const char* kNavIcons[] = {
    "dashboard", "camera", "user-plus", "users", "list", "chart", "settings"
};
const char* kNavLabels[] = {
    "  Dashboard",
    "  Live Face Recognition",
    "  Register User",
    "  Manage Users",
    "  Attendance Records",
    "  Reports",
    "  Settings"
};
} // namespace

MainWindow::MainWindow(DatabaseManager& db,
                       AuthManager& authManager,
                       UserManager& userManager,
                       AttendanceManager& attendanceManager,
                       FaceDetector& detector,
                       FaceRecognizer& recognizer,
                       const AppSettings& initialSettings,
                       QWidget* parent)
    : QMainWindow(parent),
      m_db(db),
      m_authManager(authManager),
      m_userManager(userManager),
      m_attendanceManager(attendanceManager),
      m_detector(detector),
      m_recognizer(recognizer),
      m_settings(initialSettings) {
    setWindowTitle("Face Attendance System — YuNet + SFace");
    resize(1280, 780);
    setMinimumSize(1024, 680);

    // Register metatypes for queued cross-thread signals
    qRegisterMetaType<CameraMode>("fas::CameraMode");
    qRegisterMetaType<CameraMode>("CameraMode");
    qRegisterMetaType<QVector<float>>("QVector<float>");

    // Create background camera & recognition worker thread
    m_cameraWorker = new CameraWorker(m_detector, m_recognizer, m_attendanceManager);
    m_cameraWorker->setSettings(m_settings);
    m_cameraWorker->moveToThread(&m_cameraThread);
    connect(&m_cameraThread, &QThread::finished, m_cameraWorker, &QObject::deleteLater);

    connect(this, &MainWindow::workerStartStream, m_cameraWorker, &CameraWorker::startStream);
    connect(this, &MainWindow::workerStopStream, m_cameraWorker, &CameraWorker::stopStream);
    connect(this, &MainWindow::workerCaptureSample, m_cameraWorker, &CameraWorker::requestSampleCapture);
    connect(this, &MainWindow::workerUpdateThreshold, m_cameraWorker, &CameraWorker::updateRecognitionThreshold);
    connect(this, &MainWindow::workerUpdateLiveness, m_cameraWorker, &CameraWorker::updateLivenessEnabled);
    connect(this, &MainWindow::workerUpdateLateCutoff, m_cameraWorker, &CameraWorker::updateLateCutoff);

    m_cameraThread.start();

    // Main layout shell
    auto* central = new QWidget(this);
    auto* shell = new QHBoxLayout(central);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);

    // Sidebar
    auto* sidebar = new QFrame(central);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(242);
    auto* sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(14, 18, 14, 16);
    sideLay->setSpacing(6);

    auto* brandRow = new QHBoxLayout();
    auto* brandIcon = new QLabel(sidebar);
    brandIcon->setObjectName("transparentLabel");
    brandIcon->setPixmap(ThemeManager::navIcon("shield", ThemeManager::accentColor()).pixmap(28, 28));
    auto* brandTextCol = new QVBoxLayout();
    brandTextCol->setSpacing(0);
    auto* brandTitle = new QLabel("FaceAttend", sidebar);
    brandTitle->setObjectName("brandTitle");
    auto* brandSub = new QLabel("C++17 • OpenCV • Qt 6", sidebar);
    brandSub->setObjectName("brandSubtitle");
    brandTextCol->addWidget(brandTitle);
    brandTextCol->addWidget(brandSub);
    brandRow->addWidget(brandIcon);
    brandRow->addLayout(brandTextCol, 1);
    sideLay->addLayout(brandRow);
    sideLay->addSpacing(18);

    for (int i = 0; i < 7; ++i) {
        auto* btn = new QPushButton(kNavLabels[i], sidebar);
        btn->setObjectName("navButton");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setIconSize(QSize(18, 18));
        btn->setProperty("active", i == 0);
        connect(btn, &QPushButton::clicked, this, [this, i]() { navigateTo(i); });
        m_navButtons.push_back(btn);
        sideLay->addWidget(btn);
    }

    sideLay->addStretch();

    auto* logoutBtn = new QPushButton("  Logout", sidebar);
    logoutBtn->setObjectName("navLogout");
    logoutBtn->setCursor(Qt::PointingHandCursor);
    logoutBtn->setIcon(ThemeManager::navIcon("logout", ThemeManager::dangerColor()));
    logoutBtn->setIconSize(QSize(18, 18));
    connect(logoutBtn, &QPushButton::clicked, this, [this]() {
        emit workerStopStream();
        if (m_recognitionPage) m_recognitionPage->stopRecognition();
        if (m_registrationPage) m_registrationPage->stopCameraIfActive();
        emit logoutRequested();
    });
    sideLay->addWidget(logoutBtn);
    shell->addWidget(sidebar);

    // Right area: top bar + stacked pages
    auto* rightCol = new QVBoxLayout();
    rightCol->setContentsMargins(0, 0, 0, 0);
    rightCol->setSpacing(0);

    auto* topBar = new QFrame(central);
    topBar->setObjectName("topHeader");
    topBar->setFixedHeight(50);
    auto* topLay = new QHBoxLayout(topBar);
    topLay->setContentsMargins(24, 0, 24, 0);

    bool modelsReady = m_detector.isLoaded() && m_recognizer.isLoaded();
    m_headerModelStatus = new QLabel(
        modelsReady ? "Models: YuNet + SFace Ready" : "Models: Missing ONNX files (check Settings)",
        topBar);
    m_headerModelStatus->setObjectName("transparentLabel");
    m_headerModelStatus->setStyleSheet(modelsReady
        ? "color: #10B981; font-size: 12px; font-weight: 600;"
        : "color: #EF4444; font-size: 12px; font-weight: 600;");

    std::string adminName = m_authManager.currentAdmin() ? m_authManager.currentAdmin()->username : "admin";
    m_headerAdminLabel = new QLabel(QString("Signed in as: %1").arg(QString::fromStdString(adminName)), topBar);
    m_headerAdminLabel->setObjectName("pageSubtitle");

    auto* themeToggleBtn = new QPushButton("Toggle Theme", topBar);
    themeToggleBtn->setFixedHeight(30);
    connect(themeToggleBtn, &QPushButton::clicked, this, [this]() {
        QString next = (ThemeManager::currentTheme() == AppTheme::Dark) ? "light" : "dark";
        m_settings.theme = next.toStdString();
        m_db.setSetting("theme", m_settings.theme);
        applyTheme(next);
        if (m_settingsPage) m_settingsPage->loadFromSettings(m_settings);
    });

    topLay->addWidget(m_headerModelStatus);
    topLay->addStretch();
    topLay->addWidget(m_headerAdminLabel);
    topLay->addSpacing(12);
    topLay->addWidget(themeToggleBtn);
    rightCol->addWidget(topBar);

    // Pages
    m_stack = new QStackedWidget(central);
    m_dashboardPage = new DashboardPage(m_attendanceManager, m_stack);
    m_recognitionPage = new RecognitionPage(m_stack);
    m_registrationPage = new RegistrationPage(m_userManager, m_recognizer, m_stack);
    m_userMgmtPage = new UserManagementPage(m_userManager, m_recognizer, m_stack);
    m_recordsPage = new AttendanceRecordsPage(m_attendanceManager, m_userManager, m_stack);
    m_reportsPage = new ReportsPage(m_attendanceManager, m_stack);
    m_settingsPage = new SettingsPage(m_db, m_authManager, m_detector, m_recognizer, m_settings, m_stack);

    m_recognitionPage->setCameraIndex(m_settings.cameraIndex);
    m_registrationPage->setCameraIndex(m_settings.cameraIndex);

    m_stack->addWidget(m_dashboardPage);    // 0
    m_stack->addWidget(m_recognitionPage);  // 1
    m_stack->addWidget(m_registrationPage); // 2
    m_stack->addWidget(m_userMgmtPage);     // 3
    m_stack->addWidget(m_recordsPage);      // 4
    m_stack->addWidget(m_reportsPage);      // 5
    m_stack->addWidget(m_settingsPage);     // 6
    rightCol->addWidget(m_stack, 1);

    shell->addLayout(rightCol, 1);
    setCentralWidget(central);

    // Wire Dashboard shortcuts
    connect(m_dashboardPage, &DashboardPage::openLiveRecognitionRequested, this, [this]() {
        navigateTo(kPageRecognition);
    });
    connect(m_dashboardPage, &DashboardPage::openRegisterUserRequested, this, [this]() {
        navigateTo(kPageRegistration);
    });

    // Wire Recognition page <-> worker
    connect(m_recognitionPage, &RecognitionPage::startRequested, this, [this](int camIdx) {
        emit workerStartStream(camIdx, CameraMode::Recognition);
    });
    connect(m_recognitionPage, &RecognitionPage::stopRequested, this, [this]() {
        emit workerStopStream();
    });
    connect(m_cameraWorker, &CameraWorker::frameReady, this,
            [this](const QImage& frame, int count, const QString& summary, double fps, double latencyMs) {
                if (m_currentPageIndex == kPageRecognition) {
                    m_recognitionPage->onFrameReady(frame, count, summary, fps, latencyMs);
                } else if (m_currentPageIndex == kPageRegistration) {
                    m_registrationPage->onFrameReady(frame, count, summary, fps, latencyMs);
                }
            });
    connect(m_cameraWorker, &CameraWorker::cameraStatusChanged, this,
            [this](bool connected, const QString& message) {
                if (m_currentPageIndex == kPageRecognition) {
                    m_recognitionPage->onCameraStatusChanged(connected, message);
                } else if (m_currentPageIndex == kPageRegistration) {
                    m_registrationPage->onCameraStatusChanged(connected, message);
                }
            });
    connect(m_cameraWorker, &CameraWorker::attendanceEvent,
            this, &MainWindow::onAttendanceMarked);

    // Wire Registration page <-> worker
    connect(m_registrationPage, &RegistrationPage::startCaptureCameraRequested, this, [this](int camIdx) {
        emit workerStartStream(camIdx, CameraMode::Registration);
    });
    connect(m_registrationPage, &RegistrationPage::stopCameraRequested, this, [this]() {
        emit workerStopStream();
    });
    connect(m_registrationPage, &RegistrationPage::captureSampleRequested, this, [this]() {
        emit workerCaptureSample();
    });
    connect(m_cameraWorker, &CameraWorker::registrationQualityUpdate,
            m_registrationPage, &RegistrationPage::onRegistrationQualityUpdate);
    connect(m_cameraWorker, &CameraWorker::sampleCaptured,
            m_registrationPage, &RegistrationPage::onSampleCaptured);
    connect(m_cameraWorker, &CameraWorker::captureRejected,
            m_registrationPage, &RegistrationPage::onCaptureRejected);
    connect(m_registrationPage, &RegistrationPage::userRegisteredOrUpdated,
            this, [this](const QString&) { onUsersChanged(); });

    // Wire User Management
    connect(m_userMgmtPage, &UserManagementPage::registerNewUserRequested, this, [this]() {
        m_registrationPage->resetForm();
        navigateTo(kPageRegistration);
    });
    connect(m_userMgmtPage, &UserManagementPage::reRegisterRequested, this, [this](const UserRecord& user) {
        m_registrationPage->prepareForReRegistration(user);
        navigateTo(kPageRegistration);
    });
    connect(m_userMgmtPage, &UserManagementPage::usersChanged, this, &MainWindow::onUsersChanged);

    // Wire Settings
    connect(m_settingsPage, &SettingsPage::settingsChanged, this, &MainWindow::onSettingsUpdated);
    connect(m_settingsPage, &SettingsPage::themeChangeRequested, this, &MainWindow::applyTheme);

    refreshNavIcons();
    syncIndexStats();
    statusBar()->showMessage("Ready");
}

MainWindow::~MainWindow() {
    emit workerStopStream();
    m_cameraThread.quit();
    m_cameraThread.wait(3000);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    emit workerStopStream();
    m_cameraThread.quit();
    m_cameraThread.wait(3000);
    event->accept();
}

void MainWindow::navigateTo(int pageIndex) {
    if (pageIndex < 0 || pageIndex >= m_stack->count()) return;

    // Release webcam cleanly when leaving a camera page
    if (m_currentPageIndex == kPageRecognition && pageIndex != kPageRecognition) {
        if (m_recognitionPage->isStreaming()) {
            m_recognitionPage->stopRecognition();
        }
    } else if (m_currentPageIndex == kPageRegistration && pageIndex != kPageRegistration) {
        m_registrationPage->stopCameraIfActive();
    }

    m_currentPageIndex = pageIndex;
    m_stack->setCurrentIndex(pageIndex);
    updateSidebarActiveState(pageIndex);
    m_authManager.touchSession();

    // Refresh live data for target page
    if (pageIndex == kPageDashboard) {
        m_dashboardPage->refresh();
    } else if (pageIndex == kPageRecognition) {
        syncIndexStats();
    } else if (pageIndex == kPageUsers) {
        m_userMgmtPage->refresh();
    } else if (pageIndex == kPageRecords) {
        m_recordsPage->refresh();
    } else if (pageIndex == kPageReports) {
        m_reportsPage->refresh();
    } else if (pageIndex == kPageSettings) {
        m_settingsPage->refreshSystemStatus();
    }
}

void MainWindow::updateSidebarActiveState(int activeIndex) {
    for (int i = 0; i < m_navButtons.size(); ++i) {
        m_navButtons[i]->setProperty("active", i == activeIndex);
        m_navButtons[i]->style()->unpolish(m_navButtons[i]);
        m_navButtons[i]->style()->polish(m_navButtons[i]);
    }
    refreshNavIcons();
}

void MainWindow::refreshNavIcons() {
    QColor muted = ThemeManager::textMuted(ThemeManager::currentTheme());
    for (int i = 0; i < m_navButtons.size(); ++i) {
        bool active = (i == m_currentPageIndex);
        m_navButtons[i]->setIcon(ThemeManager::navIcon(kNavIcons[i], active ? Qt::white : muted));
    }
}

void MainWindow::applyTheme(const QString& themeName) {
    AppTheme theme = (themeName == "light") ? AppTheme::Light : AppTheme::Dark;
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance())) {
        ThemeManager::applyTheme(*app, theme);
    }
    refreshNavIcons();
    m_dashboardPage->updateChartTheme();
    m_reportsPage->refresh();
}

void MainWindow::onSettingsUpdated(const AppSettings& s) {
    m_settings = s;
    m_recognitionPage->setCameraIndex(s.cameraIndex);
    m_registrationPage->setCameraIndex(s.cameraIndex);
    emit workerUpdateThreshold(s.recognitionThreshold);
    emit workerUpdateLiveness(s.livenessCheckEnabled, s.livenessMinSharpness);
    emit workerUpdateLateCutoff(QString::fromStdString(s.lateCutoffTime));
    statusBar()->showMessage("Settings updated", 3000);
}

void MainWindow::onUsersChanged() {
    syncIndexStats();
    m_dashboardPage->refresh();
    m_userMgmtPage->refresh();
    m_reportsPage->refresh();
    m_settingsPage->refreshSystemStatus();
}

void MainWindow::onAttendanceMarked(const QString& userId,
                                    const QString& fullName,
                                    const QString& status,
                                    const QString& timeStr,
                                    const QString& message,
                                    bool isDuplicate,
                                    float similarity) {
    m_recognitionPage->onAttendanceEvent(userId, fullName, status, timeStr, message, isDuplicate, similarity);
    if (!isDuplicate) {
        statusBar()->showMessage(QString("Attendance marked: %1 (%2) — %3")
                                     .arg(fullName, userId, status), 5000);
        m_dashboardPage->refresh();
    }
}

void MainWindow::syncIndexStats() {
    m_recognitionPage->setIndexedStats(
        static_cast<int>(m_recognizer.indexedUserCount()),
        static_cast<int>(m_recognizer.indexedEmbeddingCount())
    );
}

} // namespace fas
