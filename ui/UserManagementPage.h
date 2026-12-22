#pragma once

#include "FaceRecognizer.h"
#include "UserManager.h"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

namespace fas {

class UserManagementPage : public QWidget {
    Q_OBJECT

public:
    UserManagementPage(UserManager& userManager,
                       FaceRecognizer& recognizer,
                       QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void reRegisterRequested(const UserRecord& user);
    void registerNewUserRequested();
    void usersChanged();

private slots:
    void applyFilters();
    void onAddUserClicked();
    void onEditUserClicked();
    void onDeleteUserClicked();
    void onDeleteBiometricsClicked();
    void onReRegisterClicked();

private:
    std::optional<UserRecord> selectedUser() const;
    void reloadDepartmentFilter();

    UserManager& m_userManager;
    FaceRecognizer& m_recognizer;

    QLineEdit* m_searchEdit = nullptr;
    QComboBox* m_deptCombo = nullptr;
    QLabel* m_countLabel = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_editBtn = nullptr;
    QPushButton* m_reRegBtn = nullptr;
    QPushButton* m_delBioBtn = nullptr;
    QPushButton* m_delBtn = nullptr;
};

} // namespace fas
