// SPDX-License-Identifier: GPL-3.0-or-later
#include "ShareButtonsDelegate.h"
#include "AppIcons.h"
#include "ResultsModel.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCursor>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionButton>
#include <QToolTip>

namespace {

constexpr int kPadLeft = 24;
constexpr int kPadRight = 10;
constexpr int kPadTop = 4;
constexpr int kPadBottom = 4;
constexpr int kGapX = 6;
constexpr int kGapY = 4;
constexpr int kBtnPadH = 8;
constexpr int kIconSize = 14;
constexpr int kIconTextGap = 5;
constexpr int kMaxBtnWidth = 260;

} // namespace

ShareButtonsDelegate::ShareButtonsDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

bool ShareButtonsDelegate::isShareGroupIndex(const QModelIndex &index)
{
    return index.isValid()
        && index.data(ResultsModel::ItemTypeRole).toInt() == static_cast<int>(ModelItemType::ShareGroup);
}

int ShareButtonsDelegate::availableRowWidth(const QStyleOptionViewItem &option)
{
    if (const auto *view = qobject_cast<const QAbstractItemView *>(option.widget)) {
        if (view->viewport() && view->viewport()->width() > 80) {
            return qMax(120, view->viewport()->width() - option.rect.left());
        }
    }
    return option.rect.width() > 80 ? option.rect.width() : 600;
}

QVector<ShareButtonsDelegate::ButtonChip> ShareButtonsDelegate::layoutButtons(
    const QStyleOptionViewItem &option,
    const QVector<ShareInfo> &shares,
    int rowWidth,
    int *totalHeight)
{
    QVector<ButtonChip> chips;
    chips.reserve(shares.size());

    const QFontMetrics fm = option.fontMetrics;
    const int btnHeight = qMax(24, fm.height() + 8);
    const int maxTextWidth = kMaxBtnWidth - (2 * kBtnPadH) - kIconSize - kIconTextGap;
    const int rightLimit = qMax(kPadLeft + 80, rowWidth - kPadRight);

    int x = option.rect.left() + kPadLeft;
    int y = option.rect.top() + kPadTop;
    const int minX = x;
    const int maxX = option.rect.left() + rightLimit;

    for (int i = 0; i < shares.size(); ++i) {
        const QString rawLabel = shares.at(i).name;
        const QString label = fm.elidedText(rawLabel, Qt::ElideMiddle, maxTextWidth);
        const int textW = fm.horizontalAdvance(label);
        const int btnW = qMin(kMaxBtnWidth, (2 * kBtnPadH) + kIconSize + kIconTextGap + textW);

        if (x > minX && x + btnW > maxX) {
            x = minX;
            y += btnHeight + kGapY;
        }

        ButtonChip chip;
        chip.rect = QRect(x, y, btnW, btnHeight);
        chip.shareIndex = i;
        chip.label = label;
        chips.append(chip);

        x += btnW + kGapX;
    }

    if (totalHeight) {
        const int bottom = shares.isEmpty() ? btnHeight : (y - option.rect.top() + btnHeight);
        *totalHeight = bottom + kPadBottom;
    }
    return chips;
}

int ShareButtonsDelegate::hitTest(const QVector<ButtonChip> &chips, const QPoint &pos)
{
    for (const ButtonChip &chip : chips) {
        if (chip.rect.contains(pos))
            return chip.shareIndex;
    }
    return -1;
}

QSize ShareButtonsDelegate::sizeHint(const QStyleOptionViewItem &option,
                                     const QModelIndex &index) const
{
    if (!isShareGroupIndex(index))
        return QStyledItemDelegate::sizeHint(option, index);

    const QVector<ShareInfo> shares = index.data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>();
    const int rowW = availableRowWidth(option);
    int totalH = 30;
    layoutButtons(option, shares, rowW, &totalH);
    return QSize(rowW, totalH);
}

void ShareButtonsDelegate::paint(QPainter *painter,
                                 const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    if (!isShareGroupIndex(index)) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    if (index.column() != 0)
        return;

    const QVector<ShareInfo> shares = index.data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>();
    const QStyle *style = option.widget ? option.widget->style() : QApplication::style();

    painter->save();
    // Subtle row background without a heavy selection bar obscuring the chips
    const QPalette::ColorRole bgRole = (option.features & QStyleOptionViewItem::Alternate)
        ? QPalette::AlternateBase
        : QPalette::Base;
    painter->fillRect(option.rect, option.palette.brush(bgRole));

    const int rowW = availableRowWidth(option);
    const QVector<ButtonChip> chips = layoutButtons(option, shares, rowW);
    const bool rowHovered = (m_hoverIndex == index);
    const bool rowPressed = (m_pressedIndex == index);

    for (const ButtonChip &chip : chips) {
        const ShareInfo &sh = shares.at(chip.shareIndex);
        QStyleOptionButton btnOpt;
        btnOpt.rect = chip.rect;
        btnOpt.state = QStyle::State_Enabled;
        btnOpt.palette = option.palette;
        btnOpt.fontMetrics = option.fontMetrics;

        const bool isPressed = rowPressed && (m_pressedShare == chip.shareIndex);
        const bool isHovered = rowHovered && (m_hoverShare == chip.shareIndex);
        if (isPressed)
            btnOpt.state |= QStyle::State_Sunken;
        else
            btnOpt.state |= QStyle::State_Raised;
        if (isHovered)
            btnOpt.state |= QStyle::State_MouseOver;

        style->drawControl(QStyle::CE_PushButtonBevel, &btnOpt, painter, option.widget);

        const int contentY = chip.rect.top() + (chip.rect.height() - kIconSize) / 2;
        const QRect iconRect(chip.rect.left() + kBtnPadH, contentY, kIconSize, kIconSize);
        const QIcon icon = sh.printer ? AppIcons::printer() : AppIcons::sharedFolder();
        icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);

        const QRect textRect(iconRect.right() + 1 + kIconTextGap,
                             chip.rect.top(),
                             chip.rect.right() - (iconRect.right() + 1 + kIconTextGap) - kBtnPadH + 1,
                             chip.rect.height());
        painter->setPen(option.palette.color(QPalette::ButtonText));
        painter->setFont(option.font);
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, chip.label);
    }

    painter->restore();
}

bool ShareButtonsDelegate::editorEvent(QEvent *event,
                                       QAbstractItemModel *model,
                                       const QStyleOptionViewItem &option,
                                       const QModelIndex &index)
{
    Q_UNUSED(model);
    if (!isShareGroupIndex(index) || index.column() != 0)
        return QStyledItemDelegate::editorEvent(event, model, option, index);

    const auto type = event->type();
    if (type != QEvent::MouseMove &&
        type != QEvent::MouseButtonPress &&
        type != QEvent::MouseButtonRelease &&
        type != QEvent::Leave) {
        return false;
    }

    auto *viewWidget = const_cast<QWidget *>(option.widget);
    auto *itemView = qobject_cast<QAbstractItemView *>(viewWidget);
    QWidget *targetWidget = (itemView && itemView->viewport()) ? itemView->viewport() : viewWidget;
    if (type == QEvent::Leave) {
        if (m_hoverIndex.isValid()) {
            m_hoverIndex = QPersistentModelIndex();
            m_hoverShare = -1;
            if (targetWidget) {
                targetWidget->unsetCursor();
                targetWidget->update();
            }
        }
        return false;
    }

    const auto *me = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint mousePos = me->position().toPoint();
#else
    const QPoint mousePos = me->pos();
#endif
    const QVector<ShareInfo> shares = index.data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>();
    const QVector<ButtonChip> chips = layoutButtons(option, shares, availableRowWidth(option));
    const int hit = hitTest(chips, mousePos);

    if (type == QEvent::MouseMove) {
        const bool changed = (m_hoverIndex != index) || (m_hoverShare != hit);
        if (changed) {
            m_hoverIndex = (hit >= 0) ? QPersistentModelIndex(index) : QPersistentModelIndex();
            m_hoverShare = hit;
            if (targetWidget) {
                if (hit >= 0)
                    targetWidget->setCursor(Qt::PointingHandCursor);
                else
                    targetWidget->unsetCursor();
                targetWidget->update(option.rect);
            }
        }
        return hit >= 0;
    }

    if (type == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
        if (hit >= 0) {
            m_pressedIndex = QPersistentModelIndex(index);
            m_pressedShare = hit;
            if (targetWidget)
                targetWidget->update(option.rect);
            return true;
        }
        return false;
    }

    if (type == QEvent::MouseButtonRelease && me->button() == Qt::LeftButton) {
        const bool fire = (m_pressedIndex == index && m_pressedShare >= 0 && m_pressedShare == hit);
        const int fireIdx = m_pressedShare;
        m_pressedIndex = QPersistentModelIndex();
        m_pressedShare = -1;
        if (targetWidget)
            targetWidget->update(option.rect);

        if (fire && fireIdx >= 0 && fireIdx < shares.size()) {
            const HostInfo host = index.data(ResultsModel::HostInfoRole).value<HostInfo>();
            if (host.ip != 0)
                emit shareClicked(host, shares.at(fireIdx));
            return true;
        }
        return hit >= 0;
    }

    return false;
}

bool ShareButtonsDelegate::helpEvent(QHelpEvent *event,
                                     QAbstractItemView *view,
                                     const QStyleOptionViewItem &option,
                                     const QModelIndex &index)
{
    if (!isShareGroupIndex(index) || event->type() != QEvent::ToolTip)
        return QStyledItemDelegate::helpEvent(event, view, option, index);

    const QVector<ShareInfo> shares = index.data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>();
    const QVector<ButtonChip> chips = layoutButtons(option, shares, availableRowWidth(option));
    const int hit = hitTest(chips, event->pos());
    if (hit >= 0 && hit < shares.size()) {
        const ShareInfo &sh = shares.at(hit);
        const QString proto = sh.protocol.isEmpty() ? QStringLiteral("SMB") : sh.protocol;
        QString tip = QStringLiteral("<b>%1</b> (%2)").arg(sh.name.toHtmlEscaped(), proto.toHtmlEscaped());
        if (!sh.remark.isEmpty())
            tip += QStringLiteral("<br>%1").arg(sh.remark.toHtmlEscaped());
        tip += QStringLiteral("<br><i>%1</i>").arg(tr("Click to open").toHtmlEscaped());
        QToolTip::showText(event->globalPos(), tip, view);
        return true;
    }

    QToolTip::hideText();
    event->ignore();
    return true;
}
