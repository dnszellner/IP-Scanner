// SPDX-License-Identifier: GPL-3.0-or-later
#include "HostInfo.h"
#include "ArpResolver.h"

#include <QJsonArray>
#include <QStringList>

QString sanitizeNetworkText(const QString &input, int maxLen)
{
    if (input.isEmpty() || maxLen <= 0)
        return QString();

    QString out;
    out.reserve(qMin(input.size(), maxLen));
    for (const QChar &ch : input) {
        const ushort u = ch.unicode();
        // Strip C0/C1 control chars (0x00..0x1F, 0x7F..0x9F)
        if (u < 0x20 || (u >= 0x7F && u <= 0x9F))
            continue;
        // Strip Unicode Bidirectional override / isolate / mark chars (Trojan Source / Bidi spoofing CWE-1007)
        if (u == 0x061C || u == 0x200E || u == 0x200F ||
            (u >= 0x202A && u <= 0x202E) ||
            (u >= 0x2066 && u <= 0x2069))
            continue;
        // Strip zero-width spaces, BOM, and non-characters
        if ((u >= 0x200B && u <= 0x200D) || u == 0xFEFF || u == 0xFFFE || u == 0xFFFF)
            continue;

        out.append(ch);
        if (out.size() >= maxLen)
            break;
    }
    return out.trimmed();
}

QString ipToString(quint32 ip)
{
    return QStringLiteral("%1.%2.%3.%4")
        .arg(ip >> 24)
        .arg((ip >> 16) & 0xFF)
        .arg((ip >> 8) & 0xFF)
        .arg(ip & 0xFF);
}

quint32 ipFromString(const QString &text, bool *ok)
{
    if (ok)
        *ok = false;

    int pos = 0;
    int end = text.size();
    while (pos < end && text.at(pos).isSpace())
        ++pos;
    while (end > pos && text.at(end - 1).isSpace())
        --end;

    if (pos >= end)
        return 0;

    quint32 result = 0;
    for (int octetIdx = 0; octetIdx < 4; ++octetIdx) {
        if (octetIdx > 0) {
            if (pos >= end || text.at(pos) != QLatin1Char('.'))
                return 0;
            ++pos;
        }

        int digits = 0;
        int val = 0;
        while (pos < end) {
            const ushort u = text.at(pos).unicode();
            if (u < '0' || u > '9')
                break;
            if (++digits > 3)
                return 0;
            val = val * 10 + (u - '0');
            ++pos;
        }
        if (digits == 0 || val > 255)
            return 0;

        result = (result << 8) | quint32(val);
    }

    if (pos != end)
        return 0;

    if (ok)
        *ok = true;
    return result;
}

QString HostInfo::displayName() const
{
    if (!hostName.isEmpty())
        return hostName;
    if (!dnsName.isEmpty())
        return dnsName;
    if (!netbiosName.isEmpty())
        return netbiosName;
    if (!mdnsName.isEmpty())
        return mdnsName;
    return ipString();
}

bool HostInfo::hasService(quint16 port) const
{
    return service(port) != nullptr;
}

const ServiceInfo *HostInfo::service(quint16 port) const
{
    for (const ServiceInfo &s : services) {
        if (s.port == port)
            return &s;
    }
    return nullptr;
}

bool HostInfo::isPrinter() const
{
    if (hasService(631) || hasService(9100) || hasService(515))
        return true;
    for (const ShareInfo &sh : shares) {
        if (sh.printer)
            return true;
    }
    return false;
}

static QString statusToString(HostStatus s)
{
    switch (s) {
    case HostStatus::Alive: return QStringLiteral("alive");
    case HostStatus::Dead: return QStringLiteral("dead");
    default: return QStringLiteral("unknown");
    }
}

static HostStatus statusFromString(const QString &s)
{
    if (s == QLatin1String("alive"))
        return HostStatus::Alive;
    if (s == QLatin1String("dead"))
        return HostStatus::Dead;
    return HostStatus::Unknown;
}

QJsonObject HostInfo::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("ip"), ipString());
    o.insert(QStringLiteral("status"), statusToString(status));
    o.insert(QStringLiteral("rtt"), rttMs);
    o.insert(QStringLiteral("detectedBy"), detectedBy);
    o.insert(QStringLiteral("name"), hostName);
    o.insert(QStringLiteral("dnsName"), dnsName);
    o.insert(QStringLiteral("netbiosName"), netbiosName);
    o.insert(QStringLiteral("netbiosUser"), netbiosUser);
    o.insert(QStringLiteral("workgroup"), workgroup);
    o.insert(QStringLiteral("mdnsName"), mdnsName);
    o.insert(QStringLiteral("mac"), mac);
    if (!ipv6.isEmpty())
        o.insert(QStringLiteral("ipv6"), ipv6);
    if (!ipv6Addresses.isEmpty()) {
        QJsonArray v6Arr;
        for (const QString &addr : ipv6Addresses)
            v6Arr.append(addr);
        o.insert(QStringLiteral("ipv6Addresses"), v6Arr);
    }
    o.insert(QStringLiteral("vendor"), vendor);
    o.insert(QStringLiteral("comment"), comment);
    if (lastSeen.isValid())
        o.insert(QStringLiteral("lastSeen"), lastSeen.toString(Qt::ISODate));

    QJsonArray svc;
    for (const ServiceInfo &s : services) {
        QJsonObject so;
        so.insert(QStringLiteral("port"), int(s.port));
        so.insert(QStringLiteral("name"), s.name);
        so.insert(QStringLiteral("detail"), s.detail);
        svc.append(so);
    }
    o.insert(QStringLiteral("services"), svc);

    QJsonArray sh;
    for (const ShareInfo &s : shares) {
        QJsonObject so;
        so.insert(QStringLiteral("name"), s.name);
        so.insert(QStringLiteral("remark"), s.remark);
        so.insert(QStringLiteral("printer"), s.printer);
        so.insert(QStringLiteral("protocol"), s.protocol.isEmpty() ? QStringLiteral("SMB") : s.protocol);
        sh.append(so);
    }
    o.insert(QStringLiteral("shares"), sh);
    return o;
}

HostInfo HostInfo::fromJson(const QJsonObject &o)
{
    HostInfo h;
    h.ip = ipFromString(o.value(QStringLiteral("ip")).toString());
    h.status = statusFromString(o.value(QStringLiteral("status")).toString());
    h.rttMs = qBound(-1, o.value(QStringLiteral("rtt")).toInt(-1), 60000);
    h.detectedBy = sanitizeNetworkText(o.value(QStringLiteral("detectedBy")).toString(), 32);
    h.hostName = sanitizeNetworkText(o.value(QStringLiteral("name")).toString(), 253);
    h.dnsName = sanitizeNetworkText(o.value(QStringLiteral("dnsName")).toString(), 253);
    h.netbiosName = sanitizeNetworkText(o.value(QStringLiteral("netbiosName")).toString(), 64);
    h.netbiosUser = sanitizeNetworkText(o.value(QStringLiteral("netbiosUser")).toString(), 64);
    h.workgroup = sanitizeNetworkText(o.value(QStringLiteral("workgroup")).toString(), 64);
    h.mdnsName = sanitizeNetworkText(o.value(QStringLiteral("mdnsName")).toString(), 253);
    h.mac = ArpResolver::normalizeMac(o.value(QStringLiteral("mac")).toString());
    h.ipv6 = sanitizeNetworkText(o.value(QStringLiteral("ipv6")).toString(), 64);
    const QJsonArray v6Arr = o.value(QStringLiteral("ipv6Addresses")).toArray();
    const int maxV6 = qMin<int>(v6Arr.size(), 32);
    for (int i = 0; i < maxV6; ++i) {
        const QString addr = sanitizeNetworkText(v6Arr.at(i).toString(), 64);
        if (!addr.isEmpty() && !h.ipv6Addresses.contains(addr, Qt::CaseInsensitive))
            h.ipv6Addresses.append(addr);
    }
    if (h.ipv6.isEmpty() && !h.ipv6Addresses.isEmpty())
        h.ipv6 = h.ipv6Addresses.first();
    else if (!h.ipv6.isEmpty() && !h.ipv6Addresses.contains(h.ipv6, Qt::CaseInsensitive))
        h.ipv6Addresses.prepend(h.ipv6);
    h.vendor = sanitizeNetworkText(o.value(QStringLiteral("vendor")).toString(), 128);
    h.comment = sanitizeNetworkText(o.value(QStringLiteral("comment")).toString(), 512);
    h.lastSeen = QDateTime::fromString(o.value(QStringLiteral("lastSeen")).toString(), Qt::ISODate);

    const QJsonArray svc = o.value(QStringLiteral("services")).toArray();
    const int maxServices = qMin<int>(svc.size(), 128);
    for (int i = 0; i < maxServices; ++i) {
        const QJsonObject so = svc.at(i).toObject();
        const int portVal = so.value(QStringLiteral("port")).toInt();
        if (portVal <= 0 || portVal > 65535)
            continue;
        ServiceInfo s;
        s.port = quint16(portVal);
        s.name = sanitizeNetworkText(so.value(QStringLiteral("name")).toString(), 64);
        s.detail = sanitizeNetworkText(so.value(QStringLiteral("detail")).toString(), 120);
        h.services.append(s);
    }
    const QJsonArray sh = o.value(QStringLiteral("shares")).toArray();
    const int maxShares = qMin<int>(sh.size(), 128);
    for (int i = 0; i < maxShares; ++i) {
        const QJsonObject so = sh.at(i).toObject();
        ShareInfo s;
        s.name = sanitizeNetworkText(so.value(QStringLiteral("name")).toString(), 160);
        s.remark = sanitizeNetworkText(so.value(QStringLiteral("remark")).toString(), 256);
        s.printer = so.value(QStringLiteral("printer")).toBool();
        const QString proto = sanitizeNetworkText(so.value(QStringLiteral("protocol")).toString(), 16).toUpper();
        s.protocol = proto.isEmpty() ? QStringLiteral("SMB") : proto;
        if (!s.name.isEmpty())
            h.shares.append(s);
    }
    return h;
}
