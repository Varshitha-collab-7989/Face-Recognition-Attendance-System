#include "LoginDialog.h"
#include "ThemeManager.h"

#include <QFrame>
#include <QVBoxLayout>

namespace fas {

LoginDialog::LoginDialog(AuthManager& authManager, QWidget* parent)
    : QDialog(parent), m_authManager(authManager) {
    m_setupMode = !m_authManager.hasAnyAdmin();

    setWindowTitle(m_setupMode
        ? "Face Attendance System — First-Run Administrator Setup"
        : "Face Attendance System — Administrator Login");
    setFixedSize(440, m_setupMode ? 540 : 450);
    setModal(true);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 28, 28, 28);

    auto* card = new QFrame(this);
    card->setObjectName("card");
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(28, 28, 28, 28);
    layout->setSpacing(12);

    auto* iconLabel = new QLabel(card);
    iconLabel->setObjectName("transparentLabel");
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setPixmap(ThemeManager::navIcon("shield", ThemeManager::accentColor()).pixmap(44, 44));
    layout->addWidget(iconLabel);

    auto* title = new QLabel("Face Attendance System", card);
    title->setObjectName("pageTitle");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto* subtitle = new QLabel(
        m_setupMode
            ? "Create the initial administrator account"
            : "Administrator Sign In • OpenCV YuNet + SFace",
        card);
    subtitle->setObjectName("pageSubtitle");
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitle);

    layout->addSpacing(6);

    auto* userLabel = new QLabel("Username", card);
    userLabel->setObjectName("transparentLabel");
    m_usernameEdit = new QLineEdit(card);
    m_usernameEdit->setPlaceholderText("Enter admin username");
    layout->addWidget(userLabel);
    layout->addWidget(m_usernameEdit);

    auto* passLabel = new QLabel(m_setupMode ? "New Password" : "Password", card);
    passLabel->setObjectName("transparentLabel");
    m_passwordEdit = new QLineEdit(card);
    m_passwordEdit->setPlaceholderText(
        m_setupMode ? "Min 8 chars, upper, lower, and digit" : "Enter password");
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    layout->addWidget(passLabel);
    layout->addWidget(m_passwordEdit);

    if (m_setupMode) {
        auto* confirmLabel = new QLabel("Confirm Password", card);
        confirmLabel->setObjectName("transparentLabel");
        m_confirmPasswordEdit = new QLineEdit(card);
        m_confirmPasswordEdit->setPlaceholderText("Re-enter password");
        m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
        layout->addWidget(confirmLabel);
        layout->addWidget(m_confirmPasswordEdit);
        connect(m_confirmPasswordEdit, &QLineEdit::returnPressed, this, &LoginDialog::attemptSubmit);
    }

    m_showPasswordCheck = new QCheckBox("Show password", card);
    connect(m_showPasswordCheck, &QCheckBox::toggled, this, [this](bool checked) {
        auto mode = checked ? QLineEdit::Normal : QLineEdit::Password;
        m_passwordEdit->setEchoMode(mode);
        if (m_confirmPasswordEdit) {
            m_confirmPasswordEdit->setEchoMode(mode);
        }
    });
    layout->addWidget(m_showPasswordCheck);

    m_errorLabel = new QLabel("", card);
    m_errorLabel->setObjectName("transparentLabel");
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setStyleSheet("color: #EF4444; font-weight: 500; font-size: 12px;");
    m_errorLabel->setVisible(false);
    layout->addWidget(m_errorLabel);

    m_submitBtn = new QPushButton(m_setupMode ? "Create Admin & Continue" : "Sign In", card);
    m_submitBtn->setObjectName("primaryBtn");
    m_submitBtn->setMinimumHeight(40);
    m_submitBtn->setDefault(true);
    connect(m_submitBtn, &QPushButton::clicked, this, &LoginDialog::attemptSubmit);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::attemptSubmit);
    connect(m_usernameEdit, &QLineEdit::returnPressed, this, &LoginDialog::attemptSubmit);
    layout->addWidget(m_submitBtn);

    auto* noteLabel = new QLabel(
        m_setupMode
            ? "Passwords are stored locally using salted PBKDF2-HMAC-SHA256."
            : "Protected by salted PBKDF2-HMAC-SHA256 authentication.",
        card);
    noteLabel->setObjectName("transparentLabel");
    noteLabel->setAlignment(Qt::AlignCenter);
    noteLabel->setWordWrap(true);
    noteLabel->setStyleSheet("color: #94A3B8; font-size: 11px;");
    layout->addWidget(noteLabel);

    outer->addWidget(card);
    m_usernameEdit->setFocus();
}

void LoginDialog::attemptSubmit() {
    m_errorLabel->setVisible(false);
    m_submitBtn->setEnabled(false);

    const std::string username = m_usernameEdit->text().trimmed().toStdString();
    const std::string password = m_passwordEdit->text().toStdString();

    OperationResult res;
    if (m_setupMode) {
        if (m_confirmPasswordEdit && m_passwordEdit->text() != m_confirmPasswordEdit->text()) {
            res = {false, "Passwords do not match."};
        } else {
            res = m_authManager.createAdmin(username, password);
            if (res.ok) {
                res = m_authManager.login(username, password);
            }
        }
    } else {
        res = m_authManager.login(username, password);
    }

    m_submitBtn->setEnabled(true);
    if (res.ok) {
        accept();
    } else {
        m_errorLabel->setText(QString::fromStdString(res.message));
        m_errorLabel->setVisible(true);
        if (!m_setupMode) {
            m_passwordEdit->selectAll();
            m_passwordEdit->setFocus();
        }
    }
}

} // namespace fas
