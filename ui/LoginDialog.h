#pragma once

#include "AuthManager.h"

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace fas {

class LoginDialog : public QDialog {
    Q_OBJECT

public:
    explicit LoginDialog(AuthManager& authManager, QWidget* parent = nullptr);

private slots:
    void attemptSubmit();

private:
    AuthManager& m_authManager;
    bool m_setupMode = false;
    QLineEdit* m_usernameEdit = nullptr;
    QLineEdit* m_passwordEdit = nullptr;
    QLineEdit* m_confirmPasswordEdit = nullptr;
    QCheckBox* m_showPasswordCheck = nullptr;
    QLabel* m_errorLabel = nullptr;
    QPushButton* m_submitBtn = nullptr;
};

} // namespace fas
