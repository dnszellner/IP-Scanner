// SPDX-License-Identifier: GPL-3.0-or-later
#include "Mdns.h"
#include "HostInfo.h"
#include "NetworkInfo.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QStringList>
#include <QUdpSocket>

static void appendLabel(QByteArray &packet, const QString &label)
{
    const QByteArray utf = label.toUtf8();
    packet.append(static_cast<char>(utf.size()));
    packet.append(utf);
}

static QString sanitizePrintable(const QString &str)
{
    return sanitizeNetworkText(str, 253);
}

static QString expectedReversePtrName(quint32 ip)
{
    const quint8 a = (ip >> 24) & 0xFF;
    const quint8 b = (ip >> 16) & 0xFF;
    const quint8 c = (ip >> 8) & 0xFF;
    const quint8 d = ip & 0xFF;
    return QStringLiteral("%1.%2.%3.%4.in-addr.arpa").arg(d).arg(c).arg(b).arg(a);
}

static QByteArray buildReversePtrPacket(quint32 ip, quint16 txId, quint16 qclass)
{
    QByteArray packet;
    const unsigned char txHi = static_cast<unsigned char>((txId >> 8) & 0xFF);
    const unsigned char txLo = static_cast<unsigned char>(txId & 0xFF);

    // Header (12 bytes)
    packet.append(static_cast<char>(txHi)); packet.append(static_cast<char>(txLo));
    packet.append(char(0x00)); packet.append(char(0x00)); // Standard query
    packet.append(char(0x00)); packet.append(char(0x01)); // QDCOUNT = 1
    packet.append(char(0x00)); packet.append(char(0x00)); // ANCOUNT = 0
    packet.append(char(0x00)); packet.append(char(0x00)); // NSCOUNT = 0
    packet.append(char(0x00)); packet.append(char(0x00)); // ARCOUNT = 0

    const quint8 a = (ip >> 24) & 0xFF;
    const quint8 b = (ip >> 16) & 0xFF;
    const quint8 c = (ip >> 8) & 0xFF;
    const quint8 d = ip & 0xFF;

    appendLabel(packet, QString::number(d));
    appendLabel(packet, QString::number(c));
    appendLabel(packet, QString::number(b));
    appendLabel(packet, QString::number(a));
    appendLabel(packet, QStringLiteral("in-addr"));
    appendLabel(packet, QStringLiteral("arpa"));
    packet.append(char(0x00)); // Terminating label

    // Type: PTR (12 = 0x000C)
    packet.append(char(0x00)); packet.append(char(0x0C));
    // Class: IN (0x0001) or QU (0x8001)
    packet.append(static_cast<char>((qclass >> 8) & 0xFF));
    packet.append(static_cast<char>(qclass & 0xFF));
    return packet;
}

static QString parseDnsName(const unsigned char *buf, int len, int &offset, int depth = 0)
{
    if (depth > 10 || offset < 0 || offset >= len)
        return QString();

    QStringList parts;
    int totalChars = 0;
    while (offset < len) {
        const unsigned char labelLen = buf[offset++];
        if (labelLen == 0)
            break;

        // Compression pointer
        if ((labelLen & 0xC0) == 0xC0) {
            if (offset >= len)
                break;
            int pointer = ((labelLen & 0x3F) << 8) | buf[offset++];
            const QString suffix = parseDnsName(buf, len, pointer, depth + 1);
            if (!suffix.isEmpty())
                parts.append(suffix);
            break;
        }

        // Reject invalid/reserved label types or labels exceeding RFC 1035 63-octet limit
        if ((labelLen & 0xC0) != 0 || labelLen > 63 || offset + labelLen > len)
            break;

        totalChars += labelLen + 1;
        if (totalChars > 255)
            break;

        parts.append(QString::fromUtf8(reinterpret_cast<const char *>(buf + offset), labelLen));
        offset += labelLen;
    }
    return sanitizePrintable(parts.join(QLatin1Char('.')));
}

static MdnsInfo parseReversePtrResponse(const QByteArray &response, const QString &expectedPtr, bool stripLocalSuffix)
{
    MdnsInfo info;
    if (response.size() < 12)
        return info;

    const unsigned char *buf = reinterpret_cast<const unsigned char *>(response.constData());
    const int len = response.size();

    // Must be a response (QR bit set)
    if ((buf[2] & 0x80) == 0)
        return info;

    const quint16 qdcount = (static_cast<quint16>(buf[4]) << 8) | buf[5];
    const quint16 ancount = (static_cast<quint16>(buf[6]) << 8) | buf[7];
    const quint16 nscount = (static_cast<quint16>(buf[8]) << 8) | buf[9];
    const quint16 arcount = (static_cast<quint16>(buf[10]) << 8) | buf[11];
    if (ancount == 0 && arcount == 0)
        return info;

    // Skip questions
    int offset = 12;
    for (int i = 0; i < qdcount && offset < len; ++i) {
        parseDnsName(buf, len, offset);
        offset += 4; // Skip QTYPE and QCLASS
    }

    const int totalRecords = qMin<int>(ancount + nscount + arcount, 64);
    for (int i = 0; i < totalRecords && offset < len; ++i) {
        const QString rrName = parseDnsName(buf, len, offset);
        if (offset + 10 > len)
            break;
        const quint16 type = (static_cast<quint16>(buf[offset]) << 8) | buf[offset + 1];
        offset += 8; // Skip type, class, ttl
        const quint16 rdlen = (static_cast<quint16>(buf[offset]) << 8) | buf[offset + 1];
        offset += 2;

        if (offset + rdlen > len)
            break;

        if (type == 0x000C && rrName.compare(expectedPtr, Qt::CaseInsensitive) == 0) { // PTR record for target IP
            int ptrOffset = offset;
            QString targetName = parseDnsName(buf, offset + rdlen, ptrOffset);
            if (stripLocalSuffix) {
                if (targetName.endsWith(QLatin1String(".local."), Qt::CaseInsensitive))
                    targetName.chop(7);
                else if (targetName.endsWith(QLatin1String(".local"), Qt::CaseInsensitive))
                    targetName.chop(6);
            }
            if (targetName.endsWith(QLatin1Char('.')))
                targetName.chop(1);

            if (!targetName.isEmpty()) {
                info.hostName = targetName;
                info.success = true;
                return info;
            }
        }
        offset += rdlen;
    }

    return info;
}

static MdnsInfo queryReversePtrUdp(quint32 ip,
                                    quint16 port,
                                    const QHostAddress &multicastGroup,
                                    int timeoutMs,
                                    bool isLocalSubnet,
                                    bool allowZeroTxId,
                                    bool stripLocalSuffix)
{
    MdnsInfo info;
    QUdpSocket socket;
    if (!socket.bind(QHostAddress::AnyIPv4, 0))
        return info;

    const quint16 txId = static_cast<quint16>(QRandomGenerator::global()->bounded(1, 0x10000));
    const unsigned char txHi = static_cast<unsigned char>((txId >> 8) & 0xFF);
    const unsigned char txLo = static_cast<unsigned char>(txId & 0xFF);

    const QByteArray unicastPacket = buildReversePtrPacket(ip, txId, 0x0001);
    const QByteArray multicastPacket = (isLocalSubnet && !multicastGroup.isNull())
        ? buildReversePtrPacket(ip, txId, allowZeroTxId ? 0x8001 : 0x0001)
        : QByteArray();

    if (isLocalSubnet && !multicastGroup.isNull()) {
        const QNetworkInterface iface = NetworkInfo::interfaceForSubnet(ip);
        if (iface.isValid())
            socket.setMulticastInterface(iface);
    }

    const QHostAddress target(ip);
    const QString expectedPtr = expectedReversePtrName(ip);
    const int attempts = 2;
    const int perTryMs = qMax(120, timeoutMs / attempts);

    for (int attempt = 0; attempt < attempts; ++attempt) {
        socket.writeDatagram(unicastPacket, target, port);
        if (!multicastPacket.isEmpty())
            socket.writeDatagram(multicastPacket, multicastGroup, port);

        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < perTryMs) {
            const int remaining = perTryMs - static_cast<int>(timer.elapsed());
            if (remaining <= 0 || !socket.waitForReadyRead(remaining))
                break;

            int drained = 0;
            while (socket.hasPendingDatagrams() && drained < 64 && timer.elapsed() < perTryMs) {
                ++drained;
                const qint64 pendingSize = socket.pendingDatagramSize();
                if (pendingSize < 0)
                    break;
                if (pendingSize == 0) {
                    socket.readDatagram(nullptr, 0);
                    continue;
                }
                if (pendingSize > 8192) {
                    char discard[512];
                    socket.readDatagram(discard, sizeof(discard));
                    continue;
                }
                QByteArray candidate(static_cast<int>(pendingSize), 0);
                QHostAddress sender;
                const qint64 readLen = socket.readDatagram(candidate.data(), candidate.size(), &sender);
                if (readLen <= 0)
                    continue;
                candidate.resize(static_cast<int>(readLen));
                if (sender.toIPv4Address() != ip || candidate.size() < 12)
                    continue;

                const unsigned char rxHi = static_cast<unsigned char>(candidate[0]);
                const unsigned char rxLo = static_cast<unsigned char>(candidate[1]);
                const bool txMatch = (rxHi == txHi && rxLo == txLo);
                const bool txZero = allowZeroTxId && (rxHi == 0x00 && rxLo == 0x00);
                if (!txMatch && !txZero)
                    continue;

                const MdnsInfo parsed = parseReversePtrResponse(candidate, expectedPtr, stripLocalSuffix);
                if (parsed.success)
                    return parsed;
            }
        }
    }

    return info;
}

MdnsInfo Mdns::query(quint32 ip, int timeoutMs, bool isLocalSubnet)
{
    return queryReversePtrUdp(ip,
                              5353,
                              QHostAddress(QStringLiteral("224.0.0.251")),
                              timeoutMs,
                              isLocalSubnet,
                              true,
                              true);
}

MdnsInfo Mdns::queryLlmnr(quint32 ip, int timeoutMs, bool isLocalSubnet)
{
    return queryReversePtrUdp(ip,
                              5355,
                              QHostAddress(QStringLiteral("224.0.0.252")),
                              timeoutMs,
                              isLocalSubnet,
                              false,
                              false);
}

static QString querySnmpOctetStringOid(quint32 ip, unsigned char oidLastByte, int timeoutMs, int maxLen)
{
    QUdpSocket socket;
    if (!socket.bind(QHostAddress::AnyIPv4, 0))
        return QString();

    const quint32 reqId = QRandomGenerator::global()->bounded(0x01000000, 0x7FFFFFFF);
    const unsigned char r0 = static_cast<unsigned char>((reqId >> 24) & 0x7F);
    const unsigned char r1 = static_cast<unsigned char>((reqId >> 16) & 0xFF);
    const unsigned char r2 = static_cast<unsigned char>((reqId >> 8) & 0xFF);
    const unsigned char r3 = static_cast<unsigned char>(reqId & 0xFF);

    // SNMPv2c GetRequest (community: "public", OID: 1.3.6.1.2.1.1.<oidLastByte>.0)
    const unsigned char packetBytes[43] = {
        0x30, 0x29,
        0x02, 0x01, 0x01,                               // version: v2c (1)
        0x04, 0x06, 'p', 'u', 'b', 'l', 'i', 'c',       // community: "public"
        0xA0, 0x1C,                                     // GetRequest-PDU
        0x02, 0x04, r0, r1, r2, r3,                     // request-id
        0x02, 0x01, 0x00,                               // error-status: 0
        0x02, 0x01, 0x00,                               // error-index: 0
        0x30, 0x0E,                                     // variable-bindings
        0x30, 0x0C,
        0x06, 0x08, 0x2B, 0x06, 0x01, 0x02, 0x01, 0x01, oidLastByte, 0x00,
        0x05, 0x00                                      // NULL
    };

    const QHostAddress target(ip);
    if (socket.writeDatagram(reinterpret_cast<const char *>(packetBytes), sizeof(packetBytes), target, 161) <= 0)
        return QString();

    const char oidBytes[10] = {0x06, 0x08, 0x2B, 0x06, 0x01, 0x02, 0x01, 0x01, static_cast<char>(oidLastByte), 0x00};
    const QByteArray targetOid(oidBytes, 10);
    QByteArray reqIdSeq;
    reqIdSeq.append(char(0x02));
    reqIdSeq.append(char(0x04));
    reqIdSeq.append(static_cast<char>(r0));
    reqIdSeq.append(static_cast<char>(r1));
    reqIdSeq.append(static_cast<char>(r2));
    reqIdSeq.append(static_cast<char>(r3));

    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        const int remaining = timeoutMs - static_cast<int>(timer.elapsed());
        if (remaining <= 0 || !socket.waitForReadyRead(remaining))
            break;

        int drained = 0;
        while (socket.hasPendingDatagrams() && drained < 64 && timer.elapsed() < timeoutMs) {
            ++drained;
            const qint64 pendingSize = socket.pendingDatagramSize();
            if (pendingSize < 0)
                break;
            if (pendingSize == 0) {
                socket.readDatagram(nullptr, 0);
                continue;
            }
            if (pendingSize > 4096) {
                char discard[512];
                socket.readDatagram(discard, sizeof(discard));
                continue;
            }
            QByteArray candidate(static_cast<int>(pendingSize), 0);
            QHostAddress sender;
            const qint64 readLen = socket.readDatagram(candidate.data(), candidate.size(), &sender);
            if (readLen <= 0)
                continue;
            candidate.resize(static_cast<int>(readLen));
            if (sender.toIPv4Address() != ip || !candidate.contains(reqIdSeq))
                continue;

            const int oidPos = candidate.indexOf(targetOid);
            if (oidPos < 0)
                continue;

            int valPos = oidPos + targetOid.size();
            if (valPos + 2 > candidate.size())
                continue;

            const unsigned char tag = static_cast<unsigned char>(candidate[valPos++]);
            if (tag != 0x04) // OCTET STRING
                continue;

            int valLen = static_cast<unsigned char>(candidate[valPos++]);
            if (valLen & 0x80) {
                const int lenBytes = valLen & 0x7F;
                if (lenBytes == 0 || lenBytes > 2 || valPos + lenBytes > candidate.size())
                    continue;
                valLen = 0;
                for (int b = 0; b < lenBytes; ++b)
                    valLen = (valLen << 8) | static_cast<unsigned char>(candidate[valPos++]);
            }
            if (valLen <= 0 || valPos + valLen > candidate.size())
                continue;

            const QString val = sanitizeNetworkText(QString::fromUtf8(candidate.constData() + valPos, valLen), maxLen);
            if (!val.isEmpty())
                return val;
        }
    }

    return QString();
}

QString Mdns::querySnmpSysName(quint32 ip, int timeoutMs)
{
    const QString sysName = querySnmpOctetStringOid(ip, 0x05, timeoutMs, 253);
    return (!sysName.isEmpty() && sysName != ipToString(ip)) ? sysName : QString();
}

QString Mdns::querySnmpSysDescr(quint32 ip, int timeoutMs)
{
    return querySnmpOctetStringOid(ip, 0x01, timeoutMs, 120);
}

static QByteArray buildAaaaQueryPacket(const QString &fqdn, quint16 txId, quint16 qclass)
{
    QByteArray packet;
    packet.append(static_cast<char>((txId >> 8) & 0xFF));
    packet.append(static_cast<char>(txId & 0xFF));
    packet.append(char(0x00)); packet.append(char(0x00)); // Standard query
    packet.append(char(0x00)); packet.append(char(0x01)); // QDCOUNT = 1
    packet.append(char(0x00)); packet.append(char(0x00)); // ANCOUNT = 0
    packet.append(char(0x00)); packet.append(char(0x00)); // NSCOUNT = 0
    packet.append(char(0x00)); packet.append(char(0x00)); // ARCOUNT = 0

    const QStringList labels = fqdn.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    if (labels.isEmpty())
        return QByteArray();

    for (const QString &label : labels) {
        if (label.toUtf8().size() > 63)
            return QByteArray();
        appendLabel(packet, label);
    }
    packet.append(char(0x00));

    // QTYPE = AAAA (28 = 0x001C)
    packet.append(char(0x00)); packet.append(char(0x1C));
    // QCLASS = IN (0x0001) or QU (0x8001)
    packet.append(static_cast<char>((qclass >> 8) & 0xFF));
    packet.append(static_cast<char>(qclass & 0xFF));
    return packet;
}

static QStringList parseAaaaResponse(const QByteArray &response, const QString &expectedFqdn)
{
    QStringList results;
    if (response.size() < 12)
        return results;

    const unsigned char *buf = reinterpret_cast<const unsigned char *>(response.constData());
    const int len = response.size();

    // Must be a response (QR bit set)
    if ((buf[2] & 0x80) == 0)
        return results;

    const quint16 qdcount = (static_cast<quint16>(buf[4]) << 8) | buf[5];
    const quint16 ancount = (static_cast<quint16>(buf[6]) << 8) | buf[7];
    const quint16 nscount = (static_cast<quint16>(buf[8]) << 8) | buf[9];
    const quint16 arcount = (static_cast<quint16>(buf[10]) << 8) | buf[11];
    if (ancount == 0 && arcount == 0)
        return results;

    int offset = 12;
    for (int i = 0; i < qdcount && offset < len; ++i) {
        parseDnsName(buf, len, offset);
        if (offset + 4 > len)
            return results;
        offset += 4;
    }

    const int totalRecords = qMin<int>(ancount + nscount + arcount, 64);
    for (int i = 0; i < totalRecords && offset < len; ++i) {
        const QString rrName = parseDnsName(buf, len, offset);
        if (offset + 10 > len)
            break;
        const quint16 type = (static_cast<quint16>(buf[offset]) << 8) | buf[offset + 1];
        offset += 8; // type, class, ttl
        const quint16 rdlen = (static_cast<quint16>(buf[offset]) << 8) | buf[offset + 1];
        offset += 2;
        if (offset + rdlen > len)
            break;

        if (type == 0x001C && rdlen == 16 &&
            rrName.compare(expectedFqdn, Qt::CaseInsensitive) == 0) {
            Q_IPV6ADDR bytes;
            for (int b = 0; b < 16; ++b)
                bytes[b] = static_cast<quint8>(buf[offset + b]);
            const QString addrStr = QHostAddress(bytes).toString();
            if (!addrStr.isEmpty() && !results.contains(addrStr, Qt::CaseInsensitive))
                results.append(addrStr);
        }
        offset += rdlen;
    }

    return results;
}

QStringList Mdns::resolveIpv6(const QString &mdnsName, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    if (cancelFlag && cancelFlag->load())
        return {};

    QString fqdn = mdnsName.trimmed();
    while (fqdn.endsWith(QLatin1Char('.')))
        fqdn.chop(1);
    if (fqdn.isEmpty())
        return {};
    if (!fqdn.endsWith(QLatin1String(".local"), Qt::CaseInsensitive))
        fqdn.append(QStringLiteral(".local"));

    QUdpSocket socket;
    if (!socket.bind(QHostAddress::AnyIPv4, 0))
        return {};

    const quint16 txId = static_cast<quint16>(QRandomGenerator::global()->bounded(1, 0x10000));
    const unsigned char txHi = static_cast<unsigned char>((txId >> 8) & 0xFF);
    const unsigned char txLo = static_cast<unsigned char>(txId & 0xFF);

    const QByteArray packet = buildAaaaQueryPacket(fqdn, txId, 0x8001);
    if (packet.isEmpty())
        return {};

    const QHostAddress group(QStringLiteral("224.0.0.251"));
    socket.writeDatagram(packet, group, 5353);

    QStringList collected;
    QElapsedTimer timer;
    timer.start();
    const int budgetMs = qMax(100, timeoutMs);

    while (timer.elapsed() < budgetMs) {
        if (cancelFlag && cancelFlag->load())
            break;
        const int remaining = qMin(80, budgetMs - static_cast<int>(timer.elapsed()));
        if (remaining <= 0 || !socket.waitForReadyRead(remaining))
            continue;

        int drained = 0;
        while (socket.hasPendingDatagrams() && drained < 64 && timer.elapsed() < budgetMs) {
            ++drained;
            const qint64 pendingSize = socket.pendingDatagramSize();
            if (pendingSize < 0)
                break;
            if (pendingSize == 0) {
                socket.readDatagram(nullptr, 0);
                continue;
            }
            if (pendingSize > 8192) {
                char discard[512];
                socket.readDatagram(discard, sizeof(discard));
                continue;
            }
            QByteArray candidate(static_cast<int>(pendingSize), 0);
            const qint64 readLen = socket.readDatagram(candidate.data(), candidate.size());
            if (readLen < 12)
                continue;
            candidate.resize(static_cast<int>(readLen));

            const unsigned char rxHi = static_cast<unsigned char>(candidate[0]);
            const unsigned char rxLo = static_cast<unsigned char>(candidate[1]);
            if (!((rxHi == txHi && rxLo == txLo) || (rxHi == 0x00 && rxLo == 0x00)))
                continue;

            const QStringList parsed = parseAaaaResponse(candidate, fqdn);
            for (const QString &addr : parsed) {
                if (!collected.contains(addr, Qt::CaseInsensitive))
                    collected.append(addr);
            }
            if (!collected.isEmpty())
                return collected;
        }
    }

    return collected;
}
