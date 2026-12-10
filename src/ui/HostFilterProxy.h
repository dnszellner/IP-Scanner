// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSortFilterProxyModel>

class HostFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    enum StatusFilter {
        ShowAll = 0,
        AliveOnly = 1,
        DeadOnly = 2
    };

    explicit HostFilterProxy(QObject *parent = nullptr);

    void setSearchText(const QString &text);
    void setStatusFilter(StatusFilter filter);

    StatusFilter statusFilter() const { return m_statusFilter; }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const override;

private:
    QString m_searchText;
    StatusFilter m_statusFilter = ShowAll;
};
