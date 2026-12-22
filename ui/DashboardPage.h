#pragma once

#include "AttendanceManager.h"

#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>
#include <QtCharts/QChartView>

namespace fas {

class DashboardPage : public QWidget {
    Q_OBJECT

public:
    explicit DashboardPage(AttendanceManager& attendanceManager, QWidget* parent = nullptr);

public slots:
    void refresh();
    void updateChartTheme();

signals:
    void openLiveRecognitionRequested();
    void openRegisterUserRequested();

private:
    QWidget* createKpiCard(const QString& title,
                           const QString& accentHex,
                           QLabel*& outValueLabel,
                           QLabel*& outSubLabel);

    AttendanceManager& m_attendanceManager;

    QLabel* m_totalUsersVal = nullptr;
    QLabel* m_totalUsersSub = nullptr;
    QLabel* m_presentVal = nullptr;
    QLabel* m_presentSub = nullptr;
    QLabel* m_absentVal = nullptr;
    QLabel* m_absentSub = nullptr;
    QLabel* m_rateVal = nullptr;
    QLabel* m_rateSub = nullptr;

    QChartView* m_dailyChartView = nullptr;
    QChartView* m_monthlyChartView = nullptr;
    QTableWidget* m_recentTable = nullptr;
    QPushButton* m_refreshBtn = nullptr;
};

} // namespace fas
