#pragma once

#include <QApplication>
#include <QColor>
#include <QIcon>
#include <QString>

namespace fas {

enum class AppTheme {
    Dark,
    Light
};

class ThemeManager {
public:
    static void applyTheme(QApplication& app, AppTheme theme);
    static AppTheme currentTheme();
    static QString styleSheetFor(AppTheme theme);

    // Generates crisp monochrome/accent vector icons from inline SVG data.
    static QIcon navIcon(const QString& name, const QColor& color);

    // Palette helper colors for Qt Charts & custom widgets
    static QColor accentColor();
    static QColor successColor();
    static QColor warningColor();
    static QColor dangerColor();
    static QColor textPrimary(AppTheme theme);
    static QColor textMuted(AppTheme theme);
    static QColor cardBackground(AppTheme theme);
    static QColor chartGridColor(AppTheme theme);

private:
    static AppTheme s_currentTheme;
};

} // namespace fas
