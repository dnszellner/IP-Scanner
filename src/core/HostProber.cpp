// SPDX-License-Identifier: GPL-3.0-or-later
#include "HostProber.h"
#include "ArpResolver.h"
#include "Ipv6Resolver.h"
#include "Mdns.h"
#include "NetBios.h"
#include "NetworkInfo.h"
#include "OuiDatabase.h"
#include "Pinger.h"
#include "PortProbe.h"
#include "Shares.h"

#include <QEventLoop>
#include <QHostInfo>
#include <QTimer>

QString HostProber::reverseDns(quint32 ip, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    if (cancelFlag && cancelFlag->load())
        return QString();

    const QString ipStr = ipToString(ip);
    const int clampedTimeoutMs = qMax(100, timeoutMs);

    QHostInfo resultInfo;
    bool completed = false;
    QEventLoop loop;

    const int lookupId = QHostInfo::lookupHost(ipStr, &loop, [&](const QHostInfo &info) {
        resultInfo = info;
        completed = true;
        loop.quit();
    });

    if (!completed) {
        QTimer timeoutTimer(&loop);
        timeoutTimer.setSingleShot(true);
        QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timeoutTimer.start(clampedTimeoutMs);

        if (cancelFlag) {
            auto *cancelTimer = new QTimer(&loop);
            QObject::connect(cancelTimer, &QTimer::timeout, &loop, [&]() {
                if (cancelFlag->load())
                    loop.quit();
            });
            cancelTimer->start(75);
        }

        loop.exec();
    }

    if (!completed) {
        if (lookupId >= 0)
            QHostInfo::abortHostLookup(lookupId);
        return QString();
    }

    if (resultInfo.error() == QHostInfo::NoError) {
        const QString name = sanitizeNetworkText(resultInfo.hostName(), 253);
        if (!name.isEmpty() && name != ipStr)
            return name;
    }
    return QString();
}

HostInfo HostProber::probe(quint32 ip,
                           const ScanOptions &options,
                           const std::atomic_bool *cancelFlag,
                           const std::function<void()> &pauseHook)
{
    auto checkPauseAndCancel = [cancelFlag, &pauseHook]() -> bool {
        if (pauseHook)
            pauseHook();
        return cancelFlag && cancelFlag->load();
    };

    HostInfo host;
    host.ip = ip;
    host.status = HostStatus::Dead;
    host.isLocalMachine = NetworkInfo::isLocalIp(ip);

    if (checkPauseAndCancel())
        return host;

    bool isAlive = host.isLocalMachine;
    if (host.isLocalMachine) {
        host.rttMs = 0;
        host.detectedBy = QStringLiteral("Local");
        host.mac = ArpResolver::normalizeMac(NetworkInfo::localMacForIp(ip));
    }

#ifdef Q_OS_WIN
    // 1. Active ARP Resolution via SendARP (Windows)
    if (options.enableArp) {
        if (checkPauseAndCancel())
            return host;
        const ArpResult arp = ArpResolver::resolve(ip);
        if (arp.success && !arp.mac.isEmpty()) {
            host.mac = arp.mac;
            isAlive = true;
            if (host.detectedBy.isEmpty())
                host.detectedBy = QStringLiteral("ARP");
        }
    }
#endif

    if (checkPauseAndCancel())
        return host;

    // 2. Ping check (ICMP and concurrent TCP ping fallback)
    if (!isAlive && (options.enableIcmp || options.enableTcpPing)) {
        const PingResult pr = options.enableIcmp
            ? Pinger::ping(ip, options.pingTimeoutMs, options.enableTcpPing)
            : Pinger::pingTcp(ip, {445, 139, 80, 443, 22, 3389}, qMin(options.pingTimeoutMs, 350));
        if (pr.alive) {
            isAlive = true;
            host.rttMs = pr.rttMs;
            host.detectedBy = pr.method;
        }
    } else if (isAlive && !host.isLocalMachine && options.enableIcmp) {
        // Already known alive via ARP; still measure RTT quickly
        const PingResult pr = Pinger::pingIcmp(ip, qMax(150, options.pingTimeoutMs / 2));
        if (pr.alive) {
            host.rttMs = pr.rttMs;
        }
    }

    if (!isAlive) {
        host.status = HostStatus::Dead;
        return host;
    }

    host.status = HostStatus::Alive;
    host.lastSeen = QDateTime::currentDateTime();

    // On Linux, /proc/net/arp is populated by the kernel after ICMP/TCP packets are sent;
    // re-resolve MAC if still empty after ping succeeded.
    if (options.enableArp && host.mac.isEmpty()) {
        const ArpResult arp = ArpResolver::resolve(ip, true);
        if (arp.success && !arp.mac.isEmpty()) {
            host.mac = arp.mac;
        }
    }

    if (checkPauseAndCancel())
        return host;

    // 3. Reverse DNS
    if (options.enableDns) {
        host.dnsName = reverseDns(ip, qMin(options.pingTimeoutMs * 2, 1500), cancelFlag);
        if (!host.dnsName.isEmpty())
            host.hostName = host.dnsName;
    }

    if (checkPauseAndCancel())
        return host;

    // 4. NetBIOS Name Query
    if (options.enableNetBios) {
        const NetBiosInfo nb = NetBios::query(ip, qMin(options.pingTimeoutMs, 500));
        if (nb.success) {
            host.netbiosName = nb.computerName;
            host.workgroup = nb.workgroup;
            host.netbiosUser = nb.userName;

            if (host.hostName.isEmpty() && !nb.computerName.isEmpty())
                host.hostName = nb.computerName;

            if (host.mac.isEmpty() && !nb.macAddress.isEmpty())
                host.mac = nb.macAddress;
        }
    }

    if (checkPauseAndCancel())
        return host;

    // 5. Multicast DNS (mDNS / RFC 6762) and LLMNR (RFC 4795)
    const bool onLocalSubnet = NetworkInfo::isOnLocalSubnet(ip);
    const QString ipStr = ipToString(ip);
    auto needsHostName = [&host, &ipStr]() {
        return host.hostName.isEmpty() || host.hostName == ipStr;
    };

    if (options.enableMdns && needsHostName()) {
        const MdnsInfo md = Mdns::query(ip, qMin(options.pingTimeoutMs, 450), onLocalSubnet);
        if (md.success && !md.hostName.isEmpty()) {
            host.mdnsName = md.hostName;
            if (needsHostName())
                host.hostName = md.hostName;
        }
    }

    if ((options.enableMdns || options.enableDns) && needsHostName()) {
        if (checkPauseAndCancel())
            return host;
        const MdnsInfo ll = Mdns::queryLlmnr(ip, qMin(options.pingTimeoutMs, 350), onLocalSubnet);
        if (ll.success && !ll.hostName.isEmpty()) {
            host.hostName = ll.hostName;
        }
    }

    // 6. MAC OUI Vendor Lookup
    if (options.enableOuiLookup && !host.mac.isEmpty()) {
        host.vendor = OuiDatabase::instance().lookup(host.mac);
    }

    if (checkPauseAndCancel())
        return host;

    // 7. Concurrent Port Probing & Banner Grabbing
    if (options.enablePortScan && !options.ports.isEmpty()) {
        host.services = PortProbe::probePorts(ip, options.ports, options.portTimeoutMs, cancelFlag);
    }

    if (checkPauseAndCancel())
        return host;

    // 7b. TCP/SNMP hostname fallbacks when UDP name protocols missed or are blocked
    if (options.enableNetBios && (host.netbiosName.isEmpty() || needsHostName()) && host.hasService(445)) {
        if (checkPauseAndCancel())
            return host;
        const NetBiosInfo smb = NetBios::querySmbNtlm(ip, qMin(options.pingTimeoutMs, 450));
        if (smb.success) {
            if (host.netbiosName.isEmpty() && !smb.computerName.isEmpty())
                host.netbiosName = smb.computerName;
            if (host.workgroup.isEmpty() && !smb.workgroup.isEmpty())
                host.workgroup = smb.workgroup;
            if (needsHostName() && !smb.computerName.isEmpty())
                host.hostName = smb.computerName;
        }
    }

    if ((options.enableDns || options.enableMdns) && needsHostName()) {
        for (const quint16 tlsPort : {quint16(3389), quint16(443), quint16(8443)}) {
            if (checkPauseAndCancel())
                return host;
            if (host.hasService(tlsPort)) {
                const QString certName = PortProbe::queryTlsHostName(ip, tlsPort, 400);
                if (!certName.isEmpty()) {
                    host.hostName = certName;
                    break;
                }
            }
        }
    }

    if (options.enableSnmp && needsHostName()) {
        if (checkPauseAndCancel())
            return host;
        const QString snmpName = Mdns::querySnmpSysName(ip, 220);
        if (!snmpName.isEmpty())
            host.hostName = snmpName;
    }

    if (options.enableSnmp && (host.hasService(9100) || host.hasService(515) || host.hasService(631))) {
        bool needsPrinterDetail = false;
        for (const ServiceInfo &svc : host.services) {
            if ((svc.port == 9100 || svc.port == 515 || svc.port == 631) && svc.detail.isEmpty()) {
                needsPrinterDetail = true;
                break;
            }
        }
        if (needsPrinterDetail && !checkPauseAndCancel()) {
            const QString sysDescr = Mdns::querySnmpSysDescr(ip, 220);
            if (!sysDescr.isEmpty()) {
                for (ServiceInfo &svc : host.services) {
                    if ((svc.port == 9100 || svc.port == 515 || svc.port == 631) && svc.detail.isEmpty())
                        svc.detail = sysDescr;
                }
            }
        }
    }

    if (checkPauseAndCancel())
        return host;

    // 7c. IPv6 Address Discovery (local interfaces, NDP cache, DNS AAAA, mDNS AAAA)
    if (options.enableIpv6) {
        host.ipv6Addresses = Ipv6Resolver::resolveForHost(host, qMin(options.pingTimeoutMs, 600), cancelFlag);
        host.ipv6 = Ipv6Resolver::selectBestIpv6(host.ipv6Addresses);
    }

    if (checkPauseAndCancel())
        return host;

    // 8. Network Shares & Printers Enumeration (SMB, NFS exports, Anonymous FTP, IPP)
    if (options.enableShares) {
        if (host.hasService(445) || host.hasService(139))
            host.shares.append(Shares::enumerateShares(ip, QString(), 1500, cancelFlag));
        if (!checkPauseAndCancel() && (host.hasService(2049) || host.hasService(111)))
            host.shares.append(Shares::enumerateNfsExports(ip, 1000, cancelFlag));
        if (!checkPauseAndCancel() && host.hasService(21))
            host.shares.append(Shares::enumerateFtpDirectories(ip, 21, 1000, cancelFlag));
        if (!checkPauseAndCancel() && host.hasService(631))
            host.shares.append(Shares::enumerateIppPrinters(ip, 631, 1000, cancelFlag));
    }

    return host;
}
