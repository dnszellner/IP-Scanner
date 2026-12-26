// SPDX-License-Identifier: GPL-3.0-or-later
#include "ThemeSupport.h"

#include <optional>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <QGuiApplication>
#include <QPalette>
#endif

namespace {

#ifdef Q_OS_WIN
/// Indices into the 8-entry (RGBA, 4 bytes each) AccentPalette registry blob,
/// matching the Windows UISettings colour mapping.
constexpr int AccentPaletteLight2 = 1; // dark-mode accent
constexpr int AccentPaletteBase   = 3; // dark-mode selection (white text)
constexpr int AccentPaletteDark1  = 4; // light-mode accent and selection

std::optional<QColor> readAccentPaletteEntry(int index)
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                      0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return std::nullopt;
    }

    BYTE buf[32] = {0};
    DWORD bufSize = sizeof(buf);
    DWORD type = 0;
    const LONG res = RegQueryValueExW(hKey, L"AccentPalette", nullptr, &type, buf, &bufSize);
    RegCloseKey(hKey);

    if (res != ERROR_SUCCESS || type != REG_BINARY || bufSize < 24)
        return std::nullopt;

    const int offset = index * 4;
    return QColor(buf[offset], buf[offset + 1], buf[offset + 2]);
}
#endif

struct AccentCache
{
    bool valid = false;
    QColor darkAccent;
    QColor lightAccent;
    QColor darkSelection;
    QColor lightSelection;
    QColor darkTreeSelection;
    QColor lightTreeSelection;
};

AccentCache &accentCache()
{
    static AccentCache s_cache;
    return s_cache;
}

QColor computeBlendedTreeSelection(const QColor &accent, bool dark)
{
    const QColor base = dark ? QColor(27, 27, 27) : QColor(255, 255, 255);
    const qreal alpha = dark ? 0.24 : 0.16;
    return QColor(int(base.red() * (1.0 - alpha) + accent.red() * alpha),
                  int(base.green() * (1.0 - alpha) + accent.green() * alpha),
                  int(base.blue() * (1.0 - alpha) + accent.blue() * alpha));
}

void ensureAccentCachePopulated()
{
    AccentCache &c = accentCache();
    if (c.valid)
        return;

#ifdef Q_OS_WIN
    c.darkAccent = readAccentPaletteEntry(AccentPaletteLight2).value_or(QColor(96, 205, 255));
    c.lightAccent = readAccentPaletteEntry(AccentPaletteDark1).value_or(QColor(0, 103, 192));
    c.darkSelection = readAccentPaletteEntry(AccentPaletteBase).value_or(QColor(0, 120, 212));
    c.lightSelection = c.lightAccent;
#else
    QColor sysAccent;
    if (QGuiApplication::instance()) {
        const QPalette sysPal = QGuiApplication::palette();
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        sysAccent = sysPal.color(QPalette::Accent);
#endif
        if (!sysAccent.isValid())
            sysAccent = sysPal.color(QPalette::Highlight);
    }
    if (!sysAccent.isValid())
        sysAccent = QColor(61, 174, 233);
    c.darkAccent = sysAccent;
    c.lightAccent = sysAccent;
    c.darkSelection = sysAccent;
    c.lightSelection = sysAccent;
#endif
    c.darkTreeSelection = computeBlendedTreeSelection(c.darkAccent, true);
    c.lightTreeSelection = computeBlendedTreeSelection(c.lightAccent, false);
    c.valid = true;
}

} // namespace

namespace ThemeSupport {

void invalidateAccentCache()
{
    accentCache().valid = false;
}

QColor queryWindowsAccentColor(bool dark)
{
    ensureAccentCachePopulated();
    const AccentCache &c = accentCache();
    return dark ? c.darkAccent : c.lightAccent;
}

QColor queryWindowsSelectionAccentColor(bool dark)
{
    ensureAccentCachePopulated();
    const AccentCache &c = accentCache();
    return dark ? c.darkSelection : c.lightSelection;
}

QColor blendedTreeSelectionColor(bool dark)
{
    ensureAccentCachePopulated();
    const AccentCache &c = accentCache();
    return dark ? c.darkTreeSelection : c.lightTreeSelection;
}

} // namespace ThemeSupport
