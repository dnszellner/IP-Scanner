// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/AppIcons.h"
#include "ui/LanguageManager.h"
#include "ui/MainWindow.h"
#include "ui/ThemeManager.h"

#include <QApplication>
#include <QSettings>
#include <QStandardPaths>

#ifdef OPENIPSCANNER_ENABLE_SCREENSHOT_CLI
#include "ui/SettingsDialog.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <QPixmap>
#include <QScrollArea>
#include <QTabWidget>
#include <QTimer>
#endif

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    // Mitigate DLL hijacking from current working directory
    SetDllDirectoryW(L"");
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS);
    SetCurrentProcessExplicitAppUserModelID(L"OpenIPScanner.OpenIPScanner");
#endif

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication app(argc, argv);
    QCoreApplication::setAttribute(Qt::AA_DontShowIconsInMenus, false);
    app.setOrganizationName(QStringLiteral("OpenIPScanner"));
    app.setOrganizationDomain(QStringLiteral("openipscanner.org"));
    app.setApplicationName(QStringLiteral("OpenIPScanner"));
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    QString desktopFileName = QStringLiteral("org.openipscanner.OpenIPScanner");
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    if (QGuiApplication::platformName() != QStringLiteral("offscreen")
        && !qEnvironmentVariableIsSet("OPENIPSCANNER_NO_DESKTOP_INTEGRATION")) {
        desktopFileName = AppIcons::ensureLinuxDesktopIconIntegration();
    }
#endif
    QGuiApplication::setDesktopFileName(desktopFileName);
    app.setWindowIcon(AppIcons::appWindowIcon());

    const QString genericDataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!genericDataDir.isEmpty()) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, genericDataDir);
    }

    // Initialize localization system and native OS theme
    LanguageManager::instance().initialize();
    ThemeManager::instance().initialize();

    MainWindow window;
    window.show();

#ifdef OPENIPSCANNER_ENABLE_SCREENSHOT_CLI
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        if (args.at(i) == QStringLiteral("--screenshot") && i + 1 < args.size()) {
            const QString outPath = args.at(i + 1);
            const bool grabSettings = args.contains(QStringLiteral("--settings"));
            const bool grabPopup = args.contains(QStringLiteral("--popup"));
            QTimer::singleShot(500, &app, [&window, &app, outPath, grabSettings, grabPopup]() {
                if (grabSettings) {
                    SettingsDialog dlg(ScanOptions(), Launcher::loadClientPreferences(), &window);
                    dlg.selectTab(2);
                    dlg.show();
                    QApplication::processEvents();
                    if (grabPopup) {
                        auto *tw = dlg.findChild<QTabWidget *>();
                        auto *tabPage = tw ? qobject_cast<QScrollArea *>(tw->currentWidget()) : dlg.findChild<QScrollArea *>();
                        if (tabPage) {
                            if (auto *combo = tabPage->findChild<QComboBox *>()) {
                                combo->showPopup();
                                QApplication::processEvents();
                                if (combo->view() && combo->view()->window()) {
                                    combo->view()->window()->grab().save(outPath);
                                    app.quit();
                                    return;
                                }
                            }
                        }
                    }
                    dlg.grab().save(outPath);
                } else {
                    const QPixmap pix = window.grab();
                    pix.save(outPath);
                }
                app.quit();
            });
            return app.exec();
        }
    }
#endif

    return app.exec();
}
