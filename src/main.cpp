#include "AttendanceManager.h"
#include "AuthManager.h"
#include "DatabaseManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "Logger.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "Security.h"
#include "ThemeManager.h"
#include "UserManager.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>

#include <cstdlib>
#include <filesystem>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Face Attendance System");
    app.setOrganizationName("FaceAttendanceSystem");

    // Ensure working directory resolves assets reliably when launched directly
    const std::string appDir = QCoreApplication::applicationDirPath().toStdString();
    const std::string dataDir = appDir + "/data";
    const std::string logsDir = appDir + "/logs";
    std::filesystem::create_directories(dataDir);
    std::filesystem::create_directories(logsDir);
    std::filesystem::create_directories(appDir + "/exports");

    fas::Logger::instance().initialize(logsDir + "/application.log");
    fas::Logger::info("App", "Starting Face Recognition-Based Attendance Marking System...");

    // Initialize SQLite database
    fas::DatabaseManager db;
    const std::string dbPath = dataDir + "/attendance.db";
    const std::string schemaPath = appDir + "/database/schema.sql";
    if (!db.open(dbPath, schemaPath)) {
        QMessageBox::critical(nullptr, "Database Error",
                              QString("Failed to initialize SQLite database:\n%1")
                                  .arg(QString::fromStdString(db.lastError())));
        return 1;
    }

    // Load settings & apply saved theme
    fas::AppSettings settings = db.loadSettings();
    fas::ThemeManager::applyTheme(
        app,
        settings.theme == "light" ? fas::AppTheme::Light : fas::AppTheme::Dark
    );

    // Load or generate AES-256-GCM biometric encryption master key
    std::vector<uint8_t> masterKey = fas::Security::loadOrCreateMasterKey(dataDir + "/.keystore.key");

    // Initialize core managers
    fas::AuthManager authManager(db);
    // Optional headless bootstrap via environment variables only (no hardcoded default password).
    // When no admin exists and env vars are unset, LoginDialog presents first-run account setup.
    if (!authManager.hasAnyAdmin()) {
        const char* envUser = std::getenv("FAS_ADMIN_USER");
        const char* envPass = std::getenv("FAS_ADMIN_PASSWORD");
        if (envUser && envPass && envUser[0] != '\0' && envPass[0] != '\0') {
            authManager.ensureDefaultAdmin(envUser, envPass);
        }
    }

    fas::UserManager userManager(db, masterKey);
    fas::AttendanceManager attendanceManager(db);

    // Load ONNX models (YuNet + SFace)
    fas::FaceDetector detector;
    fas::FaceRecognizer recognizer;

    std::string yunetPath = fas::FaceDetector::resolveModelPath(
        appDir + "/" + settings.yunetModelPath, "yunet.onnx");
    std::string sfacePath = fas::FaceDetector::resolveModelPath(
        appDir + "/" + settings.sfaceModelPath, "sface.onnx");

    bool yunetOk = detector.loadModel(yunetPath,
                                      static_cast<float>(settings.detectionScoreThreshold),
                                      static_cast<float>(settings.nmsThreshold));
    bool sfaceOk = recognizer.loadModel(sfacePath);
    recognizer.setThreshold(settings.recognitionThreshold);

    if (!yunetOk || !sfaceOk) {
        fas::Logger::warning("App", "One or more ONNX models failed to load at startup.");
        QMessageBox::warning(
            nullptr,
            "Model Files Notice",
            QString("Some OpenCV ONNX models could not be loaded:\n\n"
                    "• YuNet: %1\n• SFace: %2\n\n"
                    "Run scripts/download_models.ps1 (or .sh) to fetch the official OpenCV Zoo models "
                    "into the models/ directory.")
                .arg(yunetOk ? "Loaded" : QString::fromStdString(detector.lastError()))
                .arg(sfaceOk ? "Loaded" : QString::fromStdString(recognizer.lastError()))
        );
    }

    // Build fast in-memory cosine similarity index once at startup
    recognizer.rebuildIndex(userManager.listUsers(), userManager.loadAllEmbeddingsForIndex());

    // Admin authentication loop (supports logout & re-login cleanly)
    while (true) {
        fas::LoginDialog login(authManager);
        if (login.exec() != QDialog::Accepted) {
            break;
        }

        bool loggedOut = false;
        {
            fas::MainWindow mainWindow(db, authManager, userManager, attendanceManager,
                                       detector, recognizer, settings);
            QObject::connect(&mainWindow, &fas::MainWindow::logoutRequested, [&]() {
                loggedOut = true;
                authManager.logout();
                mainWindow.close();
            });
            mainWindow.show();
            app.exec();
        }

        settings = db.loadSettings();
        if (!loggedOut) {
            break;
        }
    }

    authManager.logout();
    fas::Logger::info("App", "Application exited cleanly.");
    return 0;
}
