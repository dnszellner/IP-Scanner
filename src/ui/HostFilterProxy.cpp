// SPDX-License-Identifier: GPL-3.0-or-later
#include "HostFilterProxy.h"
#include "CommentStore.h"
#include "ResultsModel.h"

#include <limits>

HostFilterProxy::HostFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
}

void HostFilterProxy::setSearchText(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (m_searchText == trimmed)
        return;
    m_searchText = trimmed;
    invalidateFilter();
}

void HostFilterProxy::setStatusFilter(StatusFilter filter)
{
    if (m_statusFilter == filter)
        return;
    m_statusFilter = filter;
    invalidateFilter();
}

bool HostFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    // Always accept child rows (services / shares) if the parent host is accepted
    if (sourceParent.isValid())
        return true;

    const auto *resModel = qobject_cast<const ResultsModel *>(sourceModel());
    const QModelIndex idxHost = sourceModel()->index(sourceRow, ResultsModel::ColName, sourceParent);
    const HostInfo *hostPtr = resModel ? resModel->hostPointerAt(idxHost) : nullptr;
    const bool isAlive = hostPtr ? (hostPtr->status == HostStatus::Alive)
                                 : idxHost.data(ResultsModel::IsAliveRole).toBool();

    // 1. Status filter (fast path without copying HostInfo)
    if (m_statusFilter == AliveOnly && !isAlive)
        return false;
    if (m_statusFilter == DeadOnly && isAlive)
        return false;

    // 2. Search filter (zero-allocation case-insensitive substring match)
    if (!m_searchText.isEmpty()) {
        const HostInfo fallbackHost = hostPtr ? HostInfo() : idxHost.data(ResultsModel::HostInfoRole).value<HostInfo>();
        const HostInfo &host = hostPtr ? *hostPtr : fallbackHost;
        const QString ipStr = host.ipString();

        if (ipStr.contains(m_searchText, Qt::CaseInsensitive))
            return true;
        if (host.displayName().contains(m_searchText, Qt::CaseInsensitive))
            return true;
        if (host.mac.contains(m_searchText, Qt::CaseInsensitive))
            return true;
        if (host.ipv6.contains(m_searchText, Qt::CaseInsensitive))
            return true;
        for (const QString &v6 : host.ipv6Addresses) {
            if (v6.contains(m_searchText, Qt::CaseInsensitive))
                return true;
        }
        if (host.vendor.contains(m_searchText, Qt::CaseInsensitive))
            return true;
        if (host.netbiosUser.contains(m_searchText, Qt::CaseInsensitive))
            return true;

        QString comment = host.comment;
        if (comment.isEmpty())
            comment = CommentStore::instance().getComment(ipStr);
        if (comment.isEmpty() && !host.mac.isEmpty())
            comment = CommentStore::instance().getComment(host.mac);
        if (comment.contains(m_searchText, Qt::CaseInsensitive))
            return true;

        // Search within services/shares (including port numbers)
        for (const ServiceInfo &s : host.services) {
            if (s.name.contains(m_searchText, Qt::CaseInsensitive) ||
                s.detail.contains(m_searchText, Qt::CaseInsensitive) ||
                QString::number(s.port).contains(m_searchText))
                return true;
        }
        for (const ShareInfo &sh : host.shares) {
            if (sh.name.contains(m_searchText, Qt::CaseInsensitive) ||
                sh.remark.contains(m_searchText, Qt::CaseInsensitive) ||
                sh.protocol.contains(m_searchText, Qt::CaseInsensitive))
                return true;
        }

        return false;
    }

    return true;
}

bool HostFilterProxy::lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const
{
    // Preserve exact source ordering for child rows so each ShareGroup row
    // always stays immediately beneath its owning Service row regardless of sort direction.
    if (sourceLeft.parent().isValid() && sourceRight.parent().isValid()) {
        return (sortOrder() == Qt::AscendingOrder)
            ? (sourceLeft.row() < sourceRight.row())
            : (sourceLeft.row() > sourceRight.row());
    }

    // Semantic status sorting: Local < Alive (by RTT ms) < Dead (by lastSeen desc) < Unknown
    if (sourceLeft.column() == ResultsModel::ColStatus &&
        !sourceLeft.parent().isValid() && !sourceRight.parent().isValid()) {
        const auto *resModel = qobject_cast<const ResultsModel *>(sourceModel());
        const HostInfo *leftHost = resModel ? resModel->hostPointerAt(sourceLeft) : nullptr;
        const HostInfo *rightHost = resModel ? resModel->hostPointerAt(sourceRight) : nullptr;
        if (leftHost && rightHost) {
            auto rank = [](const HostInfo &h) -> int {
                if (h.isLocalMachine)
                    return 0;
                if (h.status == HostStatus::Alive)
                    return 1;
                if (h.status == HostStatus::Dead)
                    return 2;
                return 3;
            };
            const int lRank = rank(*leftHost);
            const int rRank = rank(*rightHost);
            if (lRank != rRank)
                return lRank < rRank;

            if (lRank == 1) {
                const int lRtt = (leftHost->rttMs >= 0) ? leftHost->rttMs : std::numeric_limits<int>::max();
                const int rRtt = (rightHost->rttMs >= 0) ? rightHost->rttMs : std::numeric_limits<int>::max();
                if (lRtt != rRtt)
                    return lRtt < rRtt;
            } else if (lRank == 2) {
                const qint64 lSeen = leftHost->lastSeen.isValid()
                    ? leftHost->lastSeen.toMSecsSinceEpoch()
                    : std::numeric_limits<qint64>::min();
                const qint64 rSeen = rightHost->lastSeen.isValid()
                    ? rightHost->lastSeen.toMSecsSinceEpoch()
                    : std::numeric_limits<qint64>::min();
                if (lSeen != rSeen)
                    return lSeen > rSeen;
            }
            return leftHost->ip < rightHost->ip;
        }
    }

    // If comparing IP column, sort by numerical IP
    if (sourceLeft.column() == ResultsModel::ColIp) {
        const QVariant leftVal = sourceModel()->data(sourceLeft, ResultsModel::RawIpRole);
        const QVariant rightVal = sourceModel()->data(sourceRight, ResultsModel::RawIpRole);

        if (leftVal.isValid() && rightVal.isValid()) {
            return leftVal.toUInt() < rightVal.toUInt();
        }
    }

    return QSortFilterProxyModel::lessThan(sourceLeft, sourceRight);
}
