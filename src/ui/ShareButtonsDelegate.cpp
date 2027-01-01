// SPDX-License-Identifier: GPL-3.0-or-later
#include "ShareButtonsDelegate.h"
#include "AppIcons.h"
#include "ResultsModel.h"
#include "ThemeSupport.h"

#include <QAbstractItemView>
#include <QCursor>
#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QTreeView>

namespace {

constexpr int kPadRight = 10;
constexpr int kPadTop = 5;
constexpr int kPadBottom = 6;
constexpr int kGapX = 8;
constexpr int kGapY = 6;
constexpr int kBtnPadH = 10;
constexpr int kIconSize = 14;
constexpr int kIconTextGap = 6;
constexpr int kMaxBtnWidth = 260;
constexpr int kProtocolTextOffset = 22; // aligns button left edge with protocol text in ColName
constexpr qreal kButtonRadius = 5.0;

QColor blendColor(const QColor &base, const QColor &overlay, qreal alpha)
{
    const qreal inv = 1.0 - alpha;
    return QColor(
        qRound(base.red() * inv + overlay.red() * alpha),
        qRound(base.green() * inv + overlay.green() * alpha),
        qRound(base.blue() * inv + overlay.blue() * alpha),
        255);
}

QColor resolveAccentColor(const QPalette &palette, bool isDark)
{
#ifdef Q_OS_WIN
    const QColor winAccent = ThemeSupport::queryWindowsAccentColor(isDark);
    if (winAccent.isValid())
        return winAccent;
#else
    Q_UNUSED(isDark);
#endif
    const QColor hl = palette.color(QPalette::Highlight);
    return hl.isValid() ? hl : QColor(0x00, 0x78, 0xD4);
}

} // namespace

ShareButtonsDelegate::ShareButtonsDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void ShareButtonsDelegate::attachToView(QAbstractItemView *view)
{
    if (m_attachedView == view)
        return;
    if (m_attachedView && m_attachedView->viewport())
        m_attachedView->viewport()->removeEventFilter(this);

    m_attachedView = view;
    if (m_attachedView && m_attachedView->viewport())
        m_attachedView->viewport()->installEventFilter(this);
}

void ShareButtonsDelegate::clearHover(QWidget *viewport)
{
    if (!m_hoverIndex.isValid() && m_hoverShare < 0)
        return;
    m_hoverIndex = QPersistentModelIndex();
    m_hoverShare = -1;
    if (viewport) {
        viewport->unsetCursor();
        viewport->update();
    }
}

bool ShareButtonsDelegate::eventFilter(QObject *watched, QEvent *event)
{
    if (m_attachedView && watched == m_attachedView->viewport()) {
        const auto type = event->type();
        if (type == QEvent::Leave) {
            clearHover(m_attachedView->viewport());
        } else if (type == QEvent::MouseMove && m_hoverIndex.isValid()) {
            const auto *me = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const QPoint pos = me->position().toPoint();
#else
            const QPoint pos = me->pos();
#endif
            const QModelIndex idxAtPos = m_attachedView->indexAt(pos);
            if (!idxAtPos.isValid() || idxAtPos.siblingAtColumn(0) != QModelIndex(m_hoverIndex)) {
                clearHover(m_attachedView->viewport());
            }
        }
    }
    return QStyledItemDelegate::eventFilter(watched, event);
}

bool ShareButtonsDelegate::isShareGroupIndex(const QModelIndex &index)
{
    return index.isValid()
        && index.data(ResultsModel::ItemTypeRole).toInt() == static_cast<int>(ModelItemType::ShareGroup);
}

int ShareButtonsDelegate::protocolNameColumnX(const QStyleOptionViewItem &option)
{
    if (const auto *tree = qobject_cast<const QTreeView *>(option.widget)) {
        if (const QHeaderView *header = tree->header()) {
            const int x = header->sectionViewportPosition(ResultsModel::ColName);
            if (x >= 0)
                return x;
        }
    }
    return option.rect.left() + 24;
}

int ShareButtonsDelegate::availableRowWidth(const QStyleOptionViewItem &option)
{
    if (const auto *view = qobject_cast<const QAbstractItemView *>(option.widget)) {
        if (view->viewport() && view->viewport()->width() > 80)
            return view->viewport()->width();
    }
    return option.rect.right() > 80 ? (option.rect.right() + 1) : 640;
}

QVector<ShareButtonsDelegate::ButtonChip> ShareButtonsDelegate::layoutButtons(
    const QStyleOptionViewItem &option,
    const QVector<ShareInfo> &shares,
    int viewportWidth,
    int *totalHeight)
{
    QVector<ButtonChip> chips;
    chips.reserve(shares.size());

    const QFontMetrics fm = option.fontMetrics;
    const int btnHeight = qMax(26, fm.height() + 10);
    const int maxTextWidth = kMaxBtnWidth - (2 * kBtnPadH) - kIconSize - kIconTextGap;

    const int nameColX = protocolNameColumnX(option);
    const int startX = qMax(option.rect.left() + 24, nameColX + kProtocolTextOffset);
    const int maxX = qMax(startX + 120, viewportWidth - kPadRight);

    int x = startX;
    int y = option.rect.top() + kPadTop;

    for (int i = 0; i < shares.size(); ++i) {
        const QString rawLabel = shares.at(i).name;
        const QString label = fm.elidedText(rawLabel, Qt::ElideMiddle, maxTextWidth);
        const int textW = fm.horizontalAdvance(label);
        const int btnW = qMin(kMaxBtnWidth, (2 * kBtnPadH) + kIconSize + kIconTextGap + textW);

        if (x > startX && x + btnW > maxX) {
            x = startX;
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
    const int viewW = availableRowWidth(option);
    int totalH = 34;
    layoutButtons(option, shares, viewW, &totalH);
    return QSize(viewW, totalH);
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
    const QPalette &pal = option.palette;
    const bool isDark = pal.color(QPalette::Base).lightness() < 128;
    const QColor rowBg = pal.color((option.features & QStyleOptionViewItem::Alternate)
                                       ? QPalette::AlternateBase
                                       : QPalette::Base);
    const QColor accent = resolveAccentColor(pal, isDark);

    const QColor baseSurface = isDark
        ? blendColor(rowBg, QColor(255, 255, 255), 0.10)
        : blendColor(rowBg, QColor(0, 0, 0), 0.045);
    const QColor normalBorder = isDark
        ? QColor(255, 255, 255, 58)
        : QColor(0, 0, 0, 56);
    const QColor hoverFill = blendColor(baseSurface, accent, isDark ? 0.28 : 0.18);
    const QColor pressedFill = blendColor(baseSurface, accent, isDark ? 0.44 : 0.30);
    const QColor connectorColor = isDark
        ? QColor(255, 255, 255, 62)
        : QColor(0, 0, 0, 62);
    const QColor textColor = pal.color(QPalette::Text);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // Fill full row span cleanly (including left branch gutter) so no stray background shows
    const int viewW = availableRowWidth(option);
    const QRect fullRowRect(0, option.rect.top(), viewW, option.rect.height());
    painter->fillRect(fullRowRect, rowBg);

    const QVector<ButtonChip> chips = layoutButtons(option, shares, viewW);
    if (!chips.isEmpty()) {
        // Subtle rounded L-branch connector tying the button row to the protocol icon above
        const int connectorX = protocolNameColumnX(option) + 8;
        const int firstLeft = chips.first().rect.left();
        const int firstCenterY = chips.first().rect.center().y();
        if (connectorX >= 4 && connectorX + 10 < firstLeft) {
            QPainterPath branch;
            const qreal cx = connectorX + 0.5;
            const qreal cy = firstCenterY + 0.5;
            const qreal cornerR = 4.0;
            branch.moveTo(cx, option.rect.top());
            branch.lineTo(cx, cy - cornerR);
            branch.quadTo(cx, cy, cx + cornerR, cy);
            branch.lineTo(firstLeft - 6.0, cy);
            painter->setPen(QPen(connectorColor, 1.0));
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(branch);
        }
    }

    const bool rowHovered = (m_hoverIndex == index);
    const bool rowPressed = (m_pressedIndex == index);

    for (const ButtonChip &chip : chips) {
        const ShareInfo &sh = shares.at(chip.shareIndex);
        const bool isPressed = rowPressed && (m_pressedShare == chip.shareIndex);
        const bool isHovered = rowHovered && (m_hoverShare == chip.shareIndex);

        QColor fill = baseSurface;
        QColor border = normalBorder;
        qreal borderWidth = 1.0;

        if (isPressed) {
            fill = pressedFill;
            border = accent;
            borderWidth = 1.25;
        } else if (isHovered) {
            fill = hoverFill;
            border = accent;
            borderWidth = 1.25;
        }

        const qreal inset = borderWidth * 0.5;
        const QRectF btnRect = QRectF(chip.rect).adjusted(inset, inset, -inset, -inset);
        QPainterPath btnPath;
        btnPath.addRoundedRect(btnRect, kButtonRadius, kButtonRadius);

        painter->setBrush(fill);
        painter->setPen(QPen(border, borderWidth));
        painter->drawPath(btnPath);

        const int contentY = chip.rect.top() + (chip.rect.height() - kIconSize) / 2;
        const QRect iconRect(chip.rect.left() + kBtnPadH, contentY, kIconSize, kIconSize);
        const QIcon icon = sh.printer ? AppIcons::printer() : AppIcons::sharedFolder();
        icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);

        const int textLeft = iconRect.right() + 1 + kIconTextGap;
        const QRect textRect(textLeft,
                             chip.rect.top(),
                             chip.rect.right() - textLeft - kBtnPadH + 1,
                             chip.rect.height());
        painter->setPen(textColor);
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
        clearHover(targetWidget);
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
                targetWidget->update(QRect(0, option.rect.top(), availableRowWidth(option), option.rect.height()));
            }
        }
        return hit >= 0;
    }

    if (type == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
        if (hit >= 0) {
            m_pressedIndex = QPersistentModelIndex(index);
            m_pressedShare = hit;
            if (targetWidget)
                targetWidget->update(QRect(0, option.rect.top(), availableRowWidth(option), option.rect.height()));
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
            targetWidget->update(QRect(0, option.rect.top(), availableRowWidth(option), option.rect.height()));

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
