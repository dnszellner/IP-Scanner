// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <atomic>

struct HostInfo;

/// Multi-layered IPv6 discovery & canonicalization helper:
///  1. Local machine interfaces (QNetworkInterface)
///  2. OS IPv6 Neighbor Discovery (NDP) cache by MAC
///     - Windows: GetIpNetTable2(AF_INET6)
///     - Linux:   `ip -6 neigh show`
///     (with rate-limited `ff02::1` all-nodes multicast warm-up)
///  3. Forward DNS AAAA lookup (QHostInfo)
///  4. Direct mDNS AAAA query (RFC 6762, Type 28) for .local names
class Ipv6Resolver
{
public:
    /// Strip %scope zone ID, validate IPv6 syntax, reject loopback/unspecified/
    /// multicast/IPv4-mapped addresses, and return canonical RFC 5952 form.
    static QString normalizeIpv6(const QString &raw);

    /// Priority for ranking unicast IPv6 addresses (lower is better):
    ///  0 = Global Unicast (2000::/3)
    ///  1 = Unique Local Address (fc00::/7)
    ///  2 = Link-Local (fe80::/10)
    ///  3 = Other valid unicast IPv6
    static int ipv6Priority(const QString &normalized);

    /// Normalize, deduplicate (case-insensitive), and sort best-first.
    static QStringList rankAndDeduplicate(const QStringList &candidates);

    /// Return the single best IPv6 address from a list of candidates (or empty).
    static QString selectBestIpv6(const QStringList &candidates);

    /// Parse `ip -6 neigh show` stdout into normalized-MAC -> IPv6 list.
    /// Skips FAILED / INCOMPLETE entries and entries without `lladdr`.
    static QHash<QString, QStringList> parseLinuxIpNeighOutput(const QByteArray &output);

    /// Mark the NDP cache & warm-up state as stale (non-blocking; safe on UI thread).
    static void invalidateCache();

    /// Gently warm up the OS IPv6 neighbor cache via bounded `ff02::1` multicast
    /// ping (rate-limited to at most once every 10 seconds).
    static void primeNeighborCache();

    /// Resolve all known unicast IPv6 addresses for a discovered IPv4 host,
    /// ordered best-first (GUA > ULA > Link-Local).
    static QStringList resolveForHost(const HostInfo &host,
                                      int timeoutMs = 450,
                                      const std::atomic_bool *cancelFlag = nullptr);
};
