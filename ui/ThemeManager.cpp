#include "ThemeManager.h"

#include <QByteArray>
#include <QFont>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace fas {

AppTheme ThemeManager::s_currentTheme = AppTheme::Dark;

AppTheme ThemeManager::currentTheme() {
    return s_currentTheme;
}

QColor ThemeManager::accentColor()  { return QColor("#3B82F6"); }
QColor ThemeManager::successColor() { return QColor("#10B981"); }
QColor ThemeManager::warningColor() { return QColor("#F59E0B"); }
QColor ThemeManager::dangerColor()  { return QColor("#EF4444"); }

QColor ThemeManager::textPrimary(AppTheme theme) {
    return (theme == AppTheme::Dark) ? QColor("#F1F5F9") : QColor("#0F172A");
}

QColor ThemeManager::textMuted(AppTheme theme) {
    return (theme == AppTheme::Dark) ? QColor("#94A3B8") : QColor("#64748B");
}

QColor ThemeManager::cardBackground(AppTheme theme) {
    return (theme == AppTheme::Dark) ? QColor("#1E293B") : QColor("#FFFFFF");
}

QColor ThemeManager::chartGridColor(AppTheme theme) {
    return (theme == AppTheme::Dark) ? QColor("#334155") : QColor("#E2E8F0");
}

void ThemeManager::applyTheme(QApplication& app, AppTheme theme) {
    s_currentTheme = theme;
    app.setStyle("Fusion");
    QFont font("Segoe UI", 10);
    font.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(font);
    app.setStyleSheet(styleSheetFor(theme));
}

QString ThemeManager::styleSheetFor(AppTheme theme) {
    const bool dark = (theme == AppTheme::Dark);
    const QString bgWindow   = dark ? "#0F172A" : "#F1F5F9";
    const QString bgSidebar  = dark ? "#111827" : "#FFFFFF";
    const QString bgCard     = dark ? "#1E293B" : "#FFFFFF";
    const QString bgInput    = dark ? "#0F172A" : "#F8FAFC";
    const QString bgHover    = dark ? "#283548" : "#F1F5F9";
    const QString border     = dark ? "#334155" : "#CBD5E1";
    const QString borderSoft = dark ? "#1E293B" : "#E2E8F0";
    const QString textMain   = dark ? "#F1F5F9" : "#0F172A";
    const QString textSub    = dark ? "#94A3B8" : "#475569";
    const QString accent     = "#3B82F6";
    const QString accentHov  = "#2563EB";
    const QString danger     = "#EF4444";
    const QString dangerHov  = "#DC2626";
    const QString success    = "#10B981";
    const QString successHov = "#059669";

    return QString(R"(
        QWidget {
            background-color: %1;
            color: %6;
            font-family: "Segoe UI", "Inter", "Arial", sans-serif;
            font-size: 13px;
        }
        QMainWindow {
            background-color: %1;
        }
        QFrame#sidebar {
            background-color: %2;
            border-right: 1px solid %5;
        }
        QLabel#brandTitle {
            background: transparent;
            color: %6;
            font-size: 16px;
            font-weight: 700;
            letter-spacing: 0.3px;
        }
        QLabel#brandSubtitle {
            background: transparent;
            color: %7;
            font-size: 11px;
        }
        QPushButton#navButton {
            background-color: transparent;
            color: %7;
            border: none;
            border-radius: 8px;
            text-align: left;
            padding: 10px 14px;
            font-size: 13px;
            font-weight: 500;
        }
        QPushButton#navButton:hover {
            background-color: %4;
            color: %6;
        }
        QPushButton#navButton[active="true"] {
            background-color: %8;
            color: #FFFFFF;
            font-weight: 600;
        }
        QPushButton#navLogout {
            background-color: transparent;
            color: %10;
            border: 1px solid transparent;
            border-radius: 8px;
            text-align: left;
            padding: 10px 14px;
            font-weight: 600;
        }
        QPushButton#navLogout:hover {
            background-color: rgba(239, 68, 68, 0.14);
            border-color: rgba(239, 68, 68, 0.35);
        }
        QFrame#card, QFrame#kpiCard {
            background-color: %3;
            border: 1px solid %5;
            border-radius: 12px;
        }
        QFrame#topHeader {
            background-color: %2;
            border-bottom: 1px solid %5;
        }
        QLabel#pageTitle {
            background: transparent;
            color: %6;
            font-size: 20px;
            font-weight: 700;
        }
        QLabel#pageSubtitle {
            background: transparent;
            color: %7;
            font-size: 12px;
        }
        QLabel#cardTitle {
            background: transparent;
            color: %6;
            font-size: 14px;
            font-weight: 600;
        }
        QLabel#kpiTitle {
            background: transparent;
            color: %7;
            font-size: 12px;
            font-weight: 500;
        }
        QLabel#kpiValue {
            background: transparent;
            color: %6;
            font-size: 28px;
            font-weight: 700;
        }
        QLabel#transparentLabel {
            background: transparent;
        }
        QLabel#videoSurface {
            background-color: #020617;
            border: 2px solid %5;
            border-radius: 10px;
            color: #94A3B8;
        }
        QLineEdit, QComboBox, QDateEdit, QTimeEdit, QSpinBox, QDoubleSpinBox {
            background-color: %13;
            color: %6;
            border: 1px solid %5;
            border-radius: 7px;
            padding: 7px 10px;
            selection-background-color: %8;
        }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {
            border-color: %8;
        }
        QComboBox::drop-down {
            border: none;
            width: 24px;
        }
        QComboBox QAbstractItemView {
            background-color: %3;
            color: %6;
            border: 1px solid %5;
            selection-background-color: %8;
            selection-color: #FFFFFF;
        }
        QPushButton {
            background-color: %3;
            color: %6;
            border: 1px solid %5;
            border-radius: 7px;
            padding: 8px 14px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: %4;
        }
        QPushButton:disabled {
            background-color: %4;
            color: %7;
            border: 1px solid %5;
        }
        QPushButton#primaryBtn {
            background-color: %8;
            color: #FFFFFF;
            border: none;
            font-weight: 600;
        }
        QPushButton#primaryBtn:hover {
            background-color: %9;
        }
        QPushButton#primaryBtn:disabled {
            background-color: %5;
            color: %7;
        }
        QPushButton#successBtn {
            background-color: %11;
            color: #FFFFFF;
            border: none;
            font-weight: 600;
        }
        QPushButton#successBtn:hover {
            background-color: %12;
        }
        QPushButton#successBtn:disabled {
            background-color: %5;
            color: %7;
        }
        QPushButton#dangerBtn {
            background-color: %10;
            color: #FFFFFF;
            border: none;
            font-weight: 600;
        }
        QPushButton#dangerBtn:disabled {
            background-color: %5;
            color: %7;
        }
        QPushButton#dangerBtn:hover {
            background-color: %14;
        }
        QTableWidget {
            background-color: %3;
            alternate-background-color: %4;
            color: %6;
            border: 1px solid %5;
            border-radius: 8px;
            gridline-color: %15;
            selection-background-color: rgba(59, 130, 246, 0.28);
            selection-color: %6;
        }
        QTableWidget::item {
            padding: 6px 8px;
        }
        QHeaderView::section {
            background-color: %2;
            color: %7;
            border: none;
            border-bottom: 1px solid %5;
            padding: 8px 10px;
            font-weight: 600;
            font-size: 12px;
        }
        QProgressBar {
            background-color: %13;
            border: 1px solid %5;
            border-radius: 6px;
            text-align: center;
            color: %6;
            height: 18px;
        }
        QProgressBar::chunk {
            background-color: %8;
            border-radius: 5px;
        }
        QCheckBox {
            background: transparent;
            spacing: 8px;
        }
        QScrollArea {
            border: none;
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 8px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: %5;
            border-radius: 4px;
            min-height: 24px;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }
        QGroupBox {
            background-color: %3;
            border: 1px solid %5;
            border-radius: 10px;
            margin-top: 14px;
            padding: 14px;
            font-weight: 600;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
            color: %6;
        }
        QToolTip {
            background-color: %3;
            color: %6;
            border: 1px solid %5;
            padding: 4px 8px;
        }
    )")
        .arg(bgWindow, bgSidebar, bgCard, bgHover, border,
             textMain, textSub, accent, accentHov, danger,
             success, successHov, bgInput, dangerHov, borderSoft);
}

QIcon ThemeManager::navIcon(const QString& name, const QColor& color) {
    QString stroke = color.name();
    QString pathData;

    if (name == "dashboard") {
        pathData = R"(<rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/>)";
    } else if (name == "camera") {
        pathData = R"(<path d="M23 19a2 2 0 0 1-2 2H3a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h4l2-3h6l2 3h4a2 2 0 0 1 2 2z"/><circle cx="12" cy="13" r="4"/>)";
    } else if (name == "user-plus") {
        pathData = R"(<path d="M16 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2"/><circle cx="8.5" cy="7" r="4"/><line x1="20" y1="8" x2="20" y2="14"/><line x1="23" y1="11" x2="17" y2="11"/>)";
    } else if (name == "users") {
        pathData = R"(<path d="M17 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2"/><circle cx="9" cy="7" r="4"/><path d="M23 21v-2a4 4 0 0 0-3-3.87"/><path d="M16 3.13a4 4 0 0 1 0 7.75"/>)";
    } else if (name == "list") {
        pathData = R"(<path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"/><polyline points="14 2 14 8 20 8"/><line x1="8" y1="13" x2="16" y2="13"/><line x1="8" y1="17" x2="16" y2="17"/>)";
    } else if (name == "chart") {
        pathData = R"(<line x1="18" y1="20" x2="18" y2="10"/><line x1="12" y1="20" x2="12" y2="4"/><line x1="6" y1="20" x2="6" y2="14"/>)";
    } else if (name == "settings") {
        pathData = R"(<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>)";
    } else if (name == "logout") {
        pathData = R"(<path d="M9 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h4"/><polyline points="16 17 21 12 16 7"/><line x1="21" y1="12" x2="9" y2="12"/>)";
    } else if (name == "shield") {
        pathData = R"(<path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"/>)";
    } else {
        pathData = R"(<circle cx="12" cy="12" r="9"/>)";
    }

    QString svg = QString(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="%1" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">%2</svg>)"
    ).arg(stroke, pathData);

    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pix(24, 24);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    renderer.render(&p);
    return QIcon(pix);
}

} // namespace fas
