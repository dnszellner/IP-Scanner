// SPDX-License-Identifier: GPL-3.0-or-later
#include "Ipv6Resolver.h"
#include "ArpResolver.h"
#include "HostInfo.h"
#include "Mdns.h"

#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QHostAddress>
#include <QHostInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#endif

namespace {

constexpr qint64 kNdpCacheTtlMs = 5000;
constexpr qint64 kPrimeCooldownMs = 10000;

struct NdpCacheState
{
    QMutex mutex;
    QElapsedTimer snapshotTimer;
    QElapsedTimer primeTimer;
    bool snapshotValid = false;
    bool primeValid = false;
    bool needsPrime = true;
    QHash<QString, QStringList> macToIpv6;
};

NdpCacheState &cacheState()
{
    static NdpCacheState state;
    return state;
}

bool isIpv4Mapped(const Q_IPV6ADDR &bytes)
{
    for (int i = 0; i < 10; ++i) {
        if (bytes[i] != 0)
            return false;
    }
    return bytes[10] == 0xFF && bytes[11] == 0xFF;
}

bool isAllZero(const Q_IPV6ADDR &bytes)
{
    for (int i = 0; i < 16; ++i) {
        if (bytes[i] != 0)
            return false;
    }
    return true;
}

bool isMulticast(const Q_IPV6ADDR &bytes)
{
    return bytes[0] == 0xFF;
}

#ifndef Q_OS_WIN
QProcessEnvironment sanitizedLinuxEnv()
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString appDir = env.value(QStringLiteral("APPDIR"));
    if (!appDir.isEmpty()) {
        auto stripPrefix = [&env, &appDir](const QString &var) {
            const QString val = env.value(var);
            if (val.isEmpty())
                return;
            QStringList kept;
            for (const QString &part : val.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
                if (!part.startsWith(appDir))
                    kept.append(part);
            }
            if (kept.isEmpty())
                env.remove(var);
            else
                env.insert(var, kept.join(QLatin1Char(':')));
        };
        stripPrefix(QStringLiteral("LD_LIBRARY_PATH"));
        stripPrefix(QStringLiteral("QT_PLUGIN_PATH"));
        env.remove(QStringLiteral("APPIMAGE"));
        env.remove(QStringLiteral("APPDIR"));
        env.remove(QStringLiteral("OWD"));
    }
    return env;
}

QString findLinuxTool(const QString &name, const QStringList &fallbacks)
{
    const QString inPath = QStandardPaths::findExecutable(name);
    if (!inPath.isEmpty())
        return inPath;
    for (const QString &path : fallbacks) {
        if (QFileInfo::exists(path))
            return path;
    }
    return name;
}

void startLinuxHostTool(QProcess &proc, const QString &tool, const QStringList &args, const QStringList &fallbacks)
{
    proc.setProcessEnvironment(sanitizedLinuxEnv());
    if (QFileInfo::exists(QStringLiteral("/.flatpak-info"))) {
        QString spawner = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
        if (spawner.isEmpty() && QFileInfo::exists(QStringLiteral("/usr/bin/flatpak-spawn")))
            spawner = QStringLiteral("/usr/bin/flatpak-spawn");
        if (spawner.isEmpty())
            spawner = QStringLiteral("flatpak-spawn");
        QStringList spawnArgs = {QStringLiteral("--host"), tool};
        spawnArgs.append(args);
        proc.start(spawner, spawnArgs);
    } else {
        proc.start(findLinuxTool(tool, fallbacks), args);
    }
}
#endif

QHash<QString, QStringList> readOsNdpTable()
{
    QHash<QString, QStringList> result;

#ifdef Q_OS_WIN
    PMIB_IPNET_TABLE2 table = nullptr;
    if (GetIpNetTable2(AF_INET6, &table) == NO_ERROR && table != nullptr) {
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const MIB_IPNET_ROW2 &row = table->Table[i];
            if (row.PhysicalAddressLength != 6)
                continue;
            if (row.State == NlnsUnreachable || row.State == NlnsIncomplete)
                continue;
            if (row.Address.si_family != AF_INET6)
                continue;

            char ipBuf[INET6_ADDRSTRLEN] = {};
            if (!inet_ntop(AF_INET6,
                           const_cast<IN6_ADDR *>(&row.Address.Ipv6.sin6_addr),
                           ipBuf,
                           sizeof(ipBuf))) {
                continue;
            }

            const QString ipv6 = Ipv6Resolver::normalizeIpv6(QString::fromLatin1(ipBuf));
            if (ipv6.isEmpty())
                continue;

            const QString mac = QStringLiteral("%1:%2:%3:%4:%5:%6")
                .arg(row.PhysicalAddress[0], 2, 16, QLatin1Char('0'))
                .arg(row.PhysicalAddress[1], 2, 16, QLatin1Char('0'))
                .arg(row.PhysicalAddress[2], 2, 16, QLatin1Char('0'))
                .arg(row.PhysicalAddress[3], 2, 16, QLatin1Char('0'))
                .arg(row.PhysicalAddress[4], 2, 16, QLatin1Char('0'))
                .arg(row.PhysicalAddress[5], 2, 16, QLatin1Char('0'))
                .toUpper();

            QStringList &list = result[mac];
            if (!list.contains(ipv6, Qt::CaseInsensitive))
                list.append(ipv6);
        }
        FreeMibTable(table);
    }
#else
    QProcess proc;
    startLinuxHostTool(proc,
                       QStringLiteral("ip"),
                       QStringList{QStringLiteral("-6"), QStringLiteral("neigh"), QStringLiteral("show")},
                       QStringList{QStringLiteral("/usr/sbin/ip"), QStringLiteral("/sbin/ip")});
    if (proc.waitForFinished(1500) && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0) {
        result = Ipv6Resolver::parseLinuxIpNeighOutput(proc.readAllStandardOutput());
    }
#endif

    return result;
}

QStringList lookupLocalIpv6ForHost(const HostInfo &host)
{
    QStringList found;
    const QString targetMac = ArpResolver::normalizeMac(host.mac);
    const QString targetIp = host.ipString();

    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : ifaces) {
        if (!iface.isValid())
            continue;
        const auto flags = iface.flags();
        if ((flags & QNetworkInterface::IsLoopBack) || !(flags & QNetworkInterface::IsUp))
            continue;

        bool matches = false;
        if (!targetMac.isEmpty() && ArpResolver::normalizeMac(iface.hardwareAddress()) == targetMac)
            matches = true;

        if (!matches && host.isLocalMachine) {
            for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol &&
                    entry.ip().toString() == targetIp) {
                    matches = true;
                    break;
                }
            }
        }

        if (!matches)
            continue;

        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv6Protocol)
                continue;
            const QString norm = Ipv6Resolver::normalizeIpv6(entry.ip().toString());
            if (!norm.isEmpty())
                found.append(norm);
        }
    }
    return found;
}

QStringList lookupDnsAaaa(const QString &hostname, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    if (hostname.isEmpty() || (cancelFlag && cancelFlag->load()))
        return {};

    QHostInfo resultInfo;
    bool completed = false;
    QEventLoop loop;

    const int lookupId = QHostInfo::lookupHost(hostname, &loop, [&](const QHostInfo &info) {
        resultInfo = info;
        completed = true;
        loop.quit();
    });

    if (!completed) {
        QTimer timeoutTimer(&loop);
        timeoutTimer.setSingleShot(true);
        QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timeoutTimer.start(qMax(120, timeoutMs));

        if (cancelFlag) {
            auto *cancelTimer = new QTimer(&loop);
            QObject::connect(cancelTimer, &QTimer::timeout, &loop, [&]() {
                if (cancelFlag->load())
                    loop.quit();
            });
            cancelTimer->start(60);
        }

        loop.exec();
    }

    if (!completed) {
        if (lookupId >= 0)
            QHostInfo::abortHostLookup(lookupId);
        return {};
    }

    if (resultInfo.error() != QHostInfo::NoError)
        return {};

    QStringList out;
    for (const QHostAddress &addr : resultInfo.addresses()) {
        if (addr.protocol() != QAbstractSocket::IPv6Protocol)
            continue;
        const QString norm = Ipv6Resolver::normalizeIpv6(addr.toString());
        if (!norm.isEmpty())
            out.append(norm);
    }
    return out;
}

QStringList lookupNdpByMac(const QString &mac)
{
    const QString normMac = ArpResolver::normalizeMac(mac);
    if (normMac.isEmpty())
        return {};

    NdpCacheState &state = cacheState();
    bool doPrime = false;
    bool needRefresh = false;

    {
        QMutexLocker locker(&state.mutex);
        if (state.needsPrime && (!state.primeValid || state.primeTimer.elapsed() >= kPrimeCooldownMs)) {
            doPrime = true;
            state.needsPrime = false;
            state.primeTimer.restart();
            state.primeValid = true;
            state.snapshotValid = false;
        } else if (!state.snapshotValid || state.snapshotTimer.elapsed() >= kNdpCacheTtlMs) {
            needRefresh = true;
        }
    }

    if (doPrime) {
        Ipv6Resolver::primeNeighborCache();
        needRefresh = true;
    }

    if (needRefresh) {
        const QHash<QString, QStringList> fresh = readOsNdpTable();
        QMutexLocker locker(&state.mutex);
        state.macToIpv6 = fresh;
        state.snapshotTimer.restart();
        state.snapshotValid = true;
    }

    QMutexLocker locker(&state.mutex);
    return state.macToIpv6.value(normMac);
}

bool hasGlobalOrUla(const QStringList &candidates)
{
    for (const QString &c : candidates) {
        const QString n = Ipv6Resolver::normalizeIpv6(c);
        if (!n.isEmpty() && Ipv6Resolver::ipv6Priority(n) <= 1)
            return true;
    }
    return false;
}

void runBoundedMulticastPings()
{
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    std::vector<std::unique_ptr<QProcess>> procs;
    procs.reserve(3);

    for (const QNetworkInterface &iface : ifaces) {
        if (procs.size() >= 3)
            break;
        if (!iface.isValid())
            continue;
        const auto flags = iface.flags();
        if ((flags & QNetworkInterface::IsLoopBack) ||
            !(flags & QNetworkInterface::IsUp) ||
            !(flags & QNetworkInterface::IsRunning) ||
            !(flags & QNetworkInterface::CanMulticast)) {
            continue;
        }

        bool hasIpv6 = false;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv6Protocol &&
                !Ipv6Resolver::normalizeIpv6(entry.ip().toString()).isEmpty()) {
                hasIpv6 = true;
                break;
            }
        }
        if (!hasIpv6)
            continue;

        auto proc = std::make_unique<QProcess>();
#ifdef Q_OS_WIN
        const int idx = iface.index();
        if (idx <= 0)
            continue;
        proc->start(QStringLiteral("ping"),
                    QStringList{QStringLiteral("-6"),
                                QStringLiteral("-n"), QStringLiteral("1"),
                                QStringLiteral("-w"), QStringLiteral("200"),
                                QStringLiteral("ff02::1%%1").arg(idx)});
#else
        const QString name = iface.name();
        if (name.isEmpty())
            continue;
        startLinuxHostTool(*proc,
                           QStringLiteral("ping"),
                           QStringList{QStringLiteral("-6"),
                                       QStringLiteral("-c"), QStringLiteral("1"),
                                       QStringLiteral("-W"), QStringLiteral("1"),
                                       QStringLiteral("-I"), name,
                                       QStringLiteral("ff02::1")},
                           QStringList{QStringLiteral("/usr/bin/ping"), QStringLiteral("/bin/ping")});
#endif
        procs.push_back(std::move(proc));
    }

    if (procs.empty())
        return;

    QElapsedTimer timer;
    timer.start();
    const qint64 maxWaitMs = 300;
    for (auto &proc : procs) {
        const qint64 remaining = maxWaitMs - timer.elapsed();
        if (remaining > 0)
            proc->waitForFinished(static_cast<int>(remaining));
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(100);
        }
    }
}

} // namespace

QString Ipv6Resolver::normalizeIpv6(const QString &raw)
{
    QString cleaned = raw.trimmed();
    if (cleaned.isEmpty())
        return QString();

    const int scopePos = cleaned.indexOf(QLatin1Char('%'));
    if (scopePos >= 0)
        cleaned.truncate(scopePos);

    if (cleaned.startsWith(QLatin1Char('[')) && cleaned.endsWith(QLatin1Char(']')))
        cleaned = cleaned.mid(1, cleaned.size() - 2);

    cleaned = cleaned.trimmed();
    if (cleaned.isEmpty() || !cleaned.contains(QLatin1Char(':')))
        return QString();

    QHostAddress addr(cleaned);
    if (addr.isNull() || addr.protocol() != QAbstractSocket::IPv6Protocol)
        return QString();

    const Q_IPV6ADDR bytes = addr.toIPv6Address();
    if (isAllZero(bytes) || addr.isLoopback() || isMulticast(bytes) || isIpv4Mapped(bytes))
        return QString();

    // Strip any zone scope from QHostAddress output just in case
    QString out = addr.toString();
    const int outScope = out.indexOf(QLatin1Char('%'));
    if (outScope >= 0)
        out.truncate(outScope);
    return out;
}

int Ipv6Resolver::ipv6Priority(const QString &normalized)
{
    QHostAddress addr(normalized);
    if (addr.isNull() || addr.protocol() != QAbstractSocket::IPv6Protocol)
        return 99;

    const Q_IPV6ADDR bytes = addr.toIPv6Address();
    if ((bytes[0] & 0xE0) == 0x20) // 2000::/3 Global Unicast
        return 0;
    if ((bytes[0] & 0xFE) == 0xFC) // fc00::/7 Unique Local Address
        return 1;
    if (bytes[0] == 0xFE && (bytes[1] & 0xC0) == 0x80) // fe80::/10 Link-Local
        return 2;
    return 3;
}

QStringList Ipv6Resolver::rankAndDeduplicate(const QStringList &candidates)
{
    QStringList unique;
    for (const QString &raw : candidates) {
        const QString norm = normalizeIpv6(raw);
        if (norm.isEmpty())
            continue;
        if (!unique.contains(norm, Qt::CaseInsensitive))
            unique.append(norm);
    }

    std::sort(unique.begin(), unique.end(), [](const QString &a, const QString &b) {
        const int pa = ipv6Priority(a);
        const int pb = ipv6Priority(b);
        if (pa != pb)
            return pa < pb;
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    return unique;
}

QString Ipv6Resolver::selectBestIpv6(const QStringList &candidates)
{
    const QStringList ranked = rankAndDeduplicate(candidates);
    return ranked.isEmpty() ? QString() : ranked.first();
}

QHash<QString, QStringList> Ipv6Resolver::parseLinuxIpNeighOutput(const QByteArray &output)
{
    QHash<QString, QStringList> result;
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &rawLine : lines) {
        const QString line = QString::fromUtf8(rawLine).trimmed();
        if (line.isEmpty())
            continue;

        const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (tokens.size() < 4)
            continue;

        // Skip unreachable / incomplete states
        const QString lastToken = tokens.last().toUpper();
        if (lastToken == QLatin1String("FAILED") || lastToken == QLatin1String("INCOMPLETE"))
            continue;

        const int lladdrIdx = tokens.indexOf(QStringLiteral("lladdr"));
        if (lladdrIdx < 0 || lladdrIdx + 1 >= tokens.size())
            continue;

        const QString ipv6 = normalizeIpv6(tokens.first());
        if (ipv6.isEmpty())
            continue;

        const QString mac = ArpResolver::normalizeMac(tokens.at(lladdrIdx + 1));
        if (mac.isEmpty())
            continue;

        QStringList &list = result[mac];
        if (!list.contains(ipv6, Qt::CaseInsensitive))
            list.append(ipv6);
    }
    return result;
}

void Ipv6Resolver::invalidateCache()
{
    NdpCacheState &state = cacheState();
    QMutexLocker locker(&state.mutex);
    state.snapshotValid = false;
    state.needsPrime = true;
}

void Ipv6Resolver::primeNeighborCache()
{
    runBoundedMulticastPings();
    NdpCacheState &state = cacheState();
    QMutexLocker locker(&state.mutex);
    state.snapshotValid = false;
    state.needsPrime = false;
    state.primeTimer.restart();
    state.primeValid = true;
}

QStringList Ipv6Resolver::resolveForHost(const HostInfo &host,
                                         int timeoutMs,
                                         const std::atomic_bool *cancelFlag)
{
    if (cancelFlag && cancelFlag->load())
        return {};

    QStringList collected;

    // Layer 1: Local machine interfaces
    collected.append(lookupLocalIpv6ForHost(host));

    // Layer 2: OS NDP neighbor table by MAC
    if (!host.mac.isEmpty() && !(cancelFlag && cancelFlag->load())) {
        collected.append(lookupNdpByMac(host.mac));
    }

    // Layer 3: Forward DNS AAAA lookup (helps discover GUAs & routed hosts)
    if (!(cancelFlag && cancelFlag->load())) {
        const QString ipStr = host.ipString();
        QStringList hostnames;
        auto addCandidate = [&hostnames, &ipStr](const QString &name) {
            const QString trimmed = name.trimmed();
            if (trimmed.isEmpty() || trimmed == ipStr)
                return;
            if (!hostnames.contains(trimmed, Qt::CaseInsensitive))
                hostnames.append(trimmed);
        };

        addCandidate(host.dnsName);
        addCandidate(host.hostName);
        if (!host.mdnsName.isEmpty()) {
            QString mdnsFqdn = host.mdnsName.trimmed();
            if (!mdnsFqdn.contains(QLatin1Char('.')))
                mdnsFqdn.append(QStringLiteral(".local"));
            addCandidate(mdnsFqdn);
        }

        const int maxLookups = qMin<int>(hostnames.size(), 2);
        const int dnsTimeout = qBound(150, timeoutMs, 500);
        for (int i = 0; i < maxLookups; ++i) {
            if (cancelFlag && cancelFlag->load())
                break;
            collected.append(lookupDnsAaaa(hostnames.at(i), dnsTimeout, cancelFlag));
        }
    }

    // Layer 4: Direct mDNS AAAA query (RFC 6762, Type 28) when still missing GUA/ULA
    if (!host.mdnsName.isEmpty() && !hasGlobalOrUla(collected) && !(cancelFlag && cancelFlag->load())) {
        collected.append(Mdns::resolveIpv6(host.mdnsName, qBound(150, timeoutMs, 400), cancelFlag));
    }

    return rankAndDeduplicate(collected);
}
