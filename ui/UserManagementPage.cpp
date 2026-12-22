#include "UserManagementPage.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>

namespace fas {

namespace {
bool showUserFormDialog(QWidget* parent, const QString& title, UserRecord& user, bool idEditable) {
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(400);

    auto* lay = new QVBoxLayout(&dlg);
    auto* form = new QFormLayout();
    form->setSpacing(10);

    auto* idEdit = new QLineEdit(QString::fromStdString(user.userId), &dlg);
    idEdit->setReadOnly(!idEditable);
    auto* nameEdit = new QLineEdit(QString::fromStdString(user.fullName), &dlg);
    auto* deptEdit = new QLineEdit(QString::fromStdString(user.department), &dlg);
    auto* emailEdit = new QLineEdit(QString::fromStdString(user.email), &dlg);
    auto* phoneEdit = new QLineEdit(QString::fromStdString(user.phone), &dlg);

    form->addRow("User ID *", idEdit);
    form->addRow("Full Name *", nameEdit);
    form->addRow("Department", deptEdit);
    form->addRow("Email", emailEdit);
    form->addRow("Phone", phoneEdit);
    lay->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted) return false;

    user.userId = idEdit->text().trimmed().toStdString();
    user.fullName = nameEdit->text().trimmed().toStdString();
    user.department = deptEdit->text().trimmed().toStdString();
    user.email = emailEdit->text().trimmed().toStdString();
    user.phone = phoneEdit->text().trimmed().toStdString();
    return true;
}
} // namespace

UserManagementPage::UserManagementPage(UserManager& userManager,
                                       FaceRecognizer& recognizer,
                                       QWidget* parent)
    : QWidget(parent), m_userManager(userManager), m_recognizer(recognizer) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);

    // Header
    auto* header = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* title = new QLabel("Manage Users", this);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Add, edit, delete users, re-register face templates, or erase biometric records", this);
    sub->setObjectName("pageSubtitle");
    titleCol->addWidget(title);
    titleCol->addWidget(sub);
    header->addLayout(titleCol);
    header->addStretch();

    auto* addFaceBtn = new QPushButton("+ Register with Face", this);
    addFaceBtn->setObjectName("primaryBtn");
    connect(addFaceBtn, &QPushButton::clicked, this, &UserManagementPage::registerNewUserRequested);
    header->addWidget(addFaceBtn);

    auto* addProfileBtn = new QPushButton("Add Profile Only", this);
    connect(addProfileBtn, &QPushButton::clicked, this, &UserManagementPage::onAddUserClicked);
    header->addWidget(addProfileBtn);
    root->addLayout(header);

    // Filter bar
    auto* filterCard = new QFrame(this);
    filterCard->setObjectName("card");
    auto* fLay = new QHBoxLayout(filterCard);
    fLay->setContentsMargins(14, 12, 14, 12);
    fLay->setSpacing(10);

    m_searchEdit = new QLineEdit(filterCard);
    m_searchEdit->setPlaceholderText("Search by User ID, name, or email...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &UserManagementPage::applyFilters);

    m_deptCombo = new QComboBox(filterCard);
    m_deptCombo->setMinimumWidth(180);
    connect(m_deptCombo, &QComboBox::currentIndexChanged, this, &UserManagementPage::applyFilters);

    m_countLabel = new QLabel("0 users", filterCard);
    m_countLabel->setObjectName("pageSubtitle");

    fLay->addWidget(m_searchEdit, 1);
    fLay->addWidget(new QLabel("Department:", filterCard));
    fLay->addWidget(m_deptCombo);
    fLay->addWidget(m_countLabel);
    root->addWidget(filterCard);

    // Users table
    m_table = new QTableWidget(0, 7, this);
    m_table->setHorizontalHeaderLabels({"User ID", "Full Name", "Department", "Email", "Phone", "Face Samples", "Consent"});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    root->addWidget(m_table, 1);

    // Action row
    auto* actions = new QHBoxLayout();
    m_editBtn = new QPushButton("Edit Details", this);
    m_reRegBtn = new QPushButton("Re-register Face", this);
    m_reRegBtn->setObjectName("primaryBtn");
    m_delBioBtn = new QPushButton("Delete Biometric Data", this);
    m_delBtn = new QPushButton("Delete User", this);
    m_delBtn->setObjectName("dangerBtn");

    connect(m_editBtn, &QPushButton::clicked, this, &UserManagementPage::onEditUserClicked);
    connect(m_reRegBtn, &QPushButton::clicked, this, &UserManagementPage::onReRegisterClicked);
    connect(m_delBioBtn, &QPushButton::clicked, this, &UserManagementPage::onDeleteBiometricsClicked);
    connect(m_delBtn, &QPushButton::clicked, this, &UserManagementPage::onDeleteUserClicked);

    actions->addWidget(m_editBtn);
    actions->addWidget(m_reRegBtn);
    actions->addStretch();
    actions->addWidget(m_delBioBtn);
    actions->addWidget(m_delBtn);
    root->addLayout(actions);

    refresh();
}

void UserManagementPage::reloadDepartmentFilter() {
    QString current = m_deptCombo->currentText();
    m_deptCombo->blockSignals(true);
    m_deptCombo->clear();
    m_deptCombo->addItem("All Departments");
    for (const auto& d : m_userManager.listDepartments()) {
        m_deptCombo->addItem(QString::fromStdString(d));
    }
    int idx = m_deptCombo->findText(current);
    m_deptCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_deptCombo->blockSignals(false);
}

void UserManagementPage::refresh() {
    reloadDepartmentFilter();
    applyFilters();
}

void UserManagementPage::applyFilters() {
    UserFilter filter;
    filter.searchText = m_searchEdit->text().trimmed().toStdString();
    if (m_deptCombo->currentIndex() > 0) {
        filter.department = m_deptCombo->currentText().toStdString();
    }

    auto users = m_userManager.listUsers(filter);
    m_countLabel->setText(QString("%1 user(s)").arg(users.size()));
    m_table->setRowCount(static_cast<int>(users.size()));

    for (int i = 0; i < static_cast<int>(users.size()); ++i) {
        const auto& u = users[static_cast<size_t>(i)];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(u.userId)));
        m_table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(u.fullName)));
        m_table->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(u.department)));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(u.email)));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(u.phone)));

        auto* embItem = new QTableWidgetItem(QString::number(u.embeddingCount));
        embItem->setTextAlignment(Qt::AlignCenter);
        embItem->setForeground(u.embeddingCount > 0 ? QColor("#10B981") : QColor("#94A3B8"));
        m_table->setItem(i, 5, embItem);

        auto* consentItem = new QTableWidgetItem(u.consentGiven ? "Granted" : "None");
        consentItem->setTextAlignment(Qt::AlignCenter);
        consentItem->setForeground(u.consentGiven ? QColor("#10B981") : QColor("#F59E0B"));
        m_table->setItem(i, 6, consentItem);
    }
}

std::optional<UserRecord> UserManagementPage::selectedUser() const {
    int row = m_table->currentRow();
    if (row < 0) return std::nullopt;
    auto* idItem = m_table->item(row, 0);
    if (!idItem) return std::nullopt;
    return m_userManager.getUser(idItem->text().toStdString());
}

void UserManagementPage::onAddUserClicked() {
    UserRecord user;
    if (!showUserFormDialog(this, "Add User Profile", user, true)) return;
    auto res = m_userManager.addUser(user);
    if (!res.ok) {
        QMessageBox::warning(this, "Add User Failed", QString::fromStdString(res.message));
        return;
    }
    refresh();
    emit usersChanged();
}

void UserManagementPage::onEditUserClicked() {
    auto userOpt = selectedUser();
    if (!userOpt) {
        QMessageBox::information(this, "Select User", "Please select a user from the table first.");
        return;
    }
    UserRecord user = *userOpt;
    if (!showUserFormDialog(this, "Edit User Details", user, false)) return;
    auto res = m_userManager.updateUser(user);
    if (!res.ok) {
        QMessageBox::warning(this, "Update Failed", QString::fromStdString(res.message));
        return;
    }

    // Keep cached user metadata in sync with recognition index
    auto embRecords = m_userManager.loadUserEmbeddingsForIndex(user.userId);
    std::vector<std::vector<float>> vectors;
    for (auto& er : embRecords) vectors.push_back(std::move(er.values));
    if (!vectors.empty()) {
        m_recognizer.upsertUser(user, vectors);
    }

    refresh();
    emit usersChanged();
}

void UserManagementPage::onReRegisterClicked() {
    auto userOpt = selectedUser();
    if (!userOpt) {
        QMessageBox::information(this, "Select User", "Please select a user to re-register their facial data.");
        return;
    }
    emit reRegisterRequested(*userOpt);
}

void UserManagementPage::onDeleteBiometricsClicked() {
    auto userOpt = selectedUser();
    if (!userOpt) {
        QMessageBox::information(this, "Select User", "Please select a user first.");
        return;
    }
    auto reply = QMessageBox::question(
        this,
        "Delete Biometric Data",
        QString("Permanently delete all stored facial embeddings for %1 (%2)?\n"
                "Their profile and attendance history will be preserved.")
            .arg(QString::fromStdString(userOpt->fullName), QString::fromStdString(userOpt->userId)),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    auto res = m_userManager.deleteBiometricData(userOpt->userId);
    if (!res.ok) {
        QMessageBox::warning(this, "Error", QString::fromStdString(res.message));
        return;
    }
    m_recognizer.removeUser(userOpt->userId);
    refresh();
    emit usersChanged();
}

void UserManagementPage::onDeleteUserClicked() {
    auto userOpt = selectedUser();
    if (!userOpt) {
        QMessageBox::information(this, "Select User", "Please select a user to delete.");
        return;
    }

    QMessageBox msg(this);
    msg.setWindowTitle("Delete User");
    msg.setIcon(QMessageBox::Warning);
    msg.setText(QString("Delete user %1 (%2)?\nAll attendance records linked to this user will also be removed.")
                    .arg(QString::fromStdString(userOpt->fullName), QString::fromStdString(userOpt->userId)));
    auto* purgeCheck = new QCheckBox("Also permanently erase associated biometric face embeddings", &msg);
    purgeCheck->setChecked(true);
    msg.setCheckBox(purgeCheck);
    msg.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msg.setDefaultButton(QMessageBox::No);

    if (msg.exec() != QMessageBox::Yes) return;

    auto res = m_userManager.deleteUser(userOpt->userId, purgeCheck->isChecked());
    if (!res.ok) {
        QMessageBox::warning(this, "Delete Failed", QString::fromStdString(res.message));
        return;
    }
    m_recognizer.removeUser(userOpt->userId);
    refresh();
    emit usersChanged();
}

} // namespace fas
