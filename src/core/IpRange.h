// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVector>

/// Represents a range of IPv4 addresses.
/// Can parse formats:
///   - "192.168.1.1-192.168.1.254"
///   - "192.168.1.1-254"
///   - "192.168.1.0/24" (CIDR)
///   - "192.168.1.50" (single IP)
///   - Multiple ranges separated by comma or semicolon
class IpRange
{
public:
    IpRange();
    IpRange(quint32 startIp, quint32 endIp);

    bool isValid() const;
    quint32 startIp() const { return m_start; }
    quint32 endIp() const { return m_end; }
    quint64 count() const;

    bool contains(quint32 ip) const;
    QString toString() const;

    /// Parse a single range expression (e.g. "192.168.1.1-254" or "192.168.1.0/24")
    static IpRange fromString(const QString &expr, bool *ok = nullptr);

    /// Parse multiple comma- or semicolon-separated ranges
    static QVector<IpRange> parseMultiple(const QString &text);

    /// Expand multiple ranges to a flattened, deduplicated list of IPs
    static QVector<quint32> expand(const QVector<IpRange> &ranges, quint64 maxHosts = 65536);

private:
    quint32 m_start = 0;
    quint32 m_end = 0;
};
