// SPDX-License-Identifier: GPL-3.0-or-later
#include "ArpResolver.h"
#include "HostInfo.h"
#include "NetworkInfo.h"

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStringList>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif

#ifndef Q_OS_WIN
namespace {

struct LinuxArpCache
{
    QMutex mutex;
    QElapsedTimer timer;
    QHash<quint32, QString> entries;
    bool initialized = false;
    bool procAvailable = true;
};

LinuxArpCache &linuxArpCache()
{
    static LinuxArpCache s_cache;
    return s_cache;
}

bool parseProcNetArp(QHash<quint32, QString> &outEntries)
{
    QFile arpTable(QStringLiteral("/proc/net/arp"));
    if (!arpTable.open(QIODevice::ReadOnly))
        return false;

    const QByteArray data = arpTable.readAll();
    outEntries.clear();

    const int n = data.size();
    int pos = data.indexOf('\n');
    if (pos < 0)
        return true;
    ++pos; // Skip header line

    while (pos < n) {
        int lineEnd = data.indexOf('\n', pos);
        if (lineEnd < 0)
            lineEnd = n;

        auto nextToken = [&](int &cursor, QByteArray &tok) -> bool {
            while (cursor < lineEnd && (data.at(cursor) == ' ' || data.at(cursor) == '\t' || data.at(cursor) == '\r'))
                ++cursor;
            if (cursor >= lineEnd)
                return false;
            const int start = cursor;
            while (cursor < lineEnd && data.at(cursor) != ' ' && data.at(cursor) != '\t' && data.at(cursor) != '\r')
                ++cursor;
            tok = QByteArray(data.constData() + start, cursor - start);
            return true;
        };

        int cursor = pos;
        QByteArray ipTok, hwTypeTok, flagsTok, macTok;
        if (nextToken(cursor, ipTok) && nextToken(cursor, hwTypeTok) &&
            nextToken(cursor, flagsTok) && nextToken(cursor, macTok)) {
            if (flagsTok != "0x0" && macTok != "00:00:00:00:00:00") {
                bool ipOk = false;
                const quint32 ip = ipFromString(QString::fromLatin1(ipTok), &ipOk);
                const QString mac = ArpResolver::normalizeMac(QString::fromLatin1(macTok));
                if (ipOk && ip != 0 && !mac.isEmpty()) {
                    outEntries.insert(ip, mac);
                }
            }
        }

        pos = lineEnd + 1;
    }

    return true;
}

} // namespace
#endif

QString ArpResolver::formatMac(const unsigned char *bytes, int len)
{
    if (!bytes || len < 6)
        return QString();
    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg(bytes[0], 2, 16, QLatin1Char('0'))
        .arg(bytes[1], 2, 16, QLatin1Char('0'))
        .arg(bytes[2], 2, 16, QLatin1Char('0'))
        .arg(bytes[3], 2, 16, QLatin1Char('0'))
        .arg(bytes[4], 2, 16, QLatin1Char('0'))
        .arg(bytes[5], 2, 16, QLatin1Char('0'))
        .toUpper();
}

QString ArpResolver::normalizeMac(const QString &rawMac)
{
    const QString cleaned = rawMac.trimmed().toUpper();
    if (cleaned.size() != 17)
        return QString();

    QString out;
    out.reserve(17);
    for (int i = 0; i < 17; ++i) {
        const QChar ch = cleaned.at(i);
        if ((i % 3) == 2) {
            if (ch != QLatin1Char(':') && ch != QLatin1Char('-'))
                return QString();
            out.append(QLatin1Char(':'));
        } else {
            const ushort u = ch.unicode();
            const bool isHex = (u >= '0' && u <= '9') || (u >= 'A' && u <= 'F');
            if (!isHex)
                return QString();
            out.append(ch);
        }
    }
    return out;
}

ArpResult ArpResolver::resolve(quint32 ip, bool forceRefresh)
{
    ArpResult result;
    result.ip = ip;

    // Check if this is the local machine
    if (NetworkInfo::isLocalIp(ip)) {
        const QString normMac = normalizeMac(NetworkInfo::localMacForIp(ip));
        if (!normMac.isEmpty()) {
            result.success = true;
            result.mac = normMac;
            return result;
        }
    }

    // ARP only operates on local Layer-2 subnets
    if (!NetworkInfo::isOnLocalSubnet(ip)) {
        return result;
    }

#ifdef Q_OS_WIN
    Q_UNUSED(forceRefresh);
    ULONG macAddr[2] = {0, 0};
    ULONG physAddrLen = 6;
    const IPAddr ipaddr = htonl(ip);

    const DWORD status = SendARP(ipaddr, 0, macAddr, &physAddrLen);
    if (status == NO_ERROR && physAddrLen == 6) {
        const QString mac = formatMac(reinterpret_cast<const unsigned char *>(macAddr), 6);
        if (!mac.isEmpty() && mac != QLatin1String("00:00:00:00:00:00")) {
            result.success = true;
            result.mac = mac;
            return result;
        }
    }
    return result;
#else
    LinuxArpCache &cache = linuxArpCache();
    bool procOk = false;
    {
        QMutexLocker locker(&cache.mutex);
        if (forceRefresh || !cache.initialized || !cache.timer.isValid() || cache.timer.elapsed() >= 500) {
            cache.procAvailable = parseProcNetArp(cache.entries);
            cache.initialized = true;
            cache.timer.restart();
        }
        procOk = cache.procAvailable;
        if (procOk) {
            const auto it = cache.entries.constFind(ip);
            if (it != cache.entries.constEnd()) {
                result.success = true;
                result.mac = it.value();
            }
            return result;
        }
    }

    // Fallback if /proc/net/arp is unavailable: try `ip neigh show <ip>`
    const QString ipStr = ipToString(ip);
    QProcess p;
    p.start(QStringLiteral("ip"), {QStringLiteral("neigh"), QStringLiteral("show"), ipStr});
    if (p.waitForFinished(250)) {
        const QString out = QString::fromUtf8(p.readAllStandardOutput()).simplified();
        const QStringList tokens = out.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const bool activeState = tokens.contains(QStringLiteral("REACHABLE"))
            || tokens.contains(QStringLiteral("DELAY"))
            || tokens.contains(QStringLiteral("PROBE"))
            || tokens.contains(QStringLiteral("PERMANENT"));
        const int idx = tokens.indexOf(QStringLiteral("lladdr"));
        if (activeState && idx != -1 && idx + 1 < tokens.size()) {
            const QString mac = normalizeMac(tokens[idx + 1]);
            if (!mac.isEmpty() && mac != QLatin1String("00:00:00:00:00:00")) {
                result.success = true;
                result.mac = mac;
                return result;
            }
        }
    } else if (p.state() != QProcess::NotRunning) {
        p.kill();
        p.waitForFinished(500);
    }

    return result;
#endif
}
