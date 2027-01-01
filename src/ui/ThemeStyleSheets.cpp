// SPDX-License-Identifier: GPL-3.0-or-later
#include "ThemeManager.h"
#include "ThemeSupport.h"

#include <QBuffer>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPair>
#include <QPixmap>
#include <QPolygonF>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>

using ThemeSupport::queryWindowsAccentColor;
using ThemeSupport::queryWindowsSelectionAccentColor;

// ---------------------------------------------------------------------------
// Stylesheets
// ---------------------------------------------------------------------------

namespace {

struct ControlColors {
    QString text, field, fieldBorder, fieldBottom, focusBorder, accent, accentText;
    QString btn, btnBorder, btnHover, btnPressed, disabledBg, disabledText;
    QString popup, popupBorder, selection, selectionText, hover, group, arrow;
    int radius = 6;       // buttons / inputs
    int groupRadius = 8;  // group boxes / popups
    int itemRadius = 4;   // popup items
};

// Renders a crisp chevron once and returns its file path (used for combo / spin arrows).
// Stylesheet images cannot be tinted, so one file is generated per colour and direction.
QString chevronFile(const QString &color, bool up)
{
    QString baseCache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (baseCache.isEmpty())
        baseCache = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    QString dir;
    if (!baseCache.isEmpty()) {
        dir = baseCache + QStringLiteral("/theme");
    } else {
        static QTemporaryDir s_fallbackThemeDir;
        dir = s_fallbackThemeDir.isValid() ? s_fallbackThemeDir.path() : QDir::tempPath();
    }
    QDir().mkpath(dir);
    QString hex = color;
    hex.remove(QLatin1Char('#'));
    const QString path = QStringLiteral("%1/chevron-%2-%3.png")
                             .arg(dir, up ? QStringLiteral("up") : QStringLiteral("down"), hex);
    if (!QFileInfo::exists(path)) {
        QPixmap pm(40, 40);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(color), 5.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const qreal y1 = up ? 25.0 : 15.0;
        const qreal y2 = up ? 15.0 : 25.0;
        p.drawPolyline(QPolygonF{QPointF(9, y1), QPointF(20, y2), QPointF(31, y1)});
        p.end();

        QByteArray pngBytes;
        QBuffer buf(&pngBytes);
        if (buf.open(QIODevice::WriteOnly) && pm.save(&buf, "PNG")) {
            QSaveFile saveFile(path);
            if (saveFile.open(QIODevice::WriteOnly)) {
                saveFile.write(pngBytes);
                saveFile.commit();
            }
        }
    }
    return path;
}

QString controlsCss(const ControlColors &c)
{
    QString css = QStringLiteral(R"(
        QPushButton {
            background-color: @btn@; color: @text@;
            border: 1px solid @btnBorder@; border-radius: @r@px;
            padding: 6px 16px; min-height: 20px;
        }
        QPushButton:hover { background-color: @btnHover@; }
        QPushButton:pressed { background-color: @btnPressed@; }
        QPushButton:default { background-color: @accent@; color: @accentText@; border-color: @accent@; }
        QPushButton:disabled { background-color: @disabledBg@; color: @disabledText@; border-color: @disabledBg@; }

        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
            background-color: @field@; color: @text@;
            border: 1px solid @fieldBorder@;
            border-radius: @r@px; padding: 5px 10px; min-height: 20px;
            selection-background-color: @accent@; selection-color: @accentText@;
        }
        QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover {
            border: 1px solid @fieldBottom@;
        }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QComboBox:on {
            border: 1px solid @accent@;
        }
        QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled {
            background-color: @disabledBg@; color: @disabledText@; border: 1px solid @disabledBg@;
        }

        QComboBox { padding-right: 28px; }
        QComboBox:editable { padding: 4px 2px 4px 8px; }
        QComboBox:editable QLineEdit, QComboBox:editable QLineEdit:hover, QComboBox:editable QLineEdit:focus {
            background-color: transparent;
            border: none;
            border-radius: 0px;
            padding: 0px;
            margin: 0px;
            color: @text@;
            selection-background-color: @accent@;
            selection-color: @accentText@;
        }
        QLineEdit QToolButton, QLineEdit QToolButton:hover, QLineEdit QToolButton:pressed {
            background: transparent;
            border: none;
            padding: 0px;
        }
        QComboBox::drop-down {
            subcontrol-origin: padding; subcontrol-position: center right;
            width: 24px; border: none; background: transparent;
        }
        QComboBox::down-arrow { image: url("@down@"); width: 10px; height: 10px; }
        QComboBox QAbstractItemView {
            background-color: @popup@; color: @text@;
            border: 1px solid @popupBorder@; border-radius: @gr@px;
            padding: 4px; outline: 0;
            selection-background-color: @selection@; selection-color: @selectionText@;
        }
        QComboBox QAbstractItemView::item {
            padding: 6px 10px; min-height: 22px; border-radius: @ir@px;
            background-color: transparent; color: @text@;
        }
        QComboBox QAbstractItemView::item:hover {
            background-color: @hover@; color: @text@;
        }
        QComboBox QAbstractItemView::item:selected,
        QComboBox QAbstractItemView::item:selected:hover,
        QComboBox QAbstractItemView::item:checked {
            background-color: @selection@; color: @selectionText@;
            font-weight: 600;
        }

        QSpinBox, QDoubleSpinBox { padding-right: 28px; }
        QSpinBox::up-button, QDoubleSpinBox::up-button {
            subcontrol-origin: border; subcontrol-position: top right;
            width: 22px; border: none; background: transparent;
            margin: 2px 2px 0 0; border-top-right-radius: @ir@px;
        }
        QSpinBox::down-button, QDoubleSpinBox::down-button {
            subcontrol-origin: border; subcontrol-position: bottom right;
            width: 22px; border: none; background: transparent;
            margin: 0 2px 2px 0; border-bottom-right-radius: @ir@px;
        }
        QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover,
        QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover { background-color: @hover@; }
        QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url("@up@"); width: 8px; height: 8px; }
        QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url("@down@"); width: 8px; height: 8px; }

        QGroupBox {
            border: 1px solid @group@; border-radius: @gr@px;
            margin-top: 12px; padding: 14px 10px 8px 10px;
        }
        QGroupBox::title {
            subcontrol-origin: margin; subcontrol-position: top left;
            left: 12px; padding: 0 6px;
        }
    )");

    const QPair<QString, QString> tokens[] = {
        {QStringLiteral("@btnBorder@"), c.btnBorder},   {QStringLiteral("@btnHover@"), c.btnHover},
        {QStringLiteral("@btnPressed@"), c.btnPressed}, {QStringLiteral("@btn@"), c.btn},
        {QStringLiteral("@text@"), c.text},             {QStringLiteral("@accentText@"), c.accentText},
        {QStringLiteral("@accent@"), c.accent},         {QStringLiteral("@disabledBg@"), c.disabledBg},
        {QStringLiteral("@disabledText@"), c.disabledText},
        {QStringLiteral("@fieldBorder@"), c.fieldBorder}, {QStringLiteral("@fieldBottom@"), c.fieldBottom},
        {QStringLiteral("@field@"), c.field},           {QStringLiteral("@focusBorder@"), c.focusBorder},
        {QStringLiteral("@popupBorder@"), c.popupBorder}, {QStringLiteral("@popup@"), c.popup},
        {QStringLiteral("@selectionText@"), c.selectionText}, {QStringLiteral("@selection@"), c.selection},
        {QStringLiteral("@hover@"), c.hover},           {QStringLiteral("@group@"), c.group},
        {QStringLiteral("@down@"), chevronFile(c.arrow, false)},
        {QStringLiteral("@up@"), chevronFile(c.arrow, true)},
        {QStringLiteral("@gr@"), QString::number(c.groupRadius)},
        {QStringLiteral("@ir@"), QString::number(c.itemRadius)},
        {QStringLiteral("@r@"), QString::number(c.radius)},
    };
    for (const auto &t : tokens)
        css.replace(t.first, t.second);
    return css;
}

} // namespace

namespace ThemeSupport {

// Replaces the @CONTROLS_*@ placeholders of a theme stylesheet with the generated control styling.
QString expandStyleSheet(QString css, bool dark)
{
    const QColor sysAccent = queryWindowsAccentColor(dark);
    const QColor sysSelect = queryWindowsSelectionAccentColor(dark);
    const QString sysAccentHex = sysAccent.name();
    const QString sysSelectHex = sysSelect.name();
    const QString lightHoverHex = QColor(
        (sysSelect.red() + 255 * 7) / 8,
        (sysSelect.green() + 255 * 7) / 8,
        (sysSelect.blue() + 255 * 7) / 8).name();

    const QString treeSelectHex = blendedTreeSelectionColor(dark).name();
    const QString treeHoverHex = dark ? QStringLiteral("#262626") : QStringLiteral("#F2F4F7");

    ControlColors win11 = dark
        ? ControlColors{"#FFFFFF", "#2D2D2D", "#454545", "#5A5A5A", sysAccentHex, sysAccentHex, "#000000",
                        "#343434", "#454545", "#3C3C3C", "#2A2A2A", "#2A2A2A", "#7A7A7A",
                        "#2C2C2C", "#4A4A4A", sysSelectHex, "#FFFFFF", "#3D3D3D", "#3A3A3A", "#C8C8C8", 5, 6, 4}
        : ControlColors{"#1B1B1B", "#FFFFFF", "#CCCCCC", "#999999", sysAccentHex, sysAccentHex, "#FFFFFF",
                        "#FFFFFF", "#CCCCCC", "#F5F5F5", "#EBEBEB", "#F5F5F5", "#A0A0A0",
                        "#FFFFFF", "#CCCCCC", sysSelectHex, "#FFFFFF", lightHoverHex, "#DCDCDC", "#505050", 5, 6, 4};
    ControlColors win10 = dark
        ? ControlColors{"#FFFFFF", "#202020", "#3C3C3C", "#3C3C3C", sysSelectHex, sysSelectHex, "#FFFFFF",
                        "#333333", "#444444", "#404040", "#2A2A2A", "#2B2B2B", "#777777",
                        "#1F1F1F", "#333333", sysSelectHex, "#FFFFFF", "#404040", "#3A3A3A", "#D0D0D0", 2, 2, 0}
        : ControlColors{"#000000", "#FFFFFF", "#CCCCCC", "#CCCCCC", sysSelectHex, sysSelectHex, "#FFFFFF",
                        "#E1E1E1", "#ADADAD", lightHoverHex, "#CCE4F7", "#F0F0F0", "#A0A0A0",
                        "#FFFFFF", "#CCCCCC", sysSelectHex, "#FFFFFF", lightHoverHex, "#D0D0D0", "#404040", 2, 2, 0};
    ControlColors fusion = dark
        ? ControlColors{"#D8D8D8", "#1E1E1E", "#484848", "#484848", "#2A7ADE", "#2A7ADE", "#FFFFFF",
                        "#3C3C3C", "#4E4E4E", "#464646", "#2E2E2E", "#303030", "#707070",
                        "#2D2D2D", "#484848", "#2A7ADE", "#FFFFFF", "#424242", "#484848", "#C0C0C0", 4, 5, 3}
        : ControlColors{"#202020", "#FFFFFF", "#C4C4C4", "#C4C4C4", "#308CC6", "#308CC6", "#FFFFFF",
                        "#F0F0F0", "#C0C0C0", "#F8F8F8", "#E4E4E4", "#F5F5F5", "#909090",
                        "#FFFFFF", "#C4C4C4", "#308CC6", "#FFFFFF", "#E8E8E8", "#CFCFCF", "#505050", 4, 5, 3};

    css.replace(QStringLiteral("@SYS_ACCENT_R@"), QString::number(sysAccent.red()));
    css.replace(QStringLiteral("@SYS_ACCENT_G@"), QString::number(sysAccent.green()));
    css.replace(QStringLiteral("@SYS_ACCENT_B@"), QString::number(sysAccent.blue()));
    css.replace(QStringLiteral("@SYS_ACCENT_HEX@"), sysAccentHex);
    css.replace(QStringLiteral("@SYS_SELECT_HEX@"), sysSelectHex);
    css.replace(QStringLiteral("@TREE_SELECT_HEX@"), treeSelectHex);
    css.replace(QStringLiteral("@TREE_HOVER_HEX@"), treeHoverHex);
    css.replace(QStringLiteral("@CONTROLS_WIN11@"), controlsCss(win11));
    css.replace(QStringLiteral("@CONTROLS_WIN10@"), controlsCss(win10));
    css.replace(QStringLiteral("@CONTROLS_FUSION@"), controlsCss(fusion));
    return css;
}

} // namespace ThemeSupport

QString ThemeManager::buildWin11DarkStyleSheet()
{
    // Native Windows 11 Fluent dark container styling
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: transparent;
            color: #FFFFFF;
        }
        QMenuBar {
            background-color: transparent;
            color: #FFFFFF;
            border-bottom: none;
            padding: 4px 6px;
        }
        QMenuBar::item {
            background: transparent;
            color: #FFFFFF;
            padding: 6px 12px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: rgba(255, 255, 255, 0.08);
        }
        QMenu {
            background-color: #2C2C2C;
            color: #FFFFFF;
            border: 1px solid #383838;
            border-radius: 8px;
            padding: 6px;
        }
        QMenu::item {
            padding: 8px 30px 8px 26px;
            border: 1px solid transparent;
            border-radius: 4px;
            margin: 2px 3px;
        }
        QMenu::item:selected {
            background-color: #383838;
        }
        QMenu::item:checked {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.24);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #FFFFFF;
        }
        QMenu::item:checked:selected {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.36);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #FFFFFF;
        }
        QMenu::item:disabled {
            color: #7A7A7A;
            background-color: transparent;
        }
        QMenu::separator {
            height: 1px;
            background: #3A3A3A;
            margin: 5px 8px;
        }
        QToolBar {
            background-color: transparent;
            border-bottom: 1px solid rgba(255, 255, 255, 0.08);
            spacing: 6px;
            padding: 4px 6px;
        }
        QToolBar::separator {
            width: 1px;
            background-color: #3A3A3A;
            margin: 4px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 3px 7px;
        }
        QToolButton:hover {
            background-color: rgba(255, 255, 255, 0.08);
            border-color: rgba(255, 255, 255, 0.12);
        }
        QToolButton:pressed {
            background-color: rgba(255, 255, 255, 0.05);
        }
        QToolButton:checked {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.24);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #FFFFFF;
        }
        QToolButton:checked:hover {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.34);
            border: 1px solid @SYS_ACCENT_HEX@;
        }
        QTabWidget::pane {
            border: none;
            border-top: 1px solid #2D2D2D;
            background-color: #1B1B1B;
            border-radius: 0px;
            top: -1px;
        }
        QTabBar::tab {
            background-color: transparent;
            color: #9D9D9D;
            border: 1px solid transparent;
            border-bottom: none;
            padding: 8px 18px;
            margin-right: 4px;
            border-top-left-radius: 5px;
            border-top-right-radius: 5px;
        }
        QTabBar::tab:first {
            margin-left: 6px;
        }
        QTabBar::tab:selected {
            background-color: #202020;
            color: #FFFFFF;
            border: 1px solid #2D2D2D;
            border-bottom: 1px solid #202020;
            font-weight: 600;
        }
        QTabBar::tab:hover:!selected {
            background-color: rgba(255, 255, 255, 0.05);
            color: #E0E0E0;
        }
        QTreeView {
            background-color: #1B1B1B;
            alternate-background-color: #222222;
            color: #FFFFFF;
            border: none;
            show-decoration-selected: 1;
            selection-background-color: @TREE_SELECT_HEX@;
            selection-color: #FFFFFF;
            outline: none;
        }
        QTreeView::item {
            padding: 6px 8px;
            min-height: 22px;
            border: none;
            border-radius: 0px;
        }
        QTreeView::item:hover:!selected {
            background-color: @TREE_HOVER_HEX@;
            border: none;
            border-radius: 0px;
        }
        QTreeView::item:selected,
        QTreeView::item:selected:hover {
            background-color: @TREE_SELECT_HEX@;
            color: #FFFFFF;
            border: none;
            border-radius: 0px;
        }
        QHeaderView::section {
            background-color: #202020;
            color: #C8C8C8;
            padding: 8px 12px;
            border: none;
            border-right: 1px solid #2D2D2D;
            border-bottom: 1px solid #2D2D2D;
            font-weight: 600;
        }
        QHeaderView::section:hover {
            background-color: #282828;
            color: #FFFFFF;
        }
        @CONTROLS_WIN11@
        QStatusBar {
            background-color: transparent;
            color: #A0A0A0;
            border-top: 1px solid rgba(255, 255, 255, 0.08);
            padding: 4px 8px;
        }
        QStatusBar QLabel {
            padding: 2px 6px;
        }
        QProgressBar {
            background-color: #282828;
            border: 1px solid #383838;
            border-radius: 4px;
            text-align: center;
        }
        QProgressBar::chunk {
            background-color: @SYS_ACCENT_HEX@;
            border-radius: 3px;
        }
        QToolTip {
            background-color: #2C2C2C;
            color: #FFFFFF;
            border: 1px solid #383838;
            border-radius: 4px;
            padding: 6px 10px;
        }
    )");
}

QString ThemeManager::buildWin11LightStyleSheet()
{
    // Native Windows 11 Fluent light container styling
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: transparent;
            color: #1B1B1B;
        }
        QMenuBar {
            background-color: transparent;
            color: #1B1B1B;
            border-bottom: none;
            padding: 4px 6px;
        }
        QMenuBar::item {
            background: transparent;
            color: #1B1B1B;
            padding: 6px 12px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: rgba(0, 0, 0, 0.06);
        }
        QMenu {
            background-color: #FFFFFF;
            color: #1B1B1B;
            border: 1px solid #E5E5E5;
            border-radius: 8px;
            padding: 6px;
        }
        QMenu::item {
            padding: 8px 30px 8px 26px;
            border: 1px solid transparent;
            border-radius: 4px;
            margin: 2px 3px;
        }
        QMenu::item:selected {
            background-color: #F0F0F0;
        }
        QMenu::item:checked {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.14);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #1B1B1B;
        }
        QMenu::item:checked:selected {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.24);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #1B1B1B;
        }
        QMenu::item:disabled {
            color: #A0A0A0;
            background-color: transparent;
        }
        QMenu::separator {
            height: 1px;
            background: #EAEAEA;
            margin: 5px 8px;
        }
        QToolBar {
            background-color: transparent;
            border-bottom: 1px solid rgba(0, 0, 0, 0.08);
            spacing: 6px;
            padding: 4px 6px;
        }
        QToolBar::separator {
            width: 1px;
            background-color: #E0E0E0;
            margin: 4px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 3px 7px;
        }
        QToolButton:hover {
            background-color: rgba(0, 0, 0, 0.06);
            border-color: rgba(0, 0, 0, 0.1);
        }
        QToolButton:pressed {
            background-color: rgba(0, 0, 0, 0.04);
        }
        QToolButton:checked {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.16);
            border: 1px solid @SYS_ACCENT_HEX@;
            color: #000000;
        }
        QToolButton:checked:hover {
            background-color: rgba(@SYS_ACCENT_R@, @SYS_ACCENT_G@, @SYS_ACCENT_B@, 0.24);
            border: 1px solid @SYS_ACCENT_HEX@;
        }
        QTabWidget::pane {
            border: none;
            border-top: 1px solid #E0E0E0;
            background-color: #FFFFFF;
            border-radius: 0px;
            top: -1px;
        }
        QTabBar::tab {
            background-color: transparent;
            color: #606060;
            border: 1px solid transparent;
            border-bottom: none;
            padding: 8px 18px;
            margin-right: 4px;
            border-top-left-radius: 5px;
            border-top-right-radius: 5px;
        }
        QTabBar::tab:first {
            margin-left: 6px;
        }
        QTabBar::tab:selected {
            background-color: #F3F3F3;
            color: #1B1B1B;
            border: 1px solid #E0E0E0;
            border-bottom: 1px solid #F3F3F3;
            font-weight: 600;
        }
        QTabBar::tab:hover:!selected {
            background-color: rgba(0, 0, 0, 0.04);
            color: #202020;
        }
        QTreeView {
            background-color: #FFFFFF;
            alternate-background-color: #F9F9F9;
            color: #1B1B1B;
            border: none;
            show-decoration-selected: 1;
            selection-background-color: @TREE_SELECT_HEX@;
            selection-color: #1B1B1B;
            outline: none;
        }
        QTreeView::item {
            padding: 6px 8px;
            min-height: 22px;
            border: none;
            border-radius: 0px;
        }
        QTreeView::item:hover:!selected {
            background-color: @TREE_HOVER_HEX@;
            border: none;
            border-radius: 0px;
        }
        QTreeView::item:selected,
        QTreeView::item:selected:hover {
            background-color: @TREE_SELECT_HEX@;
            color: #1B1B1B;
            border: none;
            border-radius: 0px;
        }
        QHeaderView::section {
            background-color: #F3F3F3;
            color: #404040;
            padding: 8px 12px;
            border: none;
            border-right: 1px solid #E5E5E5;
            border-bottom: 1px solid #E5E5E5;
            font-weight: 600;
        }
        QHeaderView::section:hover {
            background-color: #EBEBEB;
        }
        @CONTROLS_WIN11@
        QStatusBar {
            background-color: transparent;
            color: #505050;
            border-top: 1px solid rgba(0, 0, 0, 0.08);
            padding: 4px 8px;
        }
        QStatusBar QLabel {
            padding: 2px 6px;
        }
        QProgressBar {
            background-color: #EAEAEA;
            border: 1px solid #E0E0E0;
            border-radius: 4px;
            text-align: center;
        }
        QProgressBar::chunk {
            background-color: @SYS_ACCENT_HEX@;
            border-radius: 3px;
        }
        QToolTip {
            background-color: #FFFFFF;
            color: #1B1B1B;
            border: 1px solid #E5E5E5;
            border-radius: 4px;
            padding: 6px 10px;
        }
    )");
}

QString ThemeManager::buildWin10DarkStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QDialog { background-color: #191919; color: #FFFFFF; }
        QMenuBar { background-color: #191919; color: #FFFFFF; border-bottom: none; padding: 4px 6px; }
        QMenuBar::item { padding: 5px 12px; }
        QMenuBar::item:selected { background-color: #333333; }
        QMenu { background-color: #1F1F1F; color: #FFFFFF; border: 1px solid #333333; padding: 5px; }
        QMenu::item { padding: 7px 26px 7px 22px; border: 1px solid transparent; }
        QMenu::item:selected { background-color: #0078D7; }
        QMenu::item:checked { background-color: rgba(0, 120, 215, 0.28); border: 1px solid #0078D7; color: #FFFFFF; }
        QMenu::item:checked:selected { background-color: #0078D7; border: 1px solid #0078D7; color: #FFFFFF; }
        QMenu::item:disabled { color: #777777; background-color: transparent; }
        QToolBar { background-color: #191919; border-bottom: 1px solid #2B2B2B; spacing: 5px; padding: 4px 6px; }
        QToolButton { border: 1px solid transparent; border-radius: 2px; padding: 3px 7px; }
        QToolButton:checked { background-color: rgba(0, 120, 215, 0.28); border: 1px solid #0078D7; color: #FFFFFF; }
        QToolButton:checked:hover { background-color: rgba(0, 120, 215, 0.38); border: 1px solid #0078D7; }
        QTabWidget::pane { border: 1px solid #333333; background-color: #202020; }
        QTabBar::tab { background-color: #252525; color: #A0A0A0; border: 1px solid #333333; padding: 7px 16px; margin-right: 2px; }
        QTabBar::tab:selected { background-color: #202020; color: #FFFFFF; border-bottom: none; }
        QTreeView::item { padding: 4px 6px; }
        QHeaderView::section { background-color: #202020; color: #FFFFFF; border: none; border-right: 1px solid #333333; border-bottom: 1px solid #333333; padding: 6px 10px; }
        @CONTROLS_WIN10@
        QStatusBar { padding: 4px 8px; }
        QStatusBar QLabel { padding: 2px 6px; }
        QProgressBar { text-align: center; border-radius: 2px; }
        QToolTip { padding: 6px 10px; }
    )");
}

QString ThemeManager::buildWin10LightStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QDialog { background-color: #F0F0F0; color: #000000; }
        QMenuBar { background-color: #F0F0F0; color: #000000; border-bottom: none; padding: 4px 6px; }
        QMenuBar::item { padding: 5px 12px; }
        QMenuBar::item:selected { background-color: #E0E0E0; }
        QMenu { background-color: #FFFFFF; color: #000000; border: 1px solid #CCCCCC; padding: 5px; }
        QMenu::item { padding: 7px 26px 7px 22px; border: 1px solid transparent; }
        QMenu::item:selected { background-color: #0078D7; color: #FFFFFF; }
        QMenu::item:checked { background-color: rgba(0, 120, 215, 0.16); border: 1px solid #0078D7; color: #000000; }
        QMenu::item:checked:selected { background-color: #0078D7; border: 1px solid #0078D7; color: #FFFFFF; }
        QMenu::item:disabled { color: #A0A0A0; background-color: transparent; }
        QToolBar { background-color: #F0F0F0; border-bottom: 1px solid #D0D0D0; spacing: 5px; padding: 4px 6px; }
        QToolButton { border: 1px solid transparent; border-radius: 2px; padding: 3px 7px; }
        QToolButton:checked { background-color: rgba(0, 120, 215, 0.16); border: 1px solid #0078D7; color: #000000; }
        QToolButton:checked:hover { background-color: rgba(0, 120, 215, 0.24); border: 1px solid #0078D7; }
        QTabWidget::pane { border: 1px solid #CCCCCC; background-color: #FFFFFF; }
        QTabBar::tab { background-color: #E8E8E8; color: #505050; border: 1px solid #CCCCCC; padding: 7px 16px; margin-right: 2px; }
        QTabBar::tab:selected { background-color: #FFFFFF; color: #000000; border-bottom: none; }
        QTreeView::item { padding: 4px 6px; }
        QHeaderView::section { background-color: #F0F0F0; color: #202020; border: none; border-right: 1px solid #CCCCCC; border-bottom: 1px solid #CCCCCC; padding: 6px 10px; }
        @CONTROLS_WIN10@
        QStatusBar { padding: 4px 8px; }
        QStatusBar QLabel { padding: 2px 6px; }
        QProgressBar { text-align: center; border-radius: 2px; }
        QToolTip { padding: 6px 10px; }
    )");
}

QString ThemeManager::buildKdeStyleSheet()
{
    // On Linux, any stylesheet rule targeting QMenuBar::item, QMenu::item, QTabBar::tab,
    // QHeaderView::section, QTreeView::item, etc. forces Qt to replace the native style
    // (Breeze, Klassy, Oxygen, Fusion, ...) with QStyleSheetStyle, breaking native menus,
    // hover/selection highlights, rounded corners, and spacing.
    return QString();
}

QString ThemeManager::buildFusionDarkStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: #353535;
            color: #D8D8D8;
        }
        QMenuBar {
            background-color: #2F2F2F;
            color: #D8D8D8;
            border-bottom: 1px solid #242424;
            padding: 4px 6px;
        }
        QMenuBar::item {
            background: transparent;
            color: #D8D8D8;
            padding: 6px 12px;
            border-radius: 3px;
        }
        QMenuBar::item:selected {
            background-color: #484848;
            color: #FFFFFF;
        }
        QMenuBar::item:pressed {
            background-color: #2A7ADE;
            color: #FFFFFF;
        }
        QMenu {
            background-color: #2D2D2D;
            color: #D8D8D8;
            border: 1px solid #484848;
            padding: 5px;
            border-radius: 4px;
        }
        QMenu::item {
            padding: 7px 28px 7px 24px;
            border: 1px solid transparent;
            border-radius: 3px;
            margin: 1px 2px;
        }
        QMenu::item:selected {
            background-color: #2A7ADE;
            color: #FFFFFF;
        }
        QMenu::item:checked {
            background-color: rgba(42, 122, 222, 0.26);
            border: 1px solid #2A7ADE;
            color: #FFFFFF;
        }
        QMenu::item:checked:selected {
            background-color: #2A7ADE;
            border: 1px solid #2A7ADE;
            color: #FFFFFF;
        }
        QMenu::item:disabled {
            color: #707070;
            background-color: transparent;
        }
        QMenu::separator {
            height: 1px;
            background-color: #444444;
            margin: 4px 6px;
        }
        QToolBar {
            background-color: #353535;
            border-bottom: 1px solid #242424;
            spacing: 6px;
            padding: 4px 6px;
        }
        QToolBar::separator {
            width: 1px;
            background-color: #484848;
            margin: 4px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 3px 7px;
        }
        QToolButton:hover {
            background-color: #424242;
            border-color: #555555;
        }
        QToolButton:pressed {
            background-color: #2A2A2A;
            border-color: #222222;
        }
        QToolButton:checked {
            background-color: rgba(61, 142, 201, 0.28);
            border-color: #3D8EC9;
            color: #FFFFFF;
        }
        QToolButton:checked:hover {
            background-color: rgba(61, 142, 201, 0.38);
            border-color: #4DA0DB;
        }
        QTabWidget::pane {
            border: 1px solid #444444;
            background-color: #1E1E1E;
            top: -1px;
        }
        QTabBar::tab {
            background-color: #2D2D2D;
            color: #A0A0A0;
            border: 1px solid #444444;
            border-bottom: none;
            padding: 7px 16px;
            margin-right: 3px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background-color: #1E1E1E;
            color: #FFFFFF;
            border-color: #555555;
            border-bottom: 1px solid #1E1E1E;
            font-weight: 600;
        }
        QTabBar::tab:hover:!selected {
            background-color: #383838;
            color: #D0D0D0;
        }
        QTreeView {
            background-color: #1E1E1E;
            alternate-background-color: #252526;
            color: #D8D8D8;
            border: 1px solid #333333;
            show-decoration-selected: 1;
            selection-background-color: #0E639C;
            selection-color: #FFFFFF;
            outline: none;
        }
        QTreeView::branch:selected {
            background-color: #0E639C;
        }
        QTreeView::item {
            padding: 4px 6px;
        }
        QHeaderView::section {
            background-color: #2D2D2D;
            color: #C0C0C0;
            padding: 6px 10px;
            border: none;
            border-right: 1px solid #3E3E3E;
            border-bottom: 1px solid #3E3E3E;
            font-weight: 600;
        }
        QHeaderView::section:hover {
            background-color: #383838;
            color: #FFFFFF;
        }
        @CONTROLS_FUSION@
        QStatusBar {
            background-color: #2D2D2D;
            color: #A0A0A0;
            border-top: 1px solid #242424;
            padding: 4px 8px;
        }
        QStatusBar QLabel {
            padding: 2px 6px;
        }
        QProgressBar {
            background-color: #1E1E1E;
            color: #D8D8D8;
            border: 1px solid #484848;
            border-radius: 3px;
            text-align: center;
        }
        QProgressBar::chunk {
            background-color: #2A7ADE;
            border-radius: 2px;
        }
        QScrollBar:vertical {
            background: #252526;
            width: 12px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #484848;
            min-height: 24px;
            border-radius: 4px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover {
            background: #5A5A5A;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
            width: 0;
        }
        QToolTip {
            background-color: #2A2A2A;
            color: #D8D8D8;
            border: 1px solid #484848;
            border-radius: 3px;
            padding: 6px 10px;
        }
    )");
}

QString ThemeManager::buildFusionLightStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: #F0F0F0;
            color: #202020;
        }
        QMenuBar {
            background-color: #E6E6E6;
            color: #202020;
            border-bottom: 1px solid #D0D0D0;
            padding: 4px 6px;
        }
        QMenuBar::item {
            background: transparent;
            color: #202020;
            padding: 6px 12px;
            border-radius: 3px;
        }
        QMenuBar::item:selected {
            background-color: #DADADA;
        }
        QMenuBar::item:pressed {
            background-color: #308CC6;
            color: #FFFFFF;
        }
        QMenu {
            background-color: #FFFFFF;
            color: #202020;
            border: 1px solid #C4C4C4;
            padding: 5px;
            border-radius: 4px;
        }
        QMenu::item {
            padding: 7px 28px 7px 24px;
            border: 1px solid transparent;
            border-radius: 3px;
            margin: 1px 2px;
        }
        QMenu::item:selected {
            background-color: #308CC6;
            color: #FFFFFF;
        }
        QMenu::item:checked {
            background-color: rgba(48, 140, 198, 0.18);
            border: 1px solid #308CC6;
            color: #202020;
        }
        QMenu::item:checked:selected {
            background-color: #308CC6;
            border: 1px solid #308CC6;
            color: #FFFFFF;
        }
        QMenu::item:disabled {
            color: #909090;
            background-color: transparent;
        }
        QMenu::separator {
            height: 1px;
            background-color: #E0E0E0;
            margin: 4px 6px;
        }
        QToolBar {
            background-color: #F0F0F0;
            border-bottom: 1px solid #D0D0D0;
            spacing: 6px;
            padding: 4px 6px;
        }
        QToolBar::separator {
            width: 1px;
            background-color: #C0C0C0;
            margin: 4px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 3px 7px;
        }
        QToolButton:hover {
            background-color: #E2E2E2;
            border-color: #C0C0C0;
        }
        QToolButton:pressed {
            background-color: #D4D4D4;
        }
        QToolButton:checked {
            background-color: rgba(0, 108, 190, 0.15);
            border-color: #006CBE;
            color: #000000;
        }
        QToolButton:checked:hover {
            background-color: rgba(0, 108, 190, 0.22);
            border-color: #005A9E;
        }
        QTabWidget::pane {
            border: 1px solid #C4C4C4;
            background-color: #FFFFFF;
            top: -1px;
        }
        QTabBar::tab {
            background-color: #E4E4E4;
            color: #505050;
            border: 1px solid #C4C4C4;
            border-bottom: none;
            padding: 7px 16px;
            margin-right: 3px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background-color: #FFFFFF;
            color: #202020;
            border-color: #B0B0B0;
            border-bottom: 1px solid #FFFFFF;
            font-weight: 600;
        }
        QTabBar::tab:hover:!selected {
            background-color: #ECECEC;
            color: #202020;
        }
        QTreeView {
            background-color: #FFFFFF;
            alternate-background-color: #F7F7F7;
            color: #202020;
            border: 1px solid #D0D0D0;
            show-decoration-selected: 1;
            selection-background-color: #308CC6;
            selection-color: #FFFFFF;
            outline: none;
        }
        QTreeView::branch:selected {
            background-color: #308CC6;
        }
        QTreeView::item {
            padding: 4px 6px;
        }
        QHeaderView::section {
            background-color: #E8E8E8;
            color: #303030;
            padding: 6px 10px;
            border: none;
            border-right: 1px solid #D0D0D0;
            border-bottom: 1px solid #D0D0D0;
            font-weight: 600;
        }
        QHeaderView::section:hover {
            background-color: #DFDFDF;
        }
        @CONTROLS_FUSION@
        QStatusBar {
            background-color: #E6E6E6;
            color: #505050;
            border-top: 1px solid #D0D0D0;
            padding: 4px 8px;
        }
        QStatusBar QLabel {
            padding: 2px 6px;
        }
        QProgressBar {
            background-color: #EAEAEA;
            color: #202020;
            border: 1px solid #C4C4C4;
            border-radius: 3px;
            text-align: center;
        }
        QProgressBar::chunk {
            background-color: #308CC6;
            border-radius: 2px;
        }
        QScrollBar:vertical {
            background: #F4F4F4;
            width: 12px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #C8C8C8;
            min-height: 24px;
            border-radius: 4px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover {
            background: #AFAFAF;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
            width: 0;
        }
        QToolTip {
            background-color: #FFFFDC;
            color: #202020;
            border: 1px solid #C4C4C4;
            border-radius: 3px;
            padding: 6px 10px;
        }
    )");
}
