#pragma once

#include "AttendanceManager.h"
#include "UserManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

#include <vector>

namespace fas {

class AttendanceRecordsPage : public QWidget {
    Q_OBJECT

public:
    AttendanceRecordsPage(AttendanceManager& attendanceManager,
                          UserManager& userManager,
                          QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void applyFilters();
    void clearFilters();
    void exportFilteredCsv();
    void viewSelectedUserHistory();

private:
    void reloadDepartmentFilter();

    AttendanceManager& m_attendanceManager;
    UserManager& m_userManager;

    QLineEdit* m_searchEdit = nullptr;
    QCheckBox* m_dateFilterCheck = nullptr;
    QDateEdit* m_startDateEdit = nullptr;
    QDateEdit* m_endDateEdit = nullptr;
    QComboBox* m_deptCombo = nullptr;
    QComboBox* m_statusCombo = nullptr;
    QLabel* m_countLabel = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_historyBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;

    std::vector<AttendanceRecord> m_currentRecords;
};

} // namespace fas
