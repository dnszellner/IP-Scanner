// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QString>

class QComboBox;
class QStyle;

/// Internal helpers shared by the ThemeManager implementation files
/// (ThemeManager.cpp, ThemePalettes.cpp, ThemeStyleSheets.cpp, ThemeStyle.cpp).
namespace ThemeSupport {

// --- Accent colours -------------------------------------------------------

/// System accent used for controls, progress bars and focus borders
/// (Windows: Explorer\Accent\AccentPalette, otherwise a Fluent default).
QColor queryWindowsAccentColor(bool dark);

/// System accent used for selected popup items that carry white text.
QColor queryWindowsSelectionAccentColor(bool dark);

/// Accent blended over the tree view background; used for selected rows
/// in the native Windows 11 style (stylesheet and custom painting agree).
QColor blendedTreeSelectionColor(bool dark);

/// Clear cached Windows accent colors so the next query reads updated OS settings.
void invalidateAccentCache();

// --- Style objects --------------------------------------------------------

/// Wraps `baseStyle` so mnemonics only show while Alt is held, focus rectangles
/// are suppressed and the native accent colour is enforced.
QStyle *createProxyStyle(QStyle *baseStyle);

/// Returns true if `style` was created by createProxyStyle().
bool isProxyStyle(const QStyle *style);

/// Installs the accent-aware item delegate on a combo box (idempotent).
void ensureComboBoxDelegate(QComboBox *combo);

// --- Stylesheets ----------------------------------------------------------

/// Replaces the @CONTROLS_*@ and @SYS_*@ / @TREE_*@ placeholders of a theme stylesheet.
QString expandStyleSheet(QString css, bool dark);

} // namespace ThemeSupport
