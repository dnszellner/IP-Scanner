// SPDX-License-Identifier: GPL-3.0-or-later
#include "IpRange.h"
#include "HostInfo.h"

#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <algorithm>

IpRange::IpRange()
    : m_start(0), m_end(0)
{
}

IpRange::IpRange(quint32 startIp, quint32 endIp)
    : m_start(std::min(startIp, endIp)), m_end(std::max(startIp, endIp))
{
}

bool IpRange::isValid() const
{
    return m_start != 0 && m_end != 0 && m_start <= m_end;
}

quint64 IpRange::count() const
{
    if (!isValid())
        return 0;
    return quint64(m_end) - quint64(m_start) + 1;
}

bool IpRange::contains(quint32 ip) const
{
    return ip >= m_start && ip <= m_end;
}

QString IpRange::toString() const
{
    if (!isValid())
        return QString();
    if (m_start == m_end)
        return ipToString(m_start);

    // If both belong to the same /24, format as e.g. 192.168.1.1-254
    if ((m_start & 0xFFFFFF00) == (m_end & 0xFFFFFF00)) {
        return QStringLiteral("%1-%2").arg(ipToString(m_start)).arg(m_end & 0xFF);
    }
    return QStringLiteral("%1-%2").arg(ipToString(m_start)).arg(ipToString(m_end));
}

IpRange IpRange::fromString(const QString &expr, bool *ok)
{
    if (ok)
        *ok = false;
    const QString s = expr.trimmed();
    if (s.isEmpty())
        return IpRange();

    // 1. CIDR notation: "192.168.1.0/24"
    if (s.contains(QLatin1Char('/'))) {
        const QStringList parts = s.split(QLatin1Char('/'));
        if (parts.size() == 2) {
            bool ipOk = false;
            const quint32 ip = ipFromString(parts[0], &ipOk);
            bool prefixOk = false;
            const int prefix = parts[1].trimmed().toInt(&prefixOk);
            if (ipOk && prefixOk && prefix >= 0 && prefix <= 32) {
                const quint32 mask = (prefix == 0) ? 0 : (~0u << (32 - prefix));
                const quint32 net = ip & mask;
                const quint32 broadcast = net | (~mask);
                // Exclude network and broadcast addresses for standard subnets (/1../30)
                quint32 start = net;
                quint32 end = broadcast;
                if (prefix >= 1 && prefix <= 30) {
                    start += 1;
                    end -= 1;
                }
                const IpRange range(start, end);
                if (range.isValid()) {
                    if (ok)
                        *ok = true;
                    return range;
                }
            }
        }
        return IpRange();
    }

    // 2. Dash range notation: "192.168.1.1-192.168.1.254" or "192.168.1.1-254"
    if (s.contains(QLatin1Char('-'))) {
        const QStringList parts = s.split(QLatin1Char('-'));
        if (parts.size() == 2) {
            bool startOk = false;
            const quint32 start = ipFromString(parts[0], &startOk);
            if (!startOk)
                return IpRange();

            const QString right = parts[1].trimmed();
            // Could be full IP or just the last octet
            bool endOk = false;
            quint32 end = ipFromString(right, &endOk);
            if (!endOk) {
                // Try as integer last octet
                bool octetOk = false;
                const int octet = right.toInt(&octetOk);
                if (octetOk && octet >= 0 && octet <= 255) {
                    end = (start & 0xFFFFFF00) | quint32(octet);
                    endOk = true;
                }
            }

            if (startOk && endOk) {
                const IpRange range(start, end);
                if (range.isValid()) {
                    if (ok)
                        *ok = true;
                    return range;
                }
            }
        }
        return IpRange();
    }

    // 3. Single IP: "192.168.1.100"
    bool singleOk = false;
    const quint32 single = ipFromString(s, &singleOk);
    if (singleOk) {
        const IpRange range(single, single);
        if (range.isValid()) {
            if (ok)
                *ok = true;
            return range;
        }
    }

    return IpRange();
}

QVector<IpRange> IpRange::parseMultiple(const QString &text)
{
    QVector<IpRange> results;
    static const QRegularExpression sepRx(QStringLiteral("[,;\\s]+"));
    const QStringList tokens = text.split(sepRx, Qt::SkipEmptyParts);
    results.reserve(tokens.size());
    for (const QString &token : tokens) {
        bool ok = false;
        const IpRange range = fromString(token, &ok);
        if (ok && range.isValid())
            results.append(range);
    }
    return results;
}

QVector<quint32> IpRange::expand(const QVector<IpRange> &ranges, quint64 maxHosts)
{
    QVector<quint32> list;
    if (ranges.isEmpty() || maxHosts == 0)
        return list;

    // Fast path for a single contiguous range (no hash set needed)
    if (ranges.size() == 1) {
        const IpRange &r = ranges.first();
        if (!r.isValid())
            return list;
        const quint64 count = std::min<quint64>(r.count(), maxHosts);
        list.reserve(static_cast<int>(count));
        for (quint64 i = 0; i < count; ++i) {
            list.append(quint32(r.startIp() + i));
        }
        return list;
    }

    quint64 estTotal = 0;
    for (const IpRange &r : ranges)
        estTotal += r.count();
    const int reserveCount = static_cast<int>(std::min<quint64>(estTotal, maxHosts));
    list.reserve(reserveCount);

    QSet<quint32> seen;
    seen.reserve(reserveCount);

    for (const IpRange &r : ranges) {
        if (!r.isValid())
            continue;
        for (quint64 ip64 = r.startIp(); ip64 <= r.endIp(); ++ip64) {
            const quint32 ip = quint32(ip64);
            if (!seen.contains(ip)) {
                seen.insert(ip);
                list.append(ip);
                if (quint64(list.size()) >= maxHosts)
                    return list;
            }
        }
    }
    return list;
}
