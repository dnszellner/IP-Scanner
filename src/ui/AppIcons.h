// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QStringList>

class AppIcons
{
public:
    struct LinuxDesktopIconConfig
    {
        bool isFlatpak = false;
        QString userDataDir;      // e.g. ~/.local/share (XDG_DATA_HOME)
        QStringList hostDataDirs; // host XDG_DATA_DIRS (excluding bundleDir)
        QString bundleDir;        // e.g. OIS_BUNDLE_DIR if running from AppImage
        QString executablePath;   // $APPIMAGE if set, else applicationFilePath()
    };

    static QIcon appIcon();
    /// Window icon for the main application window (prefers named XDG theme icon on Linux
    /// so Wayland xdg-toplevel-icon-v1 uses set_name instead of raw buffer transfer).
    static QIcon appWindowIcon();
    /// Window icon for secondary dialogs (prefers named XDG theme icon on Linux, falling back
    /// to appWindowIcon() on Linux or `fallback` on other platforms).
    static QIcon dialogWindowIcon(const QString &themeIconName, const QIcon &fallback);
    static QString ensureLinuxDesktopIconIntegration();
    static QString ensureLinuxDesktopIconIntegration(const LinuxDesktopIconConfig &config);
    static QIcon hostAlive();
    static QIcon hostDead();
    static QIcon hostLocal();
    static QIcon hostPrinterAlive();
    static QIcon hostPrinterDead();
    static QIcon router();
    static QIcon printer();
    static QIcon sharedFolder();
    static QIcon http();
    static QIcon https();
    static QIcon rdp();
    static QIcon ssh();
    static QIcon telnet();
    static QIcon ftp();
    static QIcon vnc();
    static QIcon eye();
    static QIcon play();
    static QIcon pause();
    static QIcon stop();
    static QIcon continuous();
    static QIcon network();
    static QIcon star();
    static QIcon starOff();
    static QIcon settings();
    static QIcon openFile();
    static QIcon exportIcon();
    static QIcon csvFile();
    static QIcon htmlFile();
    static QIcon xmlFile();
    static QIcon jsonFile();
    static QIcon exitApp();
    static QIcon clear();
    static QIcon expandAll();
    static QIcon collapseAll();
    static QIcon tools();
    static QIcon ping();
    static QIcon traceroute();
    static QIcon wakeOnLan();
    static QIcon shutdown();
    static QIcon theme();
    static QIcon themeSystem();
    static QIcon themeLight();
    static QIcon themeDark();
    static QIcon styleNative();
    static QIcon languageSystem();
    static QIcon languageEn();
    static QIcon languageDe();
    static QIcon languageNl();
    static QIcon languageForCode(const QString &isoCode);
    static QIcon results();
    static QIcon autoDetect();
    static QIcon license();
    static QIcon qtLogo();
    static QIcon hamburger();
    static QIcon hamburgerActive(const QColor &accentColor);
    static QIcon info();
    static QIcon copy();
    static QIcon comment();
};
