#include "DatabaseManager.h"
#include "FaceDetector.h"
#include "FaceRecognizer.h"
#include "RegistrationPage.h"
#include "Security.h"
#include "UserManager.h"

#include <QApplication>
#include <QCheckBox>
#include <QImage>
#include <QLineEdit>
#include <QPushButton>
#include <QVector>

#include <filesystem>
#include <iostream>
#include <string>

#include <opencv2/imgproc.hpp>

using namespace fas;

namespace {
int g_passed = 0;
int g_failed = 0;

void check(bool cond, const std::string& label) {
    if (cond) {
        ++g_passed;
        std::cout << "  [PASS] " << label << '\n';
    } else {
        ++g_failed;
        std::cerr << "  [FAIL] " << label << '\n';
    }
}

QPushButton* findButtonByText(QWidget* root, const QString& text) {
    for (auto* btn : root->findChildren<QPushButton*>()) {
        if (btn->text() == text) return btn;
    }
    return nullptr;
}
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    std::cout << "========================================================\n";
    std::cout << "  RegistrationPage Save Button Integration Test (Qt 6)\n";
    std::cout << "========================================================\n";

    namespace fs = std::filesystem;
    fs::path tempDir = fs::temp_directory_path() / "fas_reg_ui_test";
    std::error_code ec;
    fs::remove_all(tempDir, ec);
    fs::create_directories(tempDir, ec);

    DatabaseManager db;
    check(db.open((tempDir / "reg_ui.db").string()), "Open temp SQLite DB");

    std::vector<uint8_t> masterKey = Security::loadOrCreateMasterKey((tempDir / "reg_ui.key").string());
    UserManager userMgr(db, masterKey);
    FaceRecognizer recognizer;
    FaceDetector detector;

    bool yunetOk = detector.loadModel("models/yunet.onnx");
    bool sfaceOk = recognizer.loadModel("models/sface.onnx");
    check(yunetOk && sfaceOk, "Load official YuNet & SFace ONNX models");

    // Extract a real 128-dim SFace embedding via FaceRecognizer::extractEmbedding
    cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(180, 180, 180));
    cv::ellipse(frame, cv::Point(320, 240), cv::Size(90, 120), 0, 0, 360, cv::Scalar(140, 165, 210), -1);
    cv::circle(frame, cv::Point(285, 210), 12, cv::Scalar(40, 40, 40), -1);
    cv::circle(frame, cv::Point(355, 210), 12, cv::Scalar(40, 40, 40), -1);
    cv::circle(frame, cv::Point(320, 250), 8, cv::Scalar(110, 120, 160), -1);
    cv::ellipse(frame, cv::Point(320, 290), cv::Size(30, 10), 0, 0, 180, cv::Scalar(80, 80, 170), -1);

    DetectedFace face;
    face.box = cv::Rect2f(230, 120, 180, 240);
    face.confidence = 0.95f;
    float rowData[15] = {
        230.f, 120.f, 180.f, 240.f,
        285.f, 210.f, 355.f, 210.f, 320.f, 250.f, 295.f, 290.f, 345.f, 290.f,
        0.95f
    };
    face.rawDetectionRow = cv::Mat(1, 15, CV_32F, rowData).clone();

    auto realEmb = recognizer.extractEmbedding(frame, face);
    check(realEmb.size() == FaceRecognizer::kEmbeddingDim, "Extract real 128-dim SFace embedding");

    QVector<float> qEmb;
    qEmb.reserve(static_cast<int>(realEmb.size()));
    for (float v : realEmb) qEmb.push_back(v);

    // Instantiate real RegistrationPage
    RegistrationPage page(userMgr, recognizer);
    page.setInteractiveDialogs(false);

    QString emittedUserId;
    int emitCount = 0;
    QObject::connect(&page, &RegistrationPage::userRegisteredOrUpdated,
                     [&](const QString& uid) {
                         emittedUserId = uid;
                         ++emitCount;
                     });

    auto* saveBtn = findButtonByText(&page, "Save User & Biometrics");
    check(saveBtn != nullptr, "Save User & Biometrics button exists");
    check(saveBtn && saveBtn->isEnabled(), "Save button is clickable (never silently disabled)");

    auto lineEdits = page.findChildren<QLineEdit*>();
    QLineEdit* idEdit = nullptr;
    QLineEdit* nameEdit = nullptr;
    QLineEdit* deptEdit = nullptr;
    QLineEdit* emailEdit = nullptr;
    QLineEdit* phoneEdit = nullptr;
    for (auto* le : lineEdits) {
        const QString ph = le->placeholderText();
        if (ph.contains("EMP-1001")) idEdit = le;
        else if (ph.contains("Full legal name")) nameEdit = le;
        else if (ph.contains("Engineering")) deptEdit = le;
        else if (ph.contains("organization.com")) emailEdit = le;
        else if (ph.contains("555")) phoneEdit = le;
    }
    auto* consentCheck = page.findChild<QCheckBox*>();
    check(idEdit && nameEdit && deptEdit && emailEdit && phoneEdit && consentCheck,
          "Located all RegistrationPage form fields and consent checkbox");

    // 1. Clicking Save on empty form must show explicit validation error and save 0 rows
    saveBtn->click();
    check(page.lastMessageTitle() == "Incomplete Registration",
          "Empty form click triggers explicit Incomplete Registration feedback");
    check(page.lastMessageText().contains("User ID") &&
          page.lastMessageText().contains("Full Name") &&
          page.lastMessageText().contains("consent", Qt::CaseInsensitive) &&
          page.lastMessageText().contains("face sample", Qt::CaseInsensitive),
          "Validation message lists every missing requirement");
    check(userMgr.totalUserCount() == 0, "Zero users inserted on empty form");

    // 2. Invalid embedding dimension must be rejected cleanly
    QImage dummyThumb(112, 112, QImage::Format_RGB888);
    dummyThumb.fill(Qt::darkGray);
    QVector<float> badEmb(10, 0.1f);
    page.onSampleCaptured(dummyThumb, badEmb, 0.80, "Test");
    check(page.capturedSampleCount() == 0, "Invalid embedding dimension rejected loudly");

    // 3. Valid user details + real SFace samples WITHOUT consent must be rejected
    idEdit->setText("EMP-UI-101");
    nameEdit->setText("Jane Doe");
    deptEdit->setText("Engineering");
    emailEdit->setText("jane@example.com");
    phoneEdit->setText("+1 555 9000");
    page.onSampleCaptured(dummyThumb, qEmb, 0.85, "Good quality");
    page.onSampleCaptured(dummyThumb, qEmb, 0.90, "Excellent quality");
    check(page.capturedSampleCount() == 2, "Two valid 128-dim SFace samples captured");

    consentCheck->setChecked(false);
    saveBtn->click();
    check(page.lastMessageTitle() == "Incomplete Registration" &&
          page.lastMessageText().contains("consent", Qt::CaseInsensitive),
          "Unchecked consent blocks save with explicit warning");
    check(userMgr.totalUserCount() == 0, "Zero users inserted without consent");

    // 4. Valid user details + consent + 2 real SFace embeddings -> MUST save & index immediately
    consentCheck->setChecked(true);
    saveBtn->click();
    check(page.lastMessageTitle() == "Registration Successful",
          "Valid Save click succeeds with Registration Successful message");
    check(emitCount == 1 && emittedUserId == "EMP-UI-101",
          "userRegisteredOrUpdated signal emitted for EMP-UI-101");

    auto saved = userMgr.getUser("EMP-UI-101");
    check(saved.has_value() && saved->fullName == "Jane Doe" &&
          saved->department == "Engineering" && saved->consentGiven &&
          saved->embeddingCount == 2,
          "SQLite persisted user profile, consent_given=1, and 2 encrypted embeddings");

    auto indexedEmbeddings = userMgr.loadAllEmbeddingsForIndex();
    check(indexedEmbeddings.size() == 2 &&
          FaceRecognizer::cosineSimilarity(indexedEmbeddings[0].values, realEmb) > 0.99999f,
          "AES-256-GCM decrypted embedding matches original 128-dim SFace vector");

    check(recognizer.indexedUserCount() == 1 && recognizer.indexedEmbeddingCount() == 2,
          "Recognition index updated immediately after Save");
    auto match = recognizer.identify(realEmb);
    check(match.matched && match.userId == "EMP-UI-101",
          "Live recognition index immediately recognizes newly registered user");

    // 5. Duplicate User ID registration rejected cleanly
    idEdit->setText("EMP-UI-101");
    nameEdit->setText("Jane Duplicate");
    consentCheck->setChecked(true);
    page.onSampleCaptured(dummyThumb, qEmb, 0.88, "Good quality");
    saveBtn->click();
    check(page.lastMessageTitle() == "Registration Error" &&
          page.lastMessageText().contains("already registered", Qt::CaseInsensitive),
          "Duplicate User ID rejected with clear error message");
    check(userMgr.totalUserCount() == 1, "No duplicate user row created");

    // 6. Re-registration mode enforces consent too
    page.prepareForReRegistration(*saved);
    consentCheck->setChecked(false);
    page.onSampleCaptured(dummyThumb, qEmb, 0.92, "Excellent quality");
    saveBtn->click();
    check(page.lastMessageTitle() == "Incomplete Registration",
          "Re-registration without consent blocked with warning");

    consentCheck->setChecked(true);
    saveBtn->click();
    check(page.lastMessageTitle() == "Registration Successful" && emitCount == 2,
          "Re-registration with consent succeeds and emits update signal");

    auto afterReReg = userMgr.getUser("EMP-UI-101");
    check(afterReReg.has_value() && afterReReg->embeddingCount == 1,
          "Re-registration replaced old embeddings with 1 new encrypted template");

    db.close();
    fs::remove_all(tempDir, ec);

    std::cout << "\n========================================================\n";
    std::cout << "  Results: " << g_passed << " passed, " << g_failed << " failed\n";
    std::cout << "========================================================\n";
    return g_failed == 0 ? 0 : 1;
}
