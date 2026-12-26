// SPDX-License-Identifier: GPL-3.0-or-later
#include "ResultsModel.h"
#include "AppIcons.h"
#include "CommentStore.h"

#include <QColor>
#include <QDate>

ResultsModel::ResultsModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

ResultsModel::~ResultsModel() = default;

QModelIndex ResultsModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column < 0 || column >= ColCount || row < 0)
        return QModelIndex();

    if (!parent.isValid()) {
        if (row < m_hosts.size())
            return createIndex(row, column, quintptr(0));
        return QModelIndex();
    }

    if (parent.internalId() == 0) {
        const int hostIdx = parent.row();
        if (hostIdx >= 0 && hostIdx < m_hosts.size()) {
            const HostInfo &h = m_hosts.at(hostIdx);
            const int totalChildren = h.services.size() + h.shares.size();
            if (row < totalChildren) {
                return createIndex(row, column, quintptr(hostIdx + 1));
            }
        }
    }

    return QModelIndex();
}

QModelIndex ResultsModel::parent(const QModelIndex &child) const
{
    if (!child.isValid())
        return QModelIndex();

    const quintptr id = child.internalId();
    if (id == 0)
        return QModelIndex(); // Top-level item

    const int parentHostRow = static_cast<int>(id - 1);
    if (parentHostRow >= 0 && parentHostRow < m_hosts.size())
        return createIndex(parentHostRow, 0, quintptr(0));

    return QModelIndex();
}

int ResultsModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid())
        return m_hosts.size();

    if (parent.internalId() == 0) {
        const int hostIdx = parent.row();
        if (hostIdx >= 0 && hostIdx < m_hosts.size()) {
            const HostInfo &h = m_hosts.at(hostIdx);
            return h.services.size() + h.shares.size();
        }
    }

    return 0;
}

int ResultsModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return ColCount;
}

QVariant ResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal)
        return QVariant();

    if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole) {
        switch (section) {
        case ColStatus:       return tr("Status");
        case ColName:         return tr("Name");
        case ColIp:           return QStringLiteral("IP");
        case ColManufacturer: return tr("Manufacturer");
        case ColMac:          return tr("MAC Address");
        case ColIpv6:         return tr("IPv6 Address");
        case ColComments:     return tr("Comments");
        default: break;
        }
    }
    return QVariant();
}

Qt::ItemFlags ResultsModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QVariant ResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    const quintptr id = index.internalId();

    // Top-level Host item
    if (id == 0) {
        const int row = index.row();
        if (row < 0 || row >= m_hosts.size())
            return QVariant();

        const HostInfo &h = m_hosts.at(row);

        if (role == RawIpRole)
            return h.ip;

        if (role == IsAliveRole)
            return h.status == HostStatus::Alive;

        if (role == ItemTypeRole)
            return static_cast<int>(ModelItemType::Host);

        if (role == HostInfoRole)
            return QVariant::fromValue(h);

        if (role == Qt::DecorationRole && index.column() == ColStatus) {
            if (h.isLocalMachine)
                return AppIcons::hostLocal();
            if (h.status == HostStatus::Alive)
                return AppIcons::hostAlive();
            return AppIcons::hostDead();
        }

        if (role == Qt::DisplayRole) {
            switch (index.column()) {
            case ColStatus:
                if (h.isLocalMachine)
                    return tr("Local");
                if (h.status == HostStatus::Alive)
                    return h.rttMs >= 0 ? QStringLiteral("%1 ms").arg(h.rttMs) : tr("Alive");
                return formatDeadStatus(h.lastSeen);
            case ColName:
                return h.displayName();
            case ColIp:
                return h.ipString();
            case ColManufacturer:
                if (h.vendor == QLatin1String("Private / Randomized MAC"))
                    return tr("Private / Randomized MAC");
                return h.vendor;
            case ColMac:
                return h.mac;
            case ColIpv6:
                return h.ipv6;
            case ColComments: {
                QString comment = h.comment;
                if (comment.isEmpty())
                    comment = CommentStore::instance().getComment(h.ipString());
                if (comment.isEmpty() && !h.mac.isEmpty())
                    comment = CommentStore::instance().getComment(h.mac);
                return comment;
            }
            default: break;
            }
        }

        if (role == Qt::AccessibleTextRole) {
            switch (index.column()) {
            case ColStatus: {
                const QString statusStr = h.isLocalMachine
                    ? tr("Local")
                    : (h.status == HostStatus::Alive
                        ? (h.rttMs >= 0 ? QStringLiteral("%1 (%2 ms)").arg(tr("Alive")).arg(h.rttMs) : tr("Alive"))
                        : formatDeadStatus(h.lastSeen));
                return QStringLiteral("%1, %2 (%3)").arg(statusStr, h.displayName(), h.ipString());
            }
            default:
                return data(index, Qt::DisplayRole);
            }
        }

        if (role == Qt::AccessibleDescriptionRole) {
            QStringList parts;
            parts << QStringLiteral("%1 (%2)").arg(h.displayName(), h.ipString());
            if (!h.mac.isEmpty())
                parts << QStringLiteral("MAC: %1").arg(h.mac);
            if (!h.ipv6.isEmpty())
                parts << QStringLiteral("IPv6: %1").arg(h.ipv6);
            if (!h.vendor.isEmpty()) {
                const QString vendorStr = (h.vendor == QLatin1String("Private / Randomized MAC"))
                    ? tr("Private / Randomized MAC")
                    : h.vendor;
                parts << vendorStr;
            }
            return parts.join(QLatin1String(", "));
        }

        if (role == Qt::ToolTipRole) {
            if (index.column() == ColIpv6 && !h.ipv6Addresses.isEmpty())
                return h.ipv6Addresses.join(QLatin1Char('\n'));
            QString tip = QStringLiteral("<b>%1</b> (%2)<br>")
                              .arg(h.displayName().toHtmlEscaped(), h.ipString().toHtmlEscaped());
            if (!h.mac.isEmpty())
                tip += QStringLiteral("MAC: %1<br>").arg(h.mac.toHtmlEscaped());
            if (!h.ipv6.isEmpty())
                tip += QStringLiteral("IPv6: %1<br>").arg(h.ipv6.toHtmlEscaped());
            if (!h.vendor.isEmpty()) {
                const QString vendorStr = (h.vendor == QLatin1String("Private / Randomized MAC"))
                    ? tr("Private / Randomized MAC")
                    : h.vendor;
                tip += tr("Vendor: %1<br>").arg(vendorStr.toHtmlEscaped());
            }
            if (!h.workgroup.isEmpty())
                tip += tr("Workgroup: %1<br>").arg(h.workgroup.toHtmlEscaped());
            if (h.lastSeen.isValid())
                tip += tr("Last Online: %1<br>").arg(h.lastSeen.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")).toHtmlEscaped());
            if (!h.detectedBy.isEmpty())
                tip += tr("Detected By: %1").arg(h.detectedBy.toHtmlEscaped());
            return tip;
        }

        return QVariant();
    }

    // Child item (Service or Share)
    const int hostIdx = static_cast<int>(id - 1);
    if (hostIdx < 0 || hostIdx >= m_hosts.size())
        return QVariant();

    const HostInfo &h = m_hosts.at(hostIdx);
    const int childRow = index.row();

    if (childRow < h.services.size()) {
        const ServiceInfo &svc = h.services.at(childRow);

        if (role == ItemTypeRole)
            return static_cast<int>(ModelItemType::Service);

        if (role == ServicePortRole)
            return int(svc.port);

        if (role == HostInfoRole)
            return QVariant::fromValue(h);

        if (role == Qt::DecorationRole && index.column() == ColName) {
            switch (svc.port) {
            case 80: case 8080: return AppIcons::http();
            case 443: case 8443: return AppIcons::https();
            case 3389: return AppIcons::rdp();
            case 22:   return AppIcons::ssh();
            case 23:   return AppIcons::telnet();
            case 21:   return AppIcons::ftp();
            case 139: case 445: return AppIcons::sharedFolder();
            case 5900: return AppIcons::vnc();
            case 631: case 9100: return AppIcons::printer();
            default:   return AppIcons::network();
            }
        }

        if (role == Qt::DisplayRole) {
            if (index.column() == ColName)
                return tr("%1 (port %2)").arg(svc.name).arg(svc.port);
            if (index.column() == ColIp)
                return svc.detail.isEmpty() ? tr("Open") : svc.detail;
        }

        if (role == Qt::AccessibleTextRole) {
            const QString svcTitle = tr("%1 (port %2)").arg(svc.name).arg(svc.port);
            const QString svcDetail = svc.detail.isEmpty() ? tr("Open") : svc.detail;
            if (index.column() == ColStatus || index.column() == ColName)
                return QStringLiteral("%1: %2").arg(svcTitle, svcDetail);
            if (index.column() == ColIp)
                return svcDetail;
        }

        return QVariant();
    }

    // Share
    const int shareIdx = childRow - h.services.size();
    if (shareIdx >= 0 && shareIdx < h.shares.size()) {
        const ShareInfo &sh = h.shares.at(shareIdx);

        if (role == ItemTypeRole)
            return static_cast<int>(ModelItemType::Share);

        if (role == ShareNameRole)
            return sh.name;

        if (role == HostInfoRole)
            return QVariant::fromValue(h);

        if (role == Qt::DecorationRole && index.column() == ColName) {
            return sh.printer ? AppIcons::printer() : AppIcons::sharedFolder();
        }

        if (role == Qt::DisplayRole) {
            if (index.column() == ColName) {
                return sh.printer ? tr("Shared Printer: %1").arg(sh.name)
                                  : tr("Shared Folder: %1").arg(sh.name);
            }
            if (index.column() == ColIp) {
                return sh.remark;
            }
        }

        if (role == Qt::AccessibleTextRole) {
            const QString shareLabel = sh.printer
                ? tr("Shared Printer: %1").arg(sh.name)
                : tr("Shared Folder: %1").arg(sh.name);
            if (index.column() == ColStatus || index.column() == ColName)
                return sh.remark.isEmpty() ? shareLabel : QStringLiteral("%1 (%2)").arg(shareLabel, sh.remark);
            if (index.column() == ColIp)
                return sh.remark;
        }
        return QVariant();
    }

    return QVariant();
}

void ResultsModel::addOrUpdateHost(const HostInfo &host)
{
    const auto it = m_ipToIndex.constFind(host.ip);
    if (it != m_ipToIndex.constEnd()) {
        const int i = it.value();
        const HostInfo prev = m_hosts[i];
        HostInfo merged = host;

        merged.lastSeen = (merged.status == HostStatus::Alive && merged.lastSeen.isValid())
            ? merged.lastSeen
            : prev.lastSeen;

        auto keepPrevIfEmpty = [](QString &target, const QString &fallback) {
            if (target.isEmpty())
                target = fallback;
        };
        keepPrevIfEmpty(merged.hostName, prev.hostName);
        keepPrevIfEmpty(merged.dnsName, prev.dnsName);
        keepPrevIfEmpty(merged.netbiosName, prev.netbiosName);
        keepPrevIfEmpty(merged.netbiosUser, prev.netbiosUser);
        keepPrevIfEmpty(merged.workgroup, prev.workgroup);
        keepPrevIfEmpty(merged.mdnsName, prev.mdnsName);
        keepPrevIfEmpty(merged.mac, prev.mac);
        keepPrevIfEmpty(merged.ipv6, prev.ipv6);
        if (merged.ipv6Addresses.isEmpty() && !prev.ipv6Addresses.isEmpty())
            merged.ipv6Addresses = prev.ipv6Addresses;
        keepPrevIfEmpty(merged.vendor, prev.vendor);
        keepPrevIfEmpty(merged.comment, prev.comment);

        const bool wasAlive = (prev.status == HostStatus::Alive);
        const bool nowAlive = (merged.status == HostStatus::Alive);
        if (wasAlive != nowAlive) {
            m_aliveCount += nowAlive ? 1 : -1;
        }

        const bool childrenUnchanged = (prev.services == merged.services && prev.shares == merged.shares);
        if (childrenUnchanged) {
            m_hosts[i] = merged;
            emit dataChanged(index(i, 0), index(i, ColCount - 1));
            return;
        }

        const QModelIndex parentIdx = index(i, 0);
        const int oldChildren = prev.services.size() + prev.shares.size();
        const int newChildren = merged.services.size() + merged.shares.size();

        if (oldChildren > 0) {
            beginRemoveRows(parentIdx, 0, oldChildren - 1);
            m_hosts[i].services.clear();
            m_hosts[i].shares.clear();
            endRemoveRows();
        }

        if (newChildren > 0) {
            beginInsertRows(parentIdx, 0, newChildren - 1);
            m_hosts[i] = merged;
            endInsertRows();
        } else {
            m_hosts[i] = merged;
        }

        emit dataChanged(index(i, 0), index(i, ColCount - 1));
        return;
    }

    // Insert new host
    const int newRow = m_hosts.size();
    beginInsertRows(QModelIndex(), newRow, newRow);
    m_hosts.append(host);
    m_ipToIndex.insert(host.ip, newRow);
    if (host.status == HostStatus::Alive) {
        ++m_aliveCount;
    }
    endInsertRows();
}

bool ResultsModel::updateHostComment(quint32 ip, const QString &comment)
{
    const auto it = m_ipToIndex.constFind(ip);
    if (it == m_ipToIndex.constEnd())
        return false;

    const int row = it.value();
    if (row < 0 || row >= m_hosts.size())
        return false;

    m_hosts[row].comment = comment;
    emit dataChanged(index(row, 0), index(row, ColCount - 1));
    return true;
}

void ResultsModel::setHosts(const QVector<HostInfo> &hosts)
{
    beginResetModel();
    m_hosts.clear();
    m_hosts.reserve(hosts.size());
    m_ipToIndex.clear();
    m_ipToIndex.reserve(hosts.size());
    m_aliveCount = 0;

    for (const HostInfo &h : hosts) {
        const auto it = m_ipToIndex.constFind(h.ip);
        if (it != m_ipToIndex.constEnd()) {
            const int idx = it.value();
            const bool wasAlive = (m_hosts[idx].status == HostStatus::Alive);
            const bool nowAlive = (h.status == HostStatus::Alive);
            if (wasAlive != nowAlive)
                m_aliveCount += nowAlive ? 1 : -1;
            m_hosts[idx] = h;
        } else {
            const int row = m_hosts.size();
            m_hosts.append(h);
            m_ipToIndex.insert(h.ip, row);
            if (h.status == HostStatus::Alive)
                ++m_aliveCount;
        }
    }
    endResetModel();
}

void ResultsModel::retranslate()
{
    emit headerDataChanged(Qt::Horizontal, 0, ColCount - 1);
    if (!m_hosts.isEmpty()) {
        emit dataChanged(index(0, 0), index(m_hosts.size() - 1, ColCount - 1));
        for (int i = 0; i < m_hosts.size(); ++i) {
            const int childCount = m_hosts.at(i).services.size() + m_hosts.at(i).shares.size();
            if (childCount > 0) {
                const QModelIndex parentIdx = index(i, 0);
                emit dataChanged(index(0, 0, parentIdx), index(childCount - 1, ColCount - 1, parentIdx));
            }
        }
    }
}

void ResultsModel::clear()
{
    beginResetModel();
    m_hosts.clear();
    m_ipToIndex.clear();
    m_aliveCount = 0;
    endResetModel();
}

QVector<HostInfo> ResultsModel::allHosts() const
{
    return m_hosts;
}

const HostInfo *ResultsModel::hostPointerAt(const QModelIndex &idx) const
{
    if (!idx.isValid())
        return nullptr;

    const quintptr id = idx.internalId();
    if (id == 0) {
        const int r = idx.row();
        if (r >= 0 && r < m_hosts.size())
            return &m_hosts.at(r);
    } else {
        const int hostIdx = static_cast<int>(id - 1);
        if (hostIdx >= 0 && hostIdx < m_hosts.size())
            return &m_hosts.at(hostIdx);
    }
    return nullptr;
}

HostInfo ResultsModel::hostAt(const QModelIndex &idx) const
{
    const HostInfo *ptr = hostPointerAt(idx);
    return ptr ? *ptr : HostInfo();
}

QString ResultsModel::formatDeadStatus(const QDateTime &lastSeen)
{
    if (!lastSeen.isValid())
        return tr("Dead");
    const QDateTime localSeen = lastSeen.toLocalTime();
    const QString timeStr = (localSeen.date() == QDate::currentDate())
        ? localSeen.toString(QStringLiteral("HH:mm:ss"))
        : QLocale().toString(localSeen, QLocale::ShortFormat);
    return tr("Dead (%1)").arg(timeStr);
}
