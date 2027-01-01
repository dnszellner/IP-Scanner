// SPDX-License-Identifier: GPL-3.0-or-later
#include "ThemeSupport.h"
#include "ThemeManager.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QPainter>
#include <QPolygonF>
#include <QProxyStyle>
#include <QStyle>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QTabWidget>

using ThemeSupport::blendedTreeSelectionColor;
using ThemeSupport::queryWindowsAccentColor;
using ThemeSupport::queryWindowsSelectionAccentColor;

namespace {

class AltMnemonicProxyStyle : public QProxyStyle
{
public:
    explicit AltMnemonicProxyStyle(QStyle *baseStyle)
        : QProxyStyle(baseStyle)
    {
        if (baseStyle && !baseStyle->objectName().isEmpty()) {
            setObjectName(baseStyle->objectName());
        }
    }

    int styleHint(StyleHint hint,
                  const QStyleOption *option = nullptr,
                  const QWidget *widget = nullptr,
                  QStyleHintReturn *returnData = nullptr) const override
    {
        if (hint == QStyle::SH_UnderlineShortcut) {
            return ThemeManager::instance().isAltPressed() ? 1 : 0;
        }
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }

    void polish(QPalette &pal) override
    {
        QProxyStyle::polish(pal);
        applyNativeAccent(pal);
    }

    void polish(QWidget *widget) override
    {
        QProxyStyle::polish(widget);
#if defined(Q_OS_WIN) && QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        if (widget && ThemeManager::instance().styleMode() == StyleMode::Native) {
            const bool dark = ThemeManager::instance().isDarkMode();
            const QColor accent = queryWindowsAccentColor(dark);
            QPalette pal = widget->palette();
            if (pal.color(QPalette::Active, QPalette::Accent) != accent ||
                pal.color(QPalette::Inactive, QPalette::Accent) != accent) {
                pal.setColor(QPalette::Active, QPalette::Accent, accent);
                pal.setColor(QPalette::Inactive, QPalette::Accent, accent);
                widget->setPalette(pal);
            }
        }
#endif
    }

    void drawPrimitive(PrimitiveElement element,
                       const QStyleOption *option,
                       QPainter *painter,
                       const QWidget *widget = nullptr) const override
    {
        if (element == QStyle::PE_FrameFocusRect) {
            return;
        }
#ifndef Q_OS_WIN
        if (isLinuxNativeMode() && !isBreezeBase() && option && painter) {
            if (element == QStyle::PE_PanelMenuBar || element == QStyle::PE_PanelToolBar) {
                painter->fillRect(option->rect, option->palette.window());
                return;
            }
        }
#endif
        if (element == QStyle::PE_IndicatorBranch && option && painter) {
            const bool isFusion = (ThemeManager::instance().styleMode() == StyleMode::Fusion);
#ifdef Q_OS_WIN
            const bool interceptBranch = true;
#else
            const bool interceptBranch = isFusion;
#endif
            if (interceptBranch) {
                const bool hasChildren = (option->state & QStyle::State_Children) != 0;
                if (!hasChildren)
                    return;

                const bool dark = ThemeManager::instance().isDarkMode();
                const bool isOpen = (option->state & QStyle::State_Open) != 0;
                const bool isHover = (option->state & QStyle::State_MouseOver) != 0;
                const bool isSelected = (option->state & QStyle::State_Selected) != 0;

                QColor chevronColor;
                if (dark) {
                    chevronColor = (isHover || isSelected) ? QColor(255, 255, 255) : QColor(185, 192, 200);
                } else {
                    chevronColor = (isFusion && isSelected)
                        ? QColor(255, 255, 255)
                        : ((isHover || isSelected) ? QColor(27, 27, 27) : QColor(95, 102, 112));
                }

                const QRectF r(option->rect);
                const qreal cx = r.center().x();
                const qreal cy = r.center().y();
                const qreal arm = 3.5;

                QPolygonF chevron;
                if (isOpen) {
                    chevron << QPointF(cx - arm, cy - arm * 0.55)
                            << QPointF(cx,       cy + arm * 0.60)
                            << QPointF(cx + arm, cy - arm * 0.55);
                } else {
                    chevron << QPointF(cx - arm * 0.55, cy - arm)
                            << QPointF(cx + arm * 0.60, cy)
                            << QPointF(cx - arm * 0.55, cy + arm);
                }

                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);
                painter->setPen(QPen(chevronColor, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter->setBrush(Qt::NoBrush);
                painter->drawPolyline(chevron);
                painter->restore();
                return;
            }
        }
        if (element == QStyle::PE_PanelItemViewItem && option && painter && widget && widget->inherits("QTreeView")) {
            const bool isFusion = (ThemeManager::instance().styleMode() == StyleMode::Fusion);
#ifdef Q_OS_WIN
            const bool interceptTreePanel = true;
#else
            const bool interceptTreePanel = isFusion;
#endif
            if (interceptTreePanel) {
                if (const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
                    const bool selected = (vopt->state & QStyle::State_Selected);
                    const bool hover = (vopt->state & QStyle::State_MouseOver);
                    const bool dark = ThemeManager::instance().isDarkMode();
                    if (selected) {
                        QColor fill;
                        if (isFusion)
                            fill = dark ? QColor(14, 99, 156) : QColor(48, 140, 198);
                        else
                            fill = blendedTreeSelectionColor(dark);
                        painter->fillRect(vopt->rect, fill);
                        return;
                    }
                    if (hover) {
                        const QColor fill = dark ? QColor(38, 38, 38) : QColor(242, 244, 247);
                        painter->fillRect(vopt->rect, fill);
                        return;
                    }
                    if (vopt->features & QStyleOptionViewItem::Alternate) {
                        painter->fillRect(vopt->rect, vopt->palette.alternateBase());
                        return;
                    }
                    return;
                }
            }
        }
        enforceOptionAccent(option);
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }

    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override
    {
#ifdef Q_OS_WIN
        if (element == QStyle::CE_ItemViewItem && option && widget && widget->inherits("QTreeView")) {
            if (const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
                const bool selected = (vopt->state & QStyle::State_Selected);
                const bool dark = ThemeManager::instance().isDarkMode();
                const bool isFusion = (ThemeManager::instance().styleMode() == StyleMode::Fusion);
                if (selected && !dark && !isFusion) {
                    QStyleOptionViewItem copy(*vopt);
                    copy.palette.setColor(QPalette::HighlightedText, QColor(27, 27, 27));
                    QProxyStyle::drawControl(element, &copy, painter, widget);
                    return;
                }
            }
        }
#endif
        enforceOptionAccent(option);
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    void drawComplexControl(ComplexControl control,
                            const QStyleOptionComplex *option,
                            QPainter *painter,
                            const QWidget *widget = nullptr) const override
    {
        enforceOptionAccent(option);
        QProxyStyle::drawComplexControl(control, option, painter, widget);
    }

    int pixelMetric(PixelMetric metric,
                    const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override
    {
        const int val = QProxyStyle::pixelMetric(metric, option, widget);
#ifndef Q_OS_WIN
        if (isLinuxNativeMode() && !isBreezeBase()) {
            if (metric == QStyle::PM_ToolBarItemSpacing)
                return qMax(val, 6);
            if (metric == QStyle::PM_ToolBarFrameWidth || metric == QStyle::PM_MenuBarPanelWidth)
                return 0;
        }
#endif
        return val;
    }

    QSize sizeFromContents(ContentsType type,
                           const QStyleOption *option,
                           const QSize &contentsSize,
                           const QWidget *widget = nullptr) const override
    {
        QSize sz = QProxyStyle::sizeFromContents(type, option, contentsSize, widget);
#ifndef Q_OS_WIN
        if (isLinuxNativeMode() && !isBreezeBase()) {
            switch (type) {
            case QStyle::CT_MenuBarItem:
                sz.setWidth(sz.width() + 6);
                sz.setHeight(qMax(sz.height() + 4, 28));
                break;
            case QStyle::CT_ToolButton:
                sz.setWidth(sz.width() + 6);
                sz.setHeight(qMax(sz.height() + 4, 30));
                break;
            case QStyle::CT_LineEdit:
            case QStyle::CT_ComboBox:
                sz.setHeight(qMax(sz.height(), 30));
                break;
            case QStyle::CT_TabBarTab:
                sz.setWidth(sz.width() + 8);
                sz.setHeight(qMax(sz.height() + 4, 32));
                break;
            case QStyle::CT_HeaderSection:
                sz.setWidth(sz.width() + 8);
                sz.setHeight(qMax(sz.height() + 4, 30));
                break;
            case QStyle::CT_ItemViewItem:
                if (widget && widget->inherits("QTreeView"))
                    sz.setHeight(qMax(sz.height(), 30));
                break;
            default:
                break;
            }
        }
#endif
        return sz;
    }

    QRect subElementRect(SubElement element,
                         const QStyleOption *option,
                         const QWidget *widget = nullptr) const override
    {
        QRect r = QProxyStyle::subElementRect(element, option, widget);
#ifndef Q_OS_WIN
        if (isLinuxNativeMode() && !isBreezeBase() && element == QStyle::SE_TabWidgetTabBar) {
            if (const auto *tw = qobject_cast<const QTabWidget *>(widget)) {
                if (tw->documentMode()) {
                    r.translate(6, 0);
                    if (option && r.right() > option->rect.right())
                        r.setRight(option->rect.right());
                }
            }
        }
#endif
        return r;
    }

private:
#ifndef Q_OS_WIN
    static bool isLinuxNativeMode()
    {
        return ThemeManager::instance().styleMode() == StyleMode::Native;
    }

    bool isBreezeBase() const
    {
        return baseStyle() && baseStyle()->objectName().compare(QStringLiteral("Breeze"), Qt::CaseInsensitive) == 0;
    }
#endif

    static void applyNativeAccent(QPalette &pal)
    {
#if defined(Q_OS_WIN) && QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        if (ThemeManager::instance().styleMode() != StyleMode::Native)
            return;
        const bool dark = ThemeManager::instance().isDarkMode();
        const QColor accent = queryWindowsAccentColor(dark);
        pal.setColor(QPalette::Active, QPalette::Accent, accent);
        pal.setColor(QPalette::Inactive, QPalette::Accent, accent);
#else
        Q_UNUSED(pal);
#endif
    }

    static void enforceOptionAccent(const QStyleOption *option)
    {
        if (!option)
            return;
        applyNativeAccent(const_cast<QStyleOption *>(option)->palette);
    }
};

class ComboBoxItemDelegate : public QStyledItemDelegate
{
public:
    explicit ComboBoxItemDelegate(QComboBox *combo)
        : QStyledItemDelegate(combo), m_combo(combo)
    {
    }

    static bool isSeparator(const QModelIndex &index)
    {
        return index.data(Qt::AccessibleDescriptionRole).toString() == QLatin1String("separator");
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (isSeparator(index))
            return QSize(0, 9);
        QSize sz = QStyledItemDelegate::sizeHint(option, index);
        sz.setHeight(qMax(sz.height(), 30));
        sz.setWidth(sz.width() + 28);
        return sz;
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (!painter || !m_combo) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }

        if (isSeparator(index)) {
            painter->save();
            const bool dark = ThemeManager::instance().isDarkMode();
            const QColor sepColor = dark ? QColor(255, 255, 255, 36) : QColor(0, 0, 0, 30);
            const qreal y = option.rect.top() + option.rect.height() / 2.0;
            painter->setPen(QPen(sepColor, 1.0));
            painter->drawLine(QPointF(option.rect.left() + 10.0, y),
                              QPointF(option.rect.right() - 10.0, y));
            painter->restore();
            return;
        }

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const bool dark = ThemeManager::instance().isDarkMode();
        const bool isFusion = (ThemeManager::instance().styleMode() == StyleMode::Fusion);
        const bool isCurrentValue = (index.row() == m_combo->currentIndex());
        const bool isSelected = (option.state & QStyle::State_Selected) || (option.state & QStyle::State_MouseOver);

        const QRect bgRect = option.rect.adjusted(2, 1, -2, -1);
        const qreal radius = (!isFusion && ThemeManager::isWindows11OrNewer()) ? 5.0 : 3.0;

        const QColor winSelAccent = isFusion
            ? (dark ? QColor(42, 122, 222) : QColor(48, 140, 198))
            : queryWindowsSelectionAccentColor(dark);
        const QColor winLightAccent = isFusion
            ? winSelAccent
            : queryWindowsAccentColor(dark);

        QColor bgColor = Qt::transparent;
        QColor borderColor = Qt::transparent;
        QColor textColor = dark ? QColor(255, 255, 255) : QColor(27, 27, 27);
        QColor accentBarColor = Qt::transparent;
        QColor checkColor = Qt::transparent;

        if (isSelected && isCurrentValue) {
            bgColor = winSelAccent;
            borderColor = winLightAccent.lighter(115);
            textColor = QColor(255, 255, 255);
            accentBarColor = QColor(255, 255, 255);
            checkColor = QColor(255, 255, 255);
        } else if (isSelected) {
            bgColor = dark ? QColor(62, 62, 66) : QColor(winSelAccent.red(), winSelAccent.green(), winSelAccent.blue(), 28);
            borderColor = dark ? QColor(90, 90, 96) : QColor(winSelAccent.red(), winSelAccent.green(), winSelAccent.blue(), 90);
            textColor = dark ? QColor(255, 255, 255) : QColor(27, 27, 27);
        } else if (isCurrentValue) {
            bgColor = QColor(winSelAccent.red(), winSelAccent.green(), winSelAccent.blue(), dark ? 80 : 38);
            borderColor = QColor(winLightAccent.red(), winLightAccent.green(), winLightAccent.blue(), dark ? 140 : 120);
            textColor = dark ? QColor(255, 255, 255) : winSelAccent.darker(125);
            accentBarColor = winLightAccent;
            checkColor = winLightAccent;
        }

        if (bgColor.alpha() > 0) {
            painter->setPen(borderColor.alpha() > 0 ? QPen(borderColor, 1.0) : Qt::NoPen);
            painter->setBrush(bgColor);
            painter->drawRoundedRect(bgRect, radius, radius);
        }

        if (accentBarColor.alpha() > 0) {
            const QRectF pillRect(bgRect.left() + 3.0, bgRect.top() + 6.0, 3.0, qMax(8, bgRect.height() - 12));
            painter->setPen(Qt::NoPen);
            painter->setBrush(accentBarColor);
            painter->drawRoundedRect(pillRect, 1.5, 1.5);
        }

        int xOffset = bgRect.left() + 12;

        const QVariant decVar = index.data(Qt::DecorationRole);
        if (decVar.isValid()) {
            const QIcon icon = qvariant_cast<QIcon>(decVar);
            if (!icon.isNull()) {
                const QSize iconSz = option.decorationSize.isValid() ? option.decorationSize : QSize(16, 16);
                const QRect iconRect(xOffset, bgRect.top() + (bgRect.height() - iconSz.height()) / 2, iconSz.width(), iconSz.height());
                icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::On);
                xOffset += iconSz.width() + 8;
            }
        }

        int rightPadding = 10;
        if (checkColor.alpha() > 0) {
            const int checkSize = 12;
            const qreal cx = bgRect.right() - 12.0 - checkSize;
            const qreal cy = bgRect.top() + (bgRect.height() - checkSize) / 2.0;
            painter->setPen(QPen(checkColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPolygonF checkPoly;
            checkPoly << QPointF(cx + 1.5, cy + 6.5)
                      << QPointF(cx + 4.8, cy + 10.0)
                      << QPointF(cx + 11.0, cy + 2.5);
            painter->drawPolyline(checkPoly);
            rightPadding = 28;
        }

        QFont f = option.font;
        if (isCurrentValue)
            f.setWeight(QFont::DemiBold);
        painter->setFont(f);
        painter->setPen(textColor);

        const QRect textRect(xOffset, bgRect.top(), qMax(10, bgRect.right() - rightPadding - xOffset), bgRect.height());
        const QString text = painter->fontMetrics().elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, textRect.width());
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, text);

        painter->restore();
    }

private:
    QComboBox *m_combo = nullptr;
};

} // namespace

namespace ThemeSupport {

QStyle *createProxyStyle(QStyle *baseStyle)
{
    return new AltMnemonicProxyStyle(baseStyle);
}

bool isProxyStyle(const QStyle *style)
{
    return dynamic_cast<const AltMnemonicProxyStyle *>(style) != nullptr;
}

void ensureComboBoxDelegate(QComboBox *combo)
{
    if (!combo)
        return;
#ifndef Q_OS_WIN
    if (ThemeManager::instance().styleMode() == StyleMode::Native) {
        if (dynamic_cast<ComboBoxItemDelegate *>(combo->itemDelegate())) {
            const auto oldChildren = combo->findChildren<QAbstractItemDelegate *>(QString(), Qt::FindDirectChildrenOnly);
            auto *nativeDelegate = new QStyledItemDelegate(combo);
            combo->setItemDelegate(nativeDelegate);
            if (combo->view())
                combo->view()->setItemDelegate(nativeDelegate);
            for (QAbstractItemDelegate *old : oldChildren) {
                if (old != nativeDelegate && dynamic_cast<ComboBoxItemDelegate *>(old))
                    old->deleteLater();
            }
        }
        return;
    }
#endif
    if (dynamic_cast<ComboBoxItemDelegate *>(combo->itemDelegate()))
        return;
    const auto oldChildren = combo->findChildren<QAbstractItemDelegate *>(QString(), Qt::FindDirectChildrenOnly);
    auto *delegate = new ComboBoxItemDelegate(combo);
    combo->setItemDelegate(delegate);
    if (combo->view())
        combo->view()->setItemDelegate(delegate);
    for (QAbstractItemDelegate *old : oldChildren) {
        if (old != delegate && dynamic_cast<ComboBoxItemDelegate *>(old))
            old->deleteLater();
    }
}

} // namespace ThemeSupport
