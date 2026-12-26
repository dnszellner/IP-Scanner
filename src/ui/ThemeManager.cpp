// SPDX-License-Identifier: GPL-3.0-or-later
#include "ThemeManager.h"
#include "ThemeSupport.h"

#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QOperatingSystemVersion>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTimer>
#include <QWidget>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#include <cwchar>
#endif

using ThemeSupport::ensureComboBoxDelegate;
using ThemeSupport::expandStyleSheet;

// ---------------------------------------------------------------------------
// Singleton & platform detection
// ---------------------------------------------------------------------------

ThemeManager &ThemeManager::instance()
{
    static ThemeManager s_instance;
    return s_instance;
}

ThemeManager::ThemeManager()
    : QObject(nullptr)
{
}

bool ThemeManager::isWindows11OrNewer()
{
#ifdef Q_OS_WIN
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return QOperatingSystemVersion::current() >= QOperatingSystemVersion::Windows11;
#else
    return false;
#endif
#else
    return false;
#endif
}

bool ThemeManager::isWindows10()
{
#ifdef Q_OS_WIN
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const auto current = QOperatingSystemVersion::current();
    return current >= QOperatingSystemVersion::Windows10 && current < QOperatingSystemVersion::Windows11;
#else
    return true;
#endif
#else
    return false;
#endif
}

bool ThemeManager::isKdePlasma()
{
#ifndef Q_OS_WIN
    const QString xdg = QString::fromLatin1(qgetenv("XDG_CURRENT_DESKTOP")).toLower();
    const QString session = QString::fromLatin1(qgetenv("XDG_SESSION_DESKTOP")).toLower();
    return xdg.contains(QStringLiteral("kde")) || session.contains(QStringLiteral("kde")) || !qgetenv("KDE_FULL_SESSION").isEmpty();
#else
    return false;
#endif
}

// ---------------------------------------------------------------------------
// Initialisation & settings persistence
// ---------------------------------------------------------------------------

void ThemeManager::initialize()
{
    if (m_initialized)
        return;
    m_initialized = true;

    const QStringList availableStyles = QStyleFactory::keys();
#ifdef Q_OS_WIN
    if (isWindows11OrNewer() && availableStyles.contains(QStringLiteral("windows11"), Qt::CaseInsensitive)) {
        m_nativeStyleName = QStringLiteral("windows11");
    } else if (availableStyles.contains(QStringLiteral("windowsvista"), Qt::CaseInsensitive)) {
        m_nativeStyleName = QStringLiteral("windowsvista");
    }
#else
    if (QApplication::style()) {
        m_nativeStyleName = QApplication::style()->objectName();
    }
    const bool genericFallback = m_nativeStyleName.isEmpty()
        || m_nativeStyleName.compare(QStringLiteral("Fusion"), Qt::CaseInsensitive) == 0
        || m_nativeStyleName.compare(QStringLiteral("Windows"), Qt::CaseInsensitive) == 0;
    if (genericFallback && availableStyles.contains(QStringLiteral("Breeze"), Qt::CaseInsensitive)) {
        m_nativeStyleName = QStringLiteral("Breeze");
    }
#endif
    if (m_nativeStyleName.isEmpty() && QApplication::style()) {
        m_nativeStyleName = QApplication::style()->objectName();
    }
    if (m_nativeStyleName.isEmpty() && !availableStyles.isEmpty()) {
        m_nativeStyleName = availableStyles.first();
    }

    m_nativeThemeTimer = new QTimer(this);
    m_nativeThemeTimer->setSingleShot(true);
    connect(m_nativeThemeTimer, &QTimer::timeout, this, [this]() {
        if (!m_applyingTheme) {
            applyCurrentTheme();
        }
    });

    if (qApp) {
        qApp->installEventFilter(this);
        qApp->installNativeEventFilter(this);
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
            if (qApp) {
                qApp->removeEventFilter(this);
                qApp->removeNativeEventFilter(this);
            }
        });
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (QGuiApplication::styleHints()) {
        connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
                this, [this]() {
                    if (m_themeMode == ThemeMode::System && !m_applyingTheme) {
                        applyCurrentTheme();
                    }
                });
    }
#endif

    loadSettings();
    applyCurrentTheme();
}

void ThemeManager::loadSettings()
{
    QSettings s;
    const int themeVal = s.value(QStringLiteral("Appearance/themeMode"), int(ThemeMode::System)).toInt();
    const int styleVal = s.value(QStringLiteral("Appearance/styleMode"), int(StyleMode::Native)).toInt();

    if (themeVal >= int(ThemeMode::System) && themeVal <= int(ThemeMode::Dark))
        m_themeMode = static_cast<ThemeMode>(themeVal);
    else
        m_themeMode = ThemeMode::System;

    if (styleVal >= int(StyleMode::Native) && styleVal <= int(StyleMode::Fusion))
        m_styleMode = static_cast<StyleMode>(styleVal);
    else
        m_styleMode = StyleMode::Native;

    updateCachedDarkMode();
}

void ThemeManager::saveSettings() const
{
    QSettings s;
    s.setValue(QStringLiteral("Appearance/themeMode"), int(m_themeMode));
    s.setValue(QStringLiteral("Appearance/styleMode"), int(m_styleMode));
    s.sync();
}

void ThemeManager::setThemeMode(ThemeMode mode)
{
    if (m_themeMode == mode && m_initialized)
        return;
    m_themeMode = mode;
    updateCachedDarkMode();
    saveSettings();
    applyCurrentTheme();
}

void ThemeManager::setStyleMode(StyleMode mode)
{
    if (m_styleMode == mode && m_initialized)
        return;
    m_styleMode = mode;
    saveSettings();
    applyCurrentTheme();
}

void ThemeManager::setAppearance(ThemeMode theme, StyleMode style)
{
    const bool changed = (m_themeMode != theme) || (m_styleMode != style);
    m_themeMode = theme;
    m_styleMode = style;
    updateCachedDarkMode();
    saveSettings();
    if (changed || !m_initialized) {
        applyCurrentTheme();
    }
}

// ---------------------------------------------------------------------------
// Theme mode & fonts
// ---------------------------------------------------------------------------

bool ThemeManager::detectSystemDarkMode()
{
#ifdef Q_OS_WIN
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD val = 1;
        DWORD valSize = sizeof(val);
        DWORD type = 0;
        LONG res = RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, &type,
                                    reinterpret_cast<LPBYTE>(&val), &valSize);
        if (res != ERROR_SUCCESS || type != REG_DWORD) {
            valSize = sizeof(val);
            res = RegQueryValueExW(hKey, L"SystemUsesLightTheme", nullptr, &type,
                                   reinterpret_cast<LPBYTE>(&val), &valSize);
        }
        RegCloseKey(hKey);
        if (res == ERROR_SUCCESS && type == REG_DWORD) {
            return val == 0;
        }
    }
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (const QStyleHints *hints = QGuiApplication::styleHints()) {
        const Qt::ColorScheme scheme = hints->colorScheme();
        if (scheme == Qt::ColorScheme::Dark)
            return true;
        if (scheme == Qt::ColorScheme::Light)
            return false;
    }
#endif

    const QPalette sysPal = QGuiApplication::palette();
    return sysPal.color(QPalette::Window).lightness() < 128;
}
void ThemeManager::updateCachedDarkMode()
{
    switch (m_themeMode) {
    case ThemeMode::Dark:
        m_cachedDarkMode = true;
        break;
    case ThemeMode::Light:
        m_cachedDarkMode = false;
        break;
    case ThemeMode::System:
    default:
        m_cachedDarkMode = detectSystemDarkMode();
        break;
    }
}

bool ThemeManager::isDarkMode() const
{
    return m_cachedDarkMode;
}

void ThemeManager::applyApplicationFont()
{
#ifdef Q_OS_WIN
    if (m_styleMode == StyleMode::Native && isWindows11OrNewer()) {
        QFont f(QStringLiteral("Segoe UI Variable Text"));
        f.setStyleHint(QFont::SansSerif);
        f.setPointSize(9);
        QApplication::setFont(f);
    } else {
        QFont f(QStringLiteral("Segoe UI"));
        f.setStyleHint(QFont::SansSerif);
        f.setPointSize(9);
        QApplication::setFont(f);
    }
#else
    if (m_styleMode == StyleMode::Fusion) {
        QFont f(QStringLiteral("Noto Sans"));
        f.setStyleHint(QFont::SansSerif);
        if (f.exactMatch()) {
            f.setPointSize(10);
            QApplication::setFont(f);
        }
    }
#endif
}

// ---------------------------------------------------------------------------
// Applying the theme
// ---------------------------------------------------------------------------

void ThemeManager::applyCurrentTheme()
{
    if (!qApp || m_applyingTheme)
        return;

    m_applyingTheme = true;

    ThemeSupport::invalidateAccentCache();
    updateCachedDarkMode();
    const bool dark = m_cachedDarkMode;

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (QStyleHints *hints = QGuiApplication::styleHints()) {
        if (m_themeMode == ThemeMode::System) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
            hints->unsetColorScheme();
#else
            hints->setColorScheme(Qt::ColorScheme::Unknown);
#endif
        } else {
            hints->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
        }
    }
#endif

    const QStringList keys = QStyleFactory::keys();

#ifdef Q_OS_WIN
    QString targetStyle;
    if (m_styleMode == StyleMode::Fusion) {
        if (keys.contains(QStringLiteral("Fusion"), Qt::CaseInsensitive)) {
            targetStyle = QStringLiteral("Fusion");
        } else {
            targetStyle = m_nativeStyleName;
        }
    } else {
        targetStyle = m_nativeStyleName;
    }

    if (!targetStyle.isEmpty() && keys.contains(targetStyle, Qt::CaseInsensitive)) {
        if (QStyle *style = QStyleFactory::create(targetStyle)) {
            QApplication::setStyle(ThemeSupport::createProxyStyle(style));
        }
    }

    applyApplicationFont();

    if (m_styleMode == StyleMode::Fusion) {
        // Cross-platform Fusion style strictly following Qt Fusion design guidelines
        QApplication::setPalette(dark ? createFusionDarkPalette() : createFusionLightPalette());
        qApp->setStyleSheet(expandStyleSheet(dark ? buildFusionDarkStyleSheet() : buildFusionLightStyleSheet(), dark));
    } else {
        // Native OS Style
        if (isWindows11OrNewer()) {
            QApplication::setPalette(dark ? createWin11DarkPalette() : createWin11LightPalette());
            qApp->setStyleSheet(expandStyleSheet(dark ? buildWin11DarkStyleSheet() : buildWin11LightStyleSheet(), dark));
        } else {
            QApplication::setPalette(dark ? createWin10DarkPalette() : createWin10LightPalette());
            qApp->setStyleSheet(expandStyleSheet(dark ? buildWin10DarkStyleSheet() : buildWin10LightStyleSheet(), dark));
        }
    }
#else
    if (m_styleMode == StyleMode::Fusion) {
        const QString targetStyle = keys.contains(QStringLiteral("Fusion"), Qt::CaseInsensitive)
            ? QStringLiteral("Fusion")
            : m_nativeStyleName;
        if (!targetStyle.isEmpty() && keys.contains(targetStyle, Qt::CaseInsensitive)) {
            if (QStyle *style = QStyleFactory::create(targetStyle)) {
                QApplication::setStyle(ThemeSupport::createProxyStyle(style));
            }
        }
        applyApplicationFont();
        QApplication::setPalette(dark ? createFusionDarkPalette() : createFusionLightPalette());
        qApp->setStyleSheet(expandStyleSheet(dark ? buildFusionDarkStyleSheet() : buildFusionLightStyleSheet(), dark));
        m_linuxStyleOverridden = true;
        m_linuxPaletteOverridden = true;
    } else {
        // Native Linux Qt mode: preserve the active platform theme style and palette
        // without injecting stylesheets; wrap in AltMnemonicProxyStyle for Alt-only
        // shortcut underlines and native spacing/divider polish.
        const QString currentStyleName = QApplication::style() ? QApplication::style()->objectName() : QString();
        const bool alreadyProxied = ThemeSupport::isProxyStyle(QApplication::style());
        const bool needStyleRestore = m_linuxStyleOverridden
            || !alreadyProxied
            || (!m_nativeStyleName.isEmpty() && currentStyleName.compare(m_nativeStyleName, Qt::CaseInsensitive) != 0);
        if (needStyleRestore && !m_nativeStyleName.isEmpty() && keys.contains(m_nativeStyleName, Qt::CaseInsensitive)) {
            if (QStyle *base = QStyleFactory::create(m_nativeStyleName)) {
                QApplication::setStyle(ThemeSupport::createProxyStyle(base));
            }
        }
        m_linuxStyleOverridden = false;

        applyApplicationFont();

        if (m_themeMode == ThemeMode::System) {
            if (m_linuxPaletteOverridden) {
                QApplication::setPalette(QPalette());
                m_linuxPaletteOverridden = false;
            }
        } else {
            const bool useKdePalette = isKdePlasma()
                || m_nativeStyleName.compare(QStringLiteral("Breeze"), Qt::CaseInsensitive) == 0;
            QApplication::setPalette(useKdePalette
                                         ? (dark ? createKdeDarkPalette() : createKdeLightPalette())
                                         : (dark ? createFusionDarkPalette() : createFusionLightPalette()));
            m_linuxPaletteOverridden = true;
        }
        if (!qApp->styleSheet().isEmpty()) {
            qApp->setStyleSheet(QString());
        }
    }
#endif

    // Update all existing top-level windows and combo boxes
    const auto topLevels = QApplication::topLevelWidgets();
    for (QWidget *w : topLevels) {
        if (w) {
            applyWindowFrameTheme(w, dark, m_styleMode);
            const auto combos = w->findChildren<QComboBox *>();
            for (QComboBox *cb : combos)
                ensureComboBoxDelegate(cb);
            w->update();
        }
    }

    QTimer::singleShot(0, this, []() {
        const auto windows = QApplication::topLevelWidgets();
        for (QWidget *w : windows) {
            if (!w)
                continue;
            const auto combos = w->findChildren<QComboBox *>();
            for (QComboBox *cb : combos)
                ensureComboBoxDelegate(cb);
        }
    });

    m_applyingTheme = false;
    emit themeChanged(dark);
}

void ThemeManager::setAltPressed(bool pressed)
{
    if (m_altPressed == pressed)
        return;
    m_altPressed = pressed;

    const auto topLevels = QApplication::topLevelWidgets();
    for (QWidget *w : topLevels) {
        if (!w)
            continue;
        w->update();
        const auto children = w->findChildren<QWidget *>();
        for (QWidget *child : children) {
            if (child && child->isVisible())
                child->update();
        }
    }
}

// ---------------------------------------------------------------------------
// Window frame (Windows title bar, Mica, corners)
// ---------------------------------------------------------------------------

void ThemeManager::applyWindowFrameTheme(QWidget *window, bool dark, StyleMode styleMode)
{
    if (!window || !window->isWindow())
        return;

#ifdef Q_OS_WIN
    const Qt::WindowType wt = window->windowType();
    const bool isPopupOrTooltip = (wt == Qt::Popup || wt == Qt::ToolTip || wt == Qt::SplashScreen);
    if (isPopupOrTooltip && !window->testAttribute(Qt::WA_WState_Created))
        return;

    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;

    BOOL useDark = dark ? TRUE : FALSE;
    const DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_V20 = 20;
    const DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_V19 = 19;

    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_V20, &useDark, sizeof(useDark)))) {
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_V19, &useDark, sizeof(useDark));
    }

    const DWORD DWMWA_BORDER_COLOR_ATTR = 34;
    const DWORD DWMWA_CAPTION_COLOR_ATTR = 35;
    const DWORD DWMWA_TEXT_COLOR_ATTR = 36;
    const DWORD DWMWA_SYSTEMBACKDROP_TYPE_ATTR = 38;

    // Windows 11 rounded window corners and Mica material
    if (isWindows11OrNewer()) {
        const DWORD DWMWA_WINDOW_CORNER_PREFERENCE_ATTR = 33;
        const DWORD DWMWCP_ROUND = 2;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE_ATTR, &DWMWCP_ROUND, sizeof(DWMWCP_ROUND));

        if (isPopupOrTooltip)
            return;

        if (styleMode == StyleMode::Native) {
            // Enable authentic Windows 11 Mica material
            // Build 22621+ (22H2 / 23H2 / 24H2 / 25H2): DWMWA_SYSTEMBACKDROP_TYPE = 38
            // DWMSBT_MAINWINDOW = 2 (Mica)
            const DWORD DWMSBT_MAINWINDOW = 2;
            if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE_ATTR, &DWMSBT_MAINWINDOW, sizeof(DWMSBT_MAINWINDOW)))) {
                // Build 22000 (21H2): DWMWA_MICA_EFFECT = 1029
                const DWORD DWMWA_MICA_EFFECT_ATTR = 1029;
                const BOOL trueVal = TRUE;
                DwmSetWindowAttribute(hwnd, DWMWA_MICA_EFFECT_ATTR, &trueVal, sizeof(trueVal));
            }

            // Reset border, caption, and text colors to default so DWM enables full Mica rendering on the title bar
            COLORREF defaultColor = 0xFFFFFFFF;
            DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR_ATTR, &defaultColor, sizeof(defaultColor));
            DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR_ATTR, &defaultColor, sizeof(defaultColor));
            DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR_ATTR, &defaultColor, sizeof(defaultColor));

            // Extend DWM Mica frame across the entire window
            MARGINS margins = {-1, -1, -1, -1};
            DwmExtendFrameIntoClientArea(hwnd, &margins);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        } else {
            // Disable Mica backdrop when using Fusion style
            const DWORD DWMSBT_NONE = 1;
            DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE_ATTR, &DWMSBT_NONE, sizeof(DWMSBT_NONE));
            MARGINS margins = {0, 0, 0, 0};
            DwmExtendFrameIntoClientArea(hwnd, &margins);
        }
    }

    if (isPopupOrTooltip)
        return;

    COLORREF captionColor;
    COLORREF textColor;

    if (styleMode == StyleMode::Fusion) {
        // Fusion titlebar seamlessly matching Fusion Window palette
        captionColor = dark ? RGB(53, 53, 53) : RGB(240, 240, 240);
        textColor = dark ? RGB(216, 216, 216) : RGB(32, 32, 32);
    } else {
        // Windows 10 titlebar
        captionColor = dark ? RGB(25, 25, 25) : RGB(240, 240, 240);
        textColor = dark ? RGB(255, 255, 255) : RGB(0, 0, 0);
    }

    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR_ATTR, &captionColor, sizeof(captionColor));
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR_ATTR, &textColor, sizeof(textColor));
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#else
    Q_UNUSED(dark);
    Q_UNUSED(styleMode);
#endif
}

// ---------------------------------------------------------------------------
// Event handling
// ---------------------------------------------------------------------------

bool ThemeManager::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::ShortcutOverride: {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Alt || (ke->modifiers() & Qt::AltModifier)) {
            setAltPressed(true);
        }
        break;
    }
    case QEvent::KeyRelease: {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Alt || !(ke->modifiers() & Qt::AltModifier)) {
            setAltPressed(false);
        }
        break;
    }
    case QEvent::WindowDeactivate:
    case QEvent::ApplicationDeactivate:
    case QEvent::FocusOut:
    case QEvent::MouseButtonPress:
        if (auto *cb = qobject_cast<QComboBox *>(watched)) {
            ensureComboBoxDelegate(cb);
        }
        if (m_altPressed && !(QGuiApplication::queryKeyboardModifiers() & Qt::AltModifier)) {
            setAltPressed(false);
        }
        break;
    case QEvent::FocusIn:
        if (auto *cb = qobject_cast<QComboBox *>(watched)) {
            ensureComboBoxDelegate(cb);
        }
        break;
    case QEvent::Polish:
    case QEvent::Show:
    case QEvent::WinIdChange:
        if (auto *cb = qobject_cast<QComboBox *>(watched)) {
            ensureComboBoxDelegate(cb);
            QTimer::singleShot(0, cb, [cb]() {
                ensureComboBoxDelegate(cb);
            });
        }
        if (auto *w = qobject_cast<QWidget *>(watched)) {
            if (w->isWindow() && event->type() != QEvent::Polish) {
                applyWindowFrameTheme(w, isDarkMode(), m_styleMode);
                if (event->type() == QEvent::Show) {
                    QTimer::singleShot(0, w, [this, w]() {
                        if (w && w->isWindow()) {
                            applyWindowFrameTheme(w, isDarkMode(), m_styleMode);
                        }
                    });
                }
            }
        }
        break;
    case QEvent::ApplicationPaletteChange:
#if QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
        if (watched == qApp && m_themeMode == ThemeMode::System && !m_applyingTheme) {
            applyCurrentTheme();
        }
#endif
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
bool ThemeManager::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
#else
bool ThemeManager::nativeEventFilter(const QByteArray &eventType, void *message, long *result)
#endif
{
    Q_UNUSED(eventType);
    Q_UNUSED(result);
#ifdef Q_OS_WIN
    if (message) {
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg->message == WM_SETTINGCHANGE) {
            if (msg->lParam == 0)
                return false;
            const wchar_t *area = reinterpret_cast<const wchar_t *>(msg->lParam);
            if (_wcsicmp(area, L"ImmersiveColorSet") != 0 &&
                _wcsicmp(area, L"WindowsThemeElement") != 0) {
                return false;
            }
        }
        if (msg->message == WM_SETTINGCHANGE ||
            msg->message == WM_DWMCOLORIZATIONCOLORCHANGED ||
            msg->message == WM_THEMECHANGED ||
            msg->message == WM_SYSCOLORCHANGE) {
            if (!m_applyingTheme && m_nativeThemeTimer) {
                m_nativeThemeTimer->start(80);
            }
        }
    }
#else
    Q_UNUSED(message);
#endif
    return false;
}
