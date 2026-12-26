// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QWidget>

class QTimer;

enum class ThemeMode {
    System = 0,
    Light = 1,
    Dark = 2
};

enum class StyleMode {
    Native = 0,
    Fusion = 1
};

class ThemeManager : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    static ThemeManager &instance();

    /// Call once in main() right after QApplication is constructed
    void initialize();

    ThemeMode themeMode() const { return m_themeMode; }
    StyleMode styleMode() const { return m_styleMode; }

    void setThemeMode(ThemeMode mode);
    void setStyleMode(StyleMode mode);
    void setAppearance(ThemeMode theme, StyleMode style);

    bool isDarkMode() const;
    bool isAltPressed() const { return m_altPressed; }
    QString nativeStyleName() const { return m_nativeStyleName; }

    static bool isWindows11OrNewer();
    static bool isWindows10();
    static bool isKdePlasma();

    /// Apply dark/light titlebar frame, window corners, and custom caption color to a top-level window on Windows 10/11
    static void applyWindowFrameTheme(QWidget *window, bool dark, StyleMode styleMode = StyleMode::Native);

    void saveSettings() const;
    void loadSettings();

signals:
    void themeChanged(bool isDark);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;
#else
    bool nativeEventFilter(const QByteArray &eventType, void *message, long *result) override;
#endif

private:
    ThemeManager();
    void applyCurrentTheme();
    void applyApplicationFont();
    void setAltPressed(bool pressed);
    void updateCachedDarkMode();
    static bool detectSystemDarkMode();

    // Palettes tailored to design guidelines
    static QPalette createWin11DarkPalette();
    static QPalette createWin11LightPalette();
    static QPalette createWin10DarkPalette();
    static QPalette createWin10LightPalette();
    static QPalette createKdeDarkPalette();
    static QPalette createKdeLightPalette();
    static QPalette createFusionDarkPalette();
    static QPalette createFusionLightPalette();

    // Stylesheets tailored to design guidelines
    static QString buildWin11DarkStyleSheet();
    static QString buildWin11LightStyleSheet();
    static QString buildWin10DarkStyleSheet();
    static QString buildWin10LightStyleSheet();
    static QString buildKdeStyleSheet();
    static QString buildFusionDarkStyleSheet();
    static QString buildFusionLightStyleSheet();

    ThemeMode m_themeMode = ThemeMode::System;
    StyleMode m_styleMode = StyleMode::Native;
    QString m_nativeStyleName;
    bool m_initialized = false;
    bool m_applyingTheme = false;
    bool m_altPressed = false;
    bool m_cachedDarkMode = false;
#ifndef Q_OS_WIN
    bool m_linuxStyleOverridden = false;
    bool m_linuxPaletteOverridden = false;
#endif
    QTimer *m_nativeThemeTimer = nullptr;
};
