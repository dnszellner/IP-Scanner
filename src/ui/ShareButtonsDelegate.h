// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QPersistentModelIndex>
#include <QRect>
#include <QStyledItemDelegate>
#include <QVector>

/// Renders a horizontal, wrapping strip of native-styled clickable buttons
/// for a ShareGroup child row directly beneath its owning protocol row.
class ShareButtonsDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit ShareButtonsDelegate(QObject *parent = nullptr);

    /// Installs an event filter on the view's viewport so hover state and cursor
    /// clear immediately when moving off a share button or leaving the viewport.
    void attachToView(QAbstractItemView *view);

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    bool editorEvent(QEvent *event,
                     QAbstractItemModel *model,
                     const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

    bool helpEvent(QHelpEvent *event,
                   QAbstractItemView *view,
                   const QStyleOptionViewItem &option,
                   const QModelIndex &index) override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void shareClicked(const HostInfo &host, const ShareInfo &share);

private:
    struct ButtonChip
    {
        QRect rect;
        int shareIndex = -1;
        QString label;
    };

    static bool isShareGroupIndex(const QModelIndex &index);
    static int protocolNameColumnX(const QStyleOptionViewItem &option);
    static int availableRowWidth(const QStyleOptionViewItem &option);
    static QVector<ButtonChip> layoutButtons(const QStyleOptionViewItem &option,
                                             const QVector<ShareInfo> &shares,
                                             int rowWidth,
                                             int *totalHeight = nullptr);
    static int hitTest(const QVector<ButtonChip> &chips, const QPoint &pos);
    void clearHover(QWidget *viewport);

    QAbstractItemView *m_attachedView = nullptr;
    QPersistentModelIndex m_hoverIndex;
    int m_hoverShare = -1;
    QPersistentModelIndex m_pressedIndex;
    int m_pressedShare = -1;
};
