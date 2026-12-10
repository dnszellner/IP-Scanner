// SPDX-License-Identifier: GPL-3.0-or-later
#include "NetworkInfo.h"
#include "HostInfo.h"

#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>

namespace {
struct InterfaceCache {
    QMutex mutex;
    QElapsedTimer timer;
    QList<LocalInterface> interfaces;
    QHash<quint32, QString> ipToMac;
    bool initialized = false;
};

InterfaceCache &cache()
{
    static InterfaceCache s_cache;
    return s_cache;
}

QList<LocalInterface> queryInterfacesFromOs()
{
    QList<LocalInterface> results;
    const QList<QNetworkInterface> all = QNetworkInterface::allInterfaces();

    for (const QNetworkInterface &iface : all) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp))
            continue;

        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress addr = entry.ip();
            if (addr.protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            if (addr.isLoopback() || addr.isLinkLocal())
                continue;

            LocalInterface li;
            li.id = iface.name();
            li.name = iface.humanReadableName();
            li.friendlyName = iface.humanReadableName();
            li.ip = addr;
            li.netmask = entry.netmask();
            li.broadcast = entry.broadcast();
            li.hardwareAddress = iface.hardwareAddress();
            li.isLoopback = addr.isLoopback();
            li.isRunning = flags & QNetworkInterface::IsRunning;

            results.append(li);
        }
    }
    return results;
}

void ensureCacheValidLocked(InterfaceCache &c, bool force = false)
{
    if (!force && c.initialized && c.timer.isValid() && c.timer.elapsed() < 10000)
        return;

    c.interfaces = queryInterfacesFromOs();
    c.ipToMac.clear();
    for (const LocalInterface &li : c.interfaces) {
        c.ipToMac.insert(li.ip.toIPv4Address(), li.hardwareAddress);
    }
    c.initialized = true;
    c.timer.restart();
}
} // namespace

IpRange LocalInterface::scanRange() const
{
    if (ip.isNull() || ip.protocol() != QAbstractSocket::IPv4Protocol)
        return IpRange();

    const quint32 ip32 = ip.toIPv4Address();
    quint32 mask32 = netmask.isNull() ? 0xFFFFFF00u : netmask.toIPv4Address();
    // Cap automatic subnet range to at most a /24 around the local IP so wide
    // masks (e.g. /8 or /16 on VPNs/virtual adapters) remain practical to scan.
    if (mask32 < 0xFFFFFF00u)
        mask32 = 0xFFFFFF00u;

    const quint32 net = ip32 & mask32;
    const quint32 bcast = net | (~mask32);

    // If /24 or smaller, exclude network ID and broadcast
    quint32 start = net + 1;
    quint32 end = bcast - 1;
    if (start > end) {
        start = ip32;
        end = ip32;
    }
    return IpRange(start, end);
}

QString LocalInterface::displayText() const
{
    const QString title = friendlyName.isEmpty() ? name : friendlyName;
    return QStringLiteral("%1 (%2)").arg(title, ip.toString());
}

void NetworkInfo::refreshCache()
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c, true);
}

QList<LocalInterface> NetworkInfo::localInterfaces()
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c);
    return c.interfaces;
}

LocalInterface NetworkInfo::primaryInterface()
{
    const QList<LocalInterface> list = localInterfaces();
    for (const LocalInterface &li : list) {
        if (li.isRunning && !li.ip.isNull())
            return li;
    }
    if (!list.isEmpty())
        return list.first();

    // Fallback: dummy
    LocalInterface def;
    def.ip = QHostAddress(QStringLiteral("192.168.1.1"));
    def.netmask = QHostAddress(QStringLiteral("255.255.255.0"));
    return def;
}

QStringList NetworkInfo::allActiveScanRanges()
{
    refreshCache();
    const QList<LocalInterface> list = localInterfaces();
    QStringList ranges;

    for (const LocalInterface &li : list) {
        if (!li.isRunning || li.ip.isNull())
            continue;
        const IpRange r = li.scanRange();
        if (r.isValid()) {
            const QString s = r.toString();
            if (!ranges.contains(s))
                ranges.append(s);
        }
    }

    // Fallback to any Up interface if none reported IsRunning
    if (ranges.isEmpty()) {
        for (const LocalInterface &li : list) {
            if (li.ip.isNull())
                continue;
            const IpRange r = li.scanRange();
            if (r.isValid()) {
                const QString s = r.toString();
                if (!ranges.contains(s))
                    ranges.append(s);
            }
        }
    }

    return ranges;
}

QString NetworkInfo::defaultScanRange()
{
    const QStringList ranges = allActiveScanRanges();
    if (!ranges.isEmpty())
        return ranges.join(QStringLiteral(", "));
    return QStringLiteral("192.168.1.1-254");
}

bool NetworkInfo::isLocalIp(quint32 ip)
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c);
    return c.ipToMac.contains(ip);
}

bool NetworkInfo::isOnLocalSubnet(quint32 ip)
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c);
    for (const LocalInterface &li : c.interfaces) {
        const quint32 ifIp = li.ip.toIPv4Address();
        const quint32 rawMask = li.netmask.toIPv4Address();
        const quint32 mask = (li.netmask.isNull() || rawMask == 0) ? 0xFFFFFF00u : rawMask;
        if ((ip & mask) == (ifIp & mask))
            return true;
    }
    return false;
}

QString NetworkInfo::localMacForIp(quint32 ip)
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c);
    return c.ipToMac.value(ip);
}

QNetworkInterface NetworkInfo::interfaceForSubnet(quint32 ip)
{
    InterfaceCache &c = cache();
    QMutexLocker locker(&c.mutex);
    ensureCacheValidLocked(c);
    for (const LocalInterface &li : c.interfaces) {
        const quint32 ifIp = li.ip.toIPv4Address();
        const quint32 rawMask = li.netmask.toIPv4Address();
        const quint32 mask = (li.netmask.isNull() || rawMask == 0) ? 0xFFFFFF00u : rawMask;
        if ((ip & mask) == (ifIp & mask))
            return QNetworkInterface::interfaceFromName(li.id);
    }
    return QNetworkInterface();
}
