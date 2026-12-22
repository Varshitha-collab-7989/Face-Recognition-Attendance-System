#pragma once

#include "AttendanceManager.h"

#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>
#include <QtCharts/QChartView>

namespace fas {

class ReportsPage : public QWidget {
    Q_OBJECT

public:
    explicit ReportsPage(AttendanceManager& attendanceManager, QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void exportTodayReport();
    void exportAbsentList();

private:
    AttendanceManager& m_attendanceManager;
    QChartView* m_deptChartView = nullptr;
    QChartView* m_todayPieView = nullptr;
    QTableWidget* m_deptTable = nullptr;
    QTableWidget* m_absentTable = nullptr;
    QLabel* m_summaryLabel = nullptr;
};

} // namespace fas
