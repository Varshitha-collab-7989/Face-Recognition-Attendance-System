#include "AttendanceRecordsPage.h"

#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>

namespace fas {

AttendanceRecordsPage::AttendanceRecordsPage(AttendanceManager& attendanceManager,
                                             UserManager& userManager,
                                             QWidget* parent)
    : QWidget(parent), m_attendanceManager(attendanceManager), m_userManager(userManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);

    // Header
    auto* header = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* title = new QLabel("Attendance Records", this);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Search, filter, inspect individual histories, and export records to CSV", this);
    sub->setObjectName("pageSubtitle");
    titleCol->addWidget(title);
    titleCol->addWidget(sub);
    header->addLayout(titleCol);
    header->addStretch();

    m_historyBtn = new QPushButton("View User History", this);
    connect(m_historyBtn, &QPushButton::clicked, this, &AttendanceRecordsPage::viewSelectedUserHistory);
    header->addWidget(m_historyBtn);

    m_exportBtn = new QPushButton("Export Filtered CSV", this);
    m_exportBtn->setObjectName("primaryBtn");
    connect(m_exportBtn, &QPushButton::clicked, this, &AttendanceRecordsPage::exportFilteredCsv);
    header->addWidget(m_exportBtn);
    root->addLayout(header);

    // Filter card
    auto* filterCard = new QFrame(this);
    filterCard->setObjectName("card");
    auto* fOuter = new QVBoxLayout(filterCard);
    fOuter->setContentsMargins(14, 12, 14, 12);
    fOuter->setSpacing(10);

    auto* row1 = new QHBoxLayout();
    m_searchEdit = new QLineEdit(filterCard);
    m_searchEdit->setPlaceholderText("Search by name or User ID...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &AttendanceRecordsPage::applyFilters);

    m_deptCombo = new QComboBox(filterCard);
    m_deptCombo->setMinimumWidth(160);
    connect(m_deptCombo, &QComboBox::currentIndexChanged, this, &AttendanceRecordsPage::applyFilters);

    m_statusCombo = new QComboBox(filterCard);
    m_statusCombo->addItems({"All Statuses", "Present", "Late", "Excused"});
    m_statusCombo->setMinimumWidth(130);
    connect(m_statusCombo, &QComboBox::currentIndexChanged, this, &AttendanceRecordsPage::applyFilters);

    row1->addWidget(m_searchEdit, 1);
    row1->addWidget(new QLabel("Dept:", filterCard));
    row1->addWidget(m_deptCombo);
    row1->addWidget(new QLabel("Status:", filterCard));
    row1->addWidget(m_statusCombo);
    fOuter->addLayout(row1);

    auto* row2 = new QHBoxLayout();
    m_dateFilterCheck = new QCheckBox("Filter by date range:", filterCard);
    connect(m_dateFilterCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_startDateEdit->setEnabled(on);
        m_endDateEdit->setEnabled(on);
        applyFilters();
    });

    m_startDateEdit = new QDateEdit(QDate::currentDate().addDays(-7), filterCard);
    m_startDateEdit->setCalendarPopup(true);
    m_startDateEdit->setDisplayFormat("yyyy-MM-dd");
    m_startDateEdit->setEnabled(false);
    connect(m_startDateEdit, &QDateEdit::dateChanged, this, &AttendanceRecordsPage::applyFilters);

    m_endDateEdit = new QDateEdit(QDate::currentDate(), filterCard);
    m_endDateEdit->setCalendarPopup(true);
    m_endDateEdit->setDisplayFormat("yyyy-MM-dd");
    m_endDateEdit->setEnabled(false);
    connect(m_endDateEdit, &QDateEdit::dateChanged, this, &AttendanceRecordsPage::applyFilters);

    auto* resetBtn = new QPushButton("Reset Filters", filterCard);
    connect(resetBtn, &QPushButton::clicked, this, &AttendanceRecordsPage::clearFilters);

    m_countLabel = new QLabel("0 record(s)", filterCard);
    m_countLabel->setObjectName("pageSubtitle");

    row2->addWidget(m_dateFilterCheck);
    row2->addWidget(m_startDateEdit);
    row2->addWidget(new QLabel("to", filterCard));
    row2->addWidget(m_endDateEdit);
    row2->addWidget(resetBtn);
    row2->addStretch();
    row2->addWidget(m_countLabel);
    fOuter->addLayout(row2);

    root->addWidget(filterCard);

    // Records table
    m_table = new QTableWidget(0, 8, this);
    m_table->setHorizontalHeaderLabels({
        "Attendance ID", "User ID", "Full Name", "Department", "Date", "Check-In Time", "Status", "Match Score"
    });
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &AttendanceRecordsPage::viewSelectedUserHistory);
    root->addWidget(m_table, 1);

    refresh();
}

void AttendanceRecordsPage::reloadDepartmentFilter() {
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

void AttendanceRecordsPage::refresh() {
    reloadDepartmentFilter();
    applyFilters();
}

void AttendanceRecordsPage::applyFilters() {
    AttendanceFilter f;
    f.searchText = m_searchEdit->text().trimmed().toStdString();
    if (m_deptCombo->currentIndex() > 0) {
        f.department = m_deptCombo->currentText().toStdString();
    }
    if (m_statusCombo->currentIndex() > 0) {
        f.status = m_statusCombo->currentText().toStdString();
    }
    if (m_dateFilterCheck->isChecked()) {
        f.startDate = m_startDateEdit->date().toString("yyyy-MM-dd").toStdString();
        f.endDate = m_endDateEdit->date().toString("yyyy-MM-dd").toStdString();
    }

    m_currentRecords = m_attendanceManager.queryRecords(f);
    m_countLabel->setText(QString("%1 record(s)").arg(m_currentRecords.size()));
    m_table->setRowCount(static_cast<int>(m_currentRecords.size()));

    for (int i = 0; i < static_cast<int>(m_currentRecords.size()); ++i) {
        const auto& r = m_currentRecords[static_cast<size_t>(i)];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::number(r.attendanceId)));
        m_table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(r.userId)));
        m_table->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(r.fullName)));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(r.department)));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(r.attendanceDate)));
        m_table->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(r.checkInTime)));

        auto* stItem = new QTableWidgetItem(QString::fromStdString(r.status));
        stItem->setForeground(r.status == "Late" ? QColor("#F59E0B") : QColor("#10B981"));
        QFont font = stItem->font();
        font.setBold(true);
        stItem->setFont(font);
        m_table->setItem(i, 6, stItem);

        auto* scoreItem = new QTableWidgetItem(QString::number(r.similarityScore * 100.0, 'f', 1) + "%");
        scoreItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 7, scoreItem);
    }
}

void AttendanceRecordsPage::clearFilters() {
    m_searchEdit->clear();
    m_deptCombo->setCurrentIndex(0);
    m_statusCombo->setCurrentIndex(0);
    m_dateFilterCheck->setChecked(false);
    applyFilters();
}

void AttendanceRecordsPage::exportFilteredCsv() {
    QString defaultName = QString("exports/attendance_%1.csv").arg(QDate::currentDate().toString("yyyy-MM-dd"));
    QString filePath = QFileDialog::getSaveFileName(this, "Export Attendance Records to CSV",
                                                    defaultName, "CSV Files (*.csv)");
    if (filePath.isEmpty()) return;

    auto res = m_attendanceManager.exportToCsv(m_currentRecords, filePath.toStdString());
    if (res.ok) {
        QMessageBox::information(this, "Export Complete", QString::fromStdString(res.message));
    } else {
        QMessageBox::warning(this, "Export Failed", QString::fromStdString(res.message));
    }
}

void AttendanceRecordsPage::viewSelectedUserHistory() {
    int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Select Record", "Please select a record to view that user's full attendance history.");
        return;
    }
    auto* idItem = m_table->item(row, 1);
    auto* nameItem = m_table->item(row, 2);
    if (!idItem || !nameItem) return;

    auto history = m_attendanceManager.getUserHistory(idItem->text().toStdString());

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Attendance History — %1 (%2)").arg(nameItem->text(), idItem->text()));
    dlg.resize(680, 440);

    auto* lay = new QVBoxLayout(&dlg);
    auto* summary = new QLabel(QString("Total recorded check-ins: <b>%1</b>").arg(history.size()), &dlg);
    lay->addWidget(summary);

    auto* table = new QTableWidget(static_cast<int>(history.size()), 5, &dlg);
    table->setHorizontalHeaderLabels({"Date", "Check-In Time", "Status", "Department", "Match Score"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);

    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const auto& r = history[static_cast<size_t>(i)];
        table->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(r.attendanceDate)));
        table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(r.checkInTime)));
        table->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(r.status)));
        table->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(r.department)));
        table->setItem(i, 4, new QTableWidgetItem(QString::number(r.similarityScore * 100.0, 'f', 1) + "%"));
    }
    lay->addWidget(table, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(buttons);

    dlg.exec();
}

} // namespace fas
