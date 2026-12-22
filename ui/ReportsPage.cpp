#include "ReportsPage.h"
#include "Security.h"
#include "ThemeManager.h"

#include <QDate>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <QtCharts/QValueAxis>

#include <fstream>

namespace fas {

ReportsPage::ReportsPage(AttendanceManager& attendanceManager, QWidget* parent)
    : QWidget(parent), m_attendanceManager(attendanceManager) {
    auto* mainLay = new QVBoxLayout(this);
    mainLay->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    auto* root = new QVBoxLayout(container);
    root->setContentsMargins(24, 20, 24, 24);
    root->setSpacing(16);

    auto* header = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* title = new QLabel("Reports & Analytics", container);
    title->setObjectName("pageTitle");
    m_summaryLabel = new QLabel("Department performance and daily absence overview", container);
    m_summaryLabel->setObjectName("pageSubtitle");
    titleCol->addWidget(title);
    titleCol->addWidget(m_summaryLabel);
    header->addLayout(titleCol);
    header->addStretch();

    auto* exportTodayBtn = new QPushButton("Export Today's CSV", container);
    exportTodayBtn->setObjectName("primaryBtn");
    connect(exportTodayBtn, &QPushButton::clicked, this, &ReportsPage::exportTodayReport);
    header->addWidget(exportTodayBtn);

    auto* exportAbsentBtn = new QPushButton("Export Absentee CSV", container);
    connect(exportAbsentBtn, &QPushButton::clicked, this, &ReportsPage::exportAbsentList);
    header->addWidget(exportAbsentBtn);

    auto* refreshBtn = new QPushButton("Refresh", container);
    connect(refreshBtn, &QPushButton::clicked, this, &ReportsPage::refresh);
    header->addWidget(refreshBtn);
    root->addLayout(header);

    // Charts row
    auto* chartsRow = new QHBoxLayout();
    chartsRow->setSpacing(14);

    auto* pieCard = new QFrame(container);
    pieCard->setObjectName("card");
    auto* pieLay = new QVBoxLayout(pieCard);
    pieLay->setContentsMargins(16, 14, 16, 12);
    auto* pieTitle = new QLabel("Today's Attendance Breakdown", pieCard);
    pieTitle->setObjectName("cardTitle");
    pieLay->addWidget(pieTitle);
    m_todayPieView = new QChartView(pieCard);
    m_todayPieView->setRenderHint(QPainter::Antialiasing);
    m_todayPieView->setMinimumHeight(260);
    pieLay->addWidget(m_todayPieView);
    chartsRow->addWidget(pieCard, 1);

    auto* deptCard = new QFrame(container);
    deptCard->setObjectName("card");
    auto* deptLay = new QVBoxLayout(deptCard);
    deptLay->setContentsMargins(16, 14, 16, 12);
    auto* deptTitle = new QLabel("Department Attendance Today", deptCard);
    deptTitle->setObjectName("cardTitle");
    deptLay->addWidget(deptTitle);
    m_deptChartView = new QChartView(deptCard);
    m_deptChartView->setRenderHint(QPainter::Antialiasing);
    m_deptChartView->setMinimumHeight(260);
    deptLay->addWidget(m_deptChartView);
    chartsRow->addWidget(deptCard, 1);
    root->addLayout(chartsRow);

    // Department table
    auto* dTableCard = new QFrame(container);
    dTableCard->setObjectName("card");
    auto* dTableLay = new QVBoxLayout(dTableCard);
    dTableLay->setContentsMargins(16, 14, 16, 14);
    auto* dtTitle = new QLabel("Department Summary", dTableCard);
    dtTitle->setObjectName("cardTitle");
    dTableLay->addWidget(dtTitle);

    m_deptTable = new QTableWidget(0, 4, dTableCard);
    m_deptTable->setHorizontalHeaderLabels({"Department", "Total Users", "Present Today", "Attendance %"});
    m_deptTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_deptTable->verticalHeader()->setVisible(false);
    m_deptTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deptTable->setAlternatingRowColors(true);
    m_deptTable->setMinimumHeight(170);
    dTableLay->addWidget(m_deptTable);
    root->addWidget(dTableCard);

    // Absent users today table
    auto* absCard = new QFrame(container);
    absCard->setObjectName("card");
    auto* absLay = new QVBoxLayout(absCard);
    absLay->setContentsMargins(16, 14, 16, 14);
    auto* absTitle = new QLabel("Absent Users Today", absCard);
    absTitle->setObjectName("cardTitle");
    absLay->addWidget(absTitle);

    m_absentTable = new QTableWidget(0, 4, absCard);
    m_absentTable->setHorizontalHeaderLabels({"User ID", "Full Name", "Department", "Email"});
    m_absentTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_absentTable->verticalHeader()->setVisible(false);
    m_absentTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_absentTable->setAlternatingRowColors(true);
    m_absentTable->setMinimumHeight(200);
    absLay->addWidget(m_absentTable);
    root->addWidget(absCard);

    scroll->setWidget(container);
    mainLay->addWidget(scroll);
    refresh();
}

void ReportsPage::refresh() {
    auto stats = m_attendanceManager.getDashboardStats();
    auto absentUsers = m_attendanceManager.getAbsentUsers();
    const auto theme = ThemeManager::currentTheme();
    const QColor mutedColor = ThemeManager::textMuted(theme);
    const QColor gridColor = ThemeManager::chartGridColor(theme);
    const QColor bgColor = ThemeManager::cardBackground(theme);

    m_summaryLabel->setText(QString("Date: %1 • %2 Registered • %3 Present/Late • %4 Absent (%5%)")
                                .arg(QDate::currentDate().toString("yyyy-MM-dd"))
                                .arg(stats.totalUsers)
                                .arg(stats.presentToday + stats.lateToday)
                                .arg(stats.absentToday)
                                .arg(stats.attendancePercentage, 0, 'f', 1));

    // Pie chart
    {
        auto* chart = new QChart();
        chart->setBackgroundBrush(bgColor);
        chart->legend()->setAlignment(Qt::AlignBottom);
        chart->legend()->setLabelColor(mutedColor);

        auto* pie = new QPieSeries();
        if (stats.totalUsers == 0) {
            auto* empty = pie->append("No Users Yet", 1);
            empty->setColor(QColor("#475569"));
        } else {
            if (stats.presentToday > 0) {
                auto* s = pie->append(QString("Present (%1)").arg(stats.presentToday), stats.presentToday);
                s->setColor(QColor("#10B981"));
            }
            if (stats.lateToday > 0) {
                auto* s = pie->append(QString("Late (%1)").arg(stats.lateToday), stats.lateToday);
                s->setColor(QColor("#F59E0B"));
            }
            if (stats.absentToday > 0) {
                auto* s = pie->append(QString("Absent (%1)").arg(stats.absentToday), stats.absentToday);
                s->setColor(QColor("#EF4444"));
            }
        }
        pie->setHoleSize(0.45);
        chart->addSeries(pie);
        m_todayPieView->setChart(chart);
    }

    // Department bar chart
    {
        auto* chart = new QChart();
        chart->setBackgroundBrush(bgColor);
        chart->legend()->setAlignment(Qt::AlignBottom);
        chart->legend()->setLabelColor(mutedColor);

        auto* totalSet = new QBarSet("Registered");
        totalSet->setColor(QColor("#3B82F6"));
        auto* presentSet = new QBarSet("Present Today");
        presentSet->setColor(QColor("#10B981"));

        QStringList cats;
        int maxVal = 5;
        for (const auto& d : stats.departmentBreakdown) {
            cats << QString::fromStdString(d.department);
            *totalSet << d.totalUsers;
            *presentSet << d.presentToday;
            maxVal = std::max(maxVal, d.totalUsers + 1);
        }

        auto* series = new QBarSeries();
        series->append(totalSet);
        series->append(presentSet);
        chart->addSeries(series);

        auto* axX = new QBarCategoryAxis();
        axX->append(cats);
        axX->setLabelsColor(mutedColor);
        axX->setGridLineVisible(false);
        chart->addAxis(axX, Qt::AlignBottom);
        series->attachAxis(axX);

        auto* axY = new QValueAxis();
        axY->setRange(0, maxVal);
        axY->setLabelFormat("%d");
        axY->setLabelsColor(mutedColor);
        axY->setGridLineColor(gridColor);
        chart->addAxis(axY, Qt::AlignLeft);
        series->attachAxis(axY);

        m_deptChartView->setChart(chart);
    }

    // Department table
    m_deptTable->setRowCount(static_cast<int>(stats.departmentBreakdown.size()));
    for (int i = 0; i < static_cast<int>(stats.departmentBreakdown.size()); ++i) {
        const auto& d = stats.departmentBreakdown[static_cast<size_t>(i)];
        double pct = d.totalUsers > 0 ? (100.0 * d.presentToday / d.totalUsers) : 0.0;
        m_deptTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(d.department)));
        m_deptTable->setItem(i, 1, new QTableWidgetItem(QString::number(d.totalUsers)));
        m_deptTable->setItem(i, 2, new QTableWidgetItem(QString::number(d.presentToday)));
        m_deptTable->setItem(i, 3, new QTableWidgetItem(QString::number(pct, 'f', 1) + "%"));
    }

    // Absent users table
    m_absentTable->setRowCount(static_cast<int>(absentUsers.size()));
    for (int i = 0; i < static_cast<int>(absentUsers.size()); ++i) {
        const auto& u = absentUsers[static_cast<size_t>(i)];
        m_absentTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(u.userId)));
        m_absentTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(u.fullName)));
        m_absentTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(u.department)));
        m_absentTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(u.email)));
    }
}

void ReportsPage::exportTodayReport() {
    AttendanceFilter f;
    f.startDate = DatabaseManager::currentDateIso();
    f.endDate = f.startDate;
    auto records = m_attendanceManager.queryRecords(f);

    QString defaultPath = QString("exports/daily_report_%1.csv").arg(QDate::currentDate().toString("yyyy-MM-dd"));
    QString filePath = QFileDialog::getSaveFileName(this, "Export Today's Attendance", defaultPath, "CSV Files (*.csv)");
    if (filePath.isEmpty()) return;

    auto res = m_attendanceManager.exportToCsv(records, filePath.toStdString());
    if (res.ok) QMessageBox::information(this, "Exported", QString::fromStdString(res.message));
    else QMessageBox::warning(this, "Export Failed", QString::fromStdString(res.message));
}

void ReportsPage::exportAbsentList() {
    auto absent = m_attendanceManager.getAbsentUsers();
    QString defaultPath = QString("exports/absent_users_%1.csv").arg(QDate::currentDate().toString("yyyy-MM-dd"));
    QString filePath = QFileDialog::getSaveFileName(this, "Export Absent Users", defaultPath, "CSV Files (*.csv)");
    if (filePath.isEmpty()) return;

    std::ofstream out(filePath.toStdString(), std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        QMessageBox::warning(this, "Export Failed", "Could not open destination file for writing.");
        return;
    }
    out << "User ID,Full Name,Department,Email,Phone\n";
    for (const auto& u : absent) {
        out << Security::escapeCsvField(u.userId) << ','
            << Security::escapeCsvField(u.fullName) << ','
            << Security::escapeCsvField(u.department) << ','
            << Security::escapeCsvField(u.email) << ','
            << Security::escapeCsvField(u.phone) << '\n';
    }
    out.close();
    QMessageBox::information(this, "Exported",
                             QString("Exported %1 absent user(s) to %2").arg(absent.size()).arg(filePath));
}

} // namespace fas
