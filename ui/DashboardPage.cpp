#include "DashboardPage.h"
#include "ThemeManager.h"

#include <QDate>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPen>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QLegend>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

namespace fas {

DashboardPage::DashboardPage(AttendanceManager& attendanceManager, QWidget* parent)
    : QWidget(parent), m_attendanceManager(attendanceManager) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(24, 20, 24, 24);
    layout->setSpacing(18);

    // Action row
    auto* headerRow = new QHBoxLayout();
    auto* infoCol = new QVBoxLayout();
    auto* title = new QLabel("Overview", container);
    title->setObjectName("pageTitle");
    auto* sub = new QLabel("Real-time attendance summary & analytics for " +
                           QDate::currentDate().toString("dddd, MMM d, yyyy"), container);
    sub->setObjectName("pageSubtitle");
    infoCol->addWidget(title);
    infoCol->addWidget(sub);
    headerRow->addLayout(infoCol);
    headerRow->addStretch();

    auto* liveBtn = new QPushButton("Start Live Recognition", container);
    liveBtn->setObjectName("primaryBtn");
    connect(liveBtn, &QPushButton::clicked, this, &DashboardPage::openLiveRecognitionRequested);
    headerRow->addWidget(liveBtn);

    auto* regBtn = new QPushButton("Register User", container);
    regBtn->setObjectName("successBtn");
    connect(regBtn, &QPushButton::clicked, this, &DashboardPage::openRegisterUserRequested);
    headerRow->addWidget(regBtn);

    m_refreshBtn = new QPushButton("Refresh", container);
    connect(m_refreshBtn, &QPushButton::clicked, this, &DashboardPage::refresh);
    headerRow->addWidget(m_refreshBtn);

    layout->addLayout(headerRow);

    // KPI Cards Row
    auto* kpiLayout = new QHBoxLayout();
    kpiLayout->setSpacing(14);
    kpiLayout->addWidget(createKpiCard("Total Registered Users", "#3B82F6", m_totalUsersVal, m_totalUsersSub));
    kpiLayout->addWidget(createKpiCard("Present Today", "#10B981", m_presentVal, m_presentSub));
    kpiLayout->addWidget(createKpiCard("Absent Today", "#EF4444", m_absentVal, m_absentSub));
    kpiLayout->addWidget(createKpiCard("Attendance Rate", "#F59E0B", m_rateVal, m_rateSub));
    layout->addLayout(kpiLayout);

    // Charts Row
    auto* chartsLayout = new QHBoxLayout();
    chartsLayout->setSpacing(14);

    auto* dailyCard = new QFrame(container);
    dailyCard->setObjectName("card");
    auto* dailyLay = new QVBoxLayout(dailyCard);
    dailyLay->setContentsMargins(16, 14, 16, 12);
    auto* dailyTitle = new QLabel("Last 7 Days Attendance", dailyCard);
    dailyTitle->setObjectName("cardTitle");
    dailyLay->addWidget(dailyTitle);
    m_dailyChartView = new QChartView(dailyCard);
    m_dailyChartView->setRenderHint(QPainter::Antialiasing);
    m_dailyChartView->setMinimumHeight(250);
    dailyLay->addWidget(m_dailyChartView);
    chartsLayout->addWidget(dailyCard, 1);

    auto* monthlyCard = new QFrame(container);
    monthlyCard->setObjectName("card");
    auto* monthlyLay = new QVBoxLayout(monthlyCard);
    monthlyLay->setContentsMargins(16, 14, 16, 12);
    auto* monthlyTitle = new QLabel("30-Day Attendance Trend", monthlyCard);
    monthlyTitle->setObjectName("cardTitle");
    monthlyLay->addWidget(monthlyTitle);
    m_monthlyChartView = new QChartView(monthlyCard);
    m_monthlyChartView->setRenderHint(QPainter::Antialiasing);
    m_monthlyChartView->setMinimumHeight(250);
    monthlyLay->addWidget(m_monthlyChartView);
    chartsLayout->addWidget(monthlyCard, 1);

    layout->addLayout(chartsLayout);

    // Recent Activity Table
    auto* recentCard = new QFrame(container);
    recentCard->setObjectName("card");
    auto* recentLay = new QVBoxLayout(recentCard);
    recentLay->setContentsMargins(16, 14, 16, 14);
    auto* recentTitle = new QLabel("Recent Attendance Activity", recentCard);
    recentTitle->setObjectName("cardTitle");
    recentLay->addWidget(recentTitle);

    m_recentTable = new QTableWidget(0, 6, recentCard);
    m_recentTable->setHorizontalHeaderLabels({"User ID", "Name", "Department", "Date", "Check-In Time", "Status"});
    m_recentTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_recentTable->verticalHeader()->setVisible(false);
    m_recentTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recentTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recentTable->setAlternatingRowColors(true);
    m_recentTable->setMinimumHeight(220);
    recentLay->addWidget(m_recentTable);

    layout->addWidget(recentCard);
    layout->addStretch();

    scroll->setWidget(container);
    mainLayout->addWidget(scroll);

    refresh();
}

QWidget* DashboardPage::createKpiCard(const QString& title,
                                      const QString& accentHex,
                                      QLabel*& outValueLabel,
                                      QLabel*& outSubLabel) {
    auto* card = new QFrame(this);
    card->setObjectName("kpiCard");
    card->setMinimumHeight(112);

    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(18, 16, 18, 16);
    lay->setSpacing(6);

    auto* topBar = new QFrame(card);
    topBar->setFixedHeight(4);
    topBar->setFixedWidth(36);
    topBar->setStyleSheet(QString("background-color: %1; border-radius: 2px; border: none;").arg(accentHex));
    lay->addWidget(topBar);

    auto* titleLbl = new QLabel(title, card);
    titleLbl->setObjectName("kpiTitle");
    lay->addWidget(titleLbl);

    outValueLabel = new QLabel("0", card);
    outValueLabel->setObjectName("kpiValue");
    lay->addWidget(outValueLabel);

    outSubLabel = new QLabel("", card);
    outSubLabel->setObjectName("pageSubtitle");
    lay->addWidget(outSubLabel);

    return card;
}

void DashboardPage::updateChartTheme() {
    refresh();
}

void DashboardPage::refresh() {
    auto stats = m_attendanceManager.getDashboardStats();
    int totalCheckedIn = stats.presentToday + stats.lateToday;

    m_totalUsersVal->setText(QString::number(stats.totalUsers));
    m_totalUsersSub->setText(QString("%1 department(s)").arg(stats.departmentBreakdown.size()));

    m_presentVal->setText(QString::number(totalCheckedIn));
    m_presentSub->setText(QString("%1 on time • %2 late").arg(stats.presentToday).arg(stats.lateToday));

    m_absentVal->setText(QString::number(stats.absentToday));
    m_absentSub->setText(stats.totalUsers > 0 ? "Remaining today" : "No users registered");

    m_rateVal->setText(QString::number(stats.attendancePercentage, 'f', 1) + "%");
    m_rateSub->setText(QString("%1 of %2 checked in").arg(totalCheckedIn).arg(stats.totalUsers));

    const auto theme = ThemeManager::currentTheme();
    const QColor textColor = ThemeManager::textPrimary(theme);
    const QColor mutedColor = ThemeManager::textMuted(theme);
    const QColor gridColor = ThemeManager::chartGridColor(theme);
    const QColor bgColor = ThemeManager::cardBackground(theme);

    // 1. 7-day bar chart
    {
        auto* chart = new QChart();
        chart->setBackgroundBrush(bgColor);
        chart->setPlotAreaBackgroundBrush(bgColor);
        chart->setPlotAreaBackgroundVisible(false);
        chart->legend()->setVisible(true);
        chart->legend()->setAlignment(Qt::AlignBottom);
        chart->legend()->setLabelColor(mutedColor);
        chart->setMargins(QMargins(4, 4, 4, 4));

        auto* presentSet = new QBarSet("Present");
        presentSet->setColor(QColor("#10B981"));
        presentSet->setBorderColor(QColor("#10B981"));

        auto* lateSet = new QBarSet("Late");
        lateSet->setColor(QColor("#F59E0B"));
        lateSet->setBorderColor(QColor("#F59E0B"));

        QStringList categories;
        int maxVal = 5;
        for (const auto& d : stats.last7Days) {
            QDate qd = QDate::fromString(QString::fromStdString(d.date), "yyyy-MM-dd");
            categories << (qd.isValid() ? qd.toString("MM/dd") : QString::fromStdString(d.date));
            *presentSet << d.presentCount;
            *lateSet << d.lateCount;
            maxVal = std::max(maxVal, std::max(d.presentCount, d.lateCount) + 1);
        }

        auto* series = new QBarSeries();
        series->append(presentSet);
        series->append(lateSet);
        chart->addSeries(series);

        auto* axisX = new QBarCategoryAxis();
        axisX->append(categories);
        axisX->setLabelsColor(mutedColor);
        axisX->setGridLineVisible(false);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);

        auto* axisY = new QValueAxis();
        axisY->setRange(0, maxVal);
        axisY->setLabelFormat("%d");
        axisY->setLabelsColor(mutedColor);
        axisY->setGridLineColor(gridColor);
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);

        m_dailyChartView->setChart(chart);
    }

    // 2. 30-day trend line chart
    {
        auto* chart = new QChart();
        chart->setBackgroundBrush(bgColor);
        chart->legend()->setVisible(false);
        chart->setMargins(QMargins(4, 4, 4, 4));

        auto* line = new QLineSeries();
        line->setName("Checked In");
        QPen pen(QColor("#3B82F6"));
        pen.setWidth(2);
        line->setPen(pen);

        int idx = 0;
        int maxVal = 5;
        for (const auto& d : stats.last30Days) {
            int total = d.presentCount + d.lateCount;
            line->append(idx++, total);
            maxVal = std::max(maxVal, total + 1);
        }
        chart->addSeries(line);

        auto* axisX = new QValueAxis();
        axisX->setRange(0, std::max(1, idx - 1));
        axisX->setLabelFormat("%d");
        axisX->setTitleText("Days (last 30d)");
        axisX->setTitleBrush(textColor);
        axisX->setLabelsColor(mutedColor);
        axisX->setGridLineColor(gridColor);
        chart->addAxis(axisX, Qt::AlignBottom);
        line->attachAxis(axisX);

        auto* axisY = new QValueAxis();
        axisY->setRange(0, maxVal);
        axisY->setLabelFormat("%d");
        axisY->setLabelsColor(mutedColor);
        axisY->setGridLineColor(gridColor);
        chart->addAxis(axisY, Qt::AlignLeft);
        line->attachAxis(axisY);

        m_monthlyChartView->setChart(chart);
    }

    // 3. Recent Activity table
    m_recentTable->setRowCount(static_cast<int>(stats.recentActivity.size()));
    for (int i = 0; i < static_cast<int>(stats.recentActivity.size()); ++i) {
        const auto& r = stats.recentActivity[static_cast<size_t>(i)];
        m_recentTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(r.userId)));
        m_recentTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(r.fullName)));
        m_recentTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(r.department)));
        m_recentTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(r.attendanceDate)));
        m_recentTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(r.checkInTime)));

        auto* statusItem = new QTableWidgetItem(QString::fromStdString(r.status));
        statusItem->setForeground(r.status == "Late" ? QColor("#F59E0B") : QColor("#10B981"));
        QFont f = statusItem->font();
        f.setBold(true);
        statusItem->setFont(f);
        m_recentTable->setItem(i, 5, statusItem);
    }
}

} // namespace fas
