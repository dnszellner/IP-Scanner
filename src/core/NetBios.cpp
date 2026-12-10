// SPDX-License-Identifier: GPL-3.0-or-later
#include "NetBios.h"
#include "ArpResolver.h"
#include "HostInfo.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUdpSocket>

NetBiosInfo NetBios::query(quint32 ip, int timeoutMs)
{
    NetBiosInfo info;

    QUdpSocket socket;
    if (!socket.bind(QHostAddress::AnyIPv4, 0))
        return info;

    // Construct standard NBSTAT wildcard query packet (50 bytes)
    QByteArray packet;
    packet.resize(50);
    unsigned char *p = reinterpret_cast<unsigned char *>(packet.data());

    // Randomized 16-bit Transaction ID to prevent blind UDP response spoofing
    const quint16 txId = static_cast<quint16>(QRandomGenerator::global()->bounded(1, 0x10000));
    const unsigned char txHi = static_cast<unsigned char>((txId >> 8) & 0xFF);
    const unsigned char txLo = static_cast<unsigned char>(txId & 0xFF);
    p[0] = txHi; p[1] = txLo;
    // Flags: standard query
    p[2] = 0x00; p[3] = 0x00;
    // Questions: 1
    p[4] = 0x00; p[5] = 0x01;
    // Answer RRs: 0
    p[6] = 0x00; p[7] = 0x00;
    // Authority RRs: 0
    p[8] = 0x00; p[9] = 0x00;
    // Additional RRs: 0
    p[10] = 0x00; p[11] = 0x00;
    // Name length: 32 bytes
    p[12] = 0x20;
    // Encoded wildcard name "*<space x 15>"
    p[13] = 0x43; p[14] = 0x4B; // '*'
    for (int i = 0; i < 15; ++i) {
        p[15 + (i * 2)] = 0x43;     // ' ' high nibble
        p[15 + (i * 2) + 1] = 0x41; // ' ' low nibble
    }
    // Null terminator
    p[45] = 0x00;
    // Type: NBSTAT (0x0021)
    p[46] = 0x00; p[47] = 0x21;
    // Class: IN (0x0001)
    p[48] = 0x00; p[49] = 0x01;

    const QHostAddress target(ip);
    const int attempts = 2;
    const int perTryMs = qMax(150, timeoutMs / attempts);
    QByteArray response;

    for (int attempt = 0; attempt < attempts && response.isEmpty(); ++attempt) {
        if (socket.writeDatagram(packet, target, 137) <= 0)
            return info;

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
                if (sender.toIPv4Address() == ip && candidate.size() >= 2 &&
                    static_cast<unsigned char>(candidate[0]) == txHi &&
                    static_cast<unsigned char>(candidate[1]) == txLo) {
                    response = candidate;
                    break;
                }
            }
            if (!response.isEmpty())
                break;
        }
    }

    if (response.size() < 56)
        return info;

    const unsigned char *res = reinterpret_cast<const unsigned char *>(response.constData());
    const int len = response.size();

    // Skip any echoed question records before searching for the NBSTAT (0x0021 IN) answer
    const quint16 qdcount = (static_cast<quint16>(res[4]) << 8) | res[5];
    int searchStart = 12;
    for (quint16 q = 0; q < qdcount && searchStart < len; ++q) {
        while (searchStart < len) {
            const unsigned char labelLen = res[searchStart];
            if (labelLen == 0) {
                ++searchStart;
                break;
            }
            if ((labelLen & 0xC0) == 0xC0) {
                searchStart += 2;
                break;
            }
            searchStart += 1 + labelLen;
        }
        searchStart += 4; // QTYPE (2) + QCLASS (2)
    }

    int offset = -1;
    for (int i = qMax(12, searchStart); i < len - 10; ++i) {
        if (res[i] == 0x00 && res[i + 1] == 0x21 && res[i + 2] == 0x00 && res[i + 3] == 0x01) {
            // Found NBSTAT IN answer, skip type (2), class (2), TTL (4), rdlength (2)
            offset = i + 10;
            break;
        }
    }

    if (offset < 0 || offset >= len)
        return info;

    const int numNames = static_cast<int>(res[offset]);
    offset += 1;

    if (offset + (numNames * 18) > len)
        return info;

    auto sanitizeNetBiosField = [](const unsigned char *ptr, int fieldLen) -> QString {
        QString out;
        out.reserve(fieldLen);
        for (int idx = 0; idx < fieldLen; ++idx) {
            const unsigned char c = ptr[idx];
            if (c >= 0x20 && c < 0x7F)
                out.append(QLatin1Char(static_cast<char>(c)));
        }
        return out.trimmed();
    };

    for (int i = 0; i < numNames; ++i) {
        const int recordStart = offset + (i * 18);
        const QString name = sanitizeNetBiosField(res + recordStart, 15);
        const unsigned char nameType = res[recordStart + 15];
        const quint16 flags = (static_cast<quint16>(res[recordStart + 16]) << 8) | res[recordStart + 17];
        const bool isGroup = (flags & 0x8000) != 0;

        if (nameType == 0x00) {
            if (isGroup) {
                if (info.workgroup.isEmpty())
                    info.workgroup = name;
            } else {
                if (info.computerName.isEmpty())
                    info.computerName = name;
            }
        } else if (nameType == 0x20 && !isGroup) {
            if (info.computerName.isEmpty())
                info.computerName = name;
        } else if (nameType == 0x03 && !isGroup) {
            // Username
            if (info.userName.isEmpty() && name != info.computerName)
                info.userName = name;
        }
    }

    // After the names table: Statistics / Unit ID (MAC address, 6 bytes)
    const int macOffset = offset + (numNames * 18);
    if (macOffset + 6 <= len) {
        const QString mac = ArpResolver::formatMac(res + macOffset, 6);
        if (mac != QLatin1String("00:00:00:00:00:00"))
            info.macAddress = mac;
    }

    info.success = (!info.computerName.isEmpty() || !info.workgroup.isEmpty() || !info.userName.isEmpty());
    return info;
}

static QByteArray readNetBiosSmbFrame(QTcpSocket &socket, int timeoutMs)
{
    QByteArray buf;
    QElapsedTimer timer;
    timer.start();
    int expectedLen = -1;

    while (timer.elapsed() < timeoutMs) {
        if (socket.bytesAvailable() == 0) {
            const int rem = timeoutMs - static_cast<int>(timer.elapsed());
            if (rem <= 0 || !socket.waitForReadyRead(rem))
                break;
        }
        const qint64 maxRead = 65536 - buf.size();
        if (maxRead <= 0)
            break;
        buf.append(socket.read(maxRead));
        if (expectedLen < 0 && buf.size() >= 4) {
            const auto *u = reinterpret_cast<const unsigned char *>(buf.constData());
            expectedLen = 4 + ((static_cast<int>(u[1]) << 16) | (static_cast<int>(u[2]) << 8) | static_cast<int>(u[3]));
            if (expectedLen > 65536)
                break;
        }
        if (expectedLen > 0 && buf.size() >= expectedLen)
            break;
        if (buf.size() >= 65536)
            break;
    }
    return buf;
}

NetBiosInfo NetBios::querySmbNtlm(quint32 ip, int timeoutMs)
{
    NetBiosInfo info;

    QTcpSocket socket;
    socket.connectToHost(QHostAddress(ip), 445);
    if (!socket.waitForConnected(timeoutMs))
        return info;

    // SMB2 Negotiate request (dialect 0x0202)
    static const unsigned char negReq[106] = {
        0x00, 0x00, 0x00, 0x66,
        0xFE, 'S', 'M', 'B', 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0xFF, 0xFE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        36, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0x02, 0x02
    };
    socket.write(reinterpret_cast<const char *>(negReq), sizeof(negReq));
    socket.flush();

    const QByteArray negResp = readNetBiosSmbFrame(socket, timeoutMs);
    if (negResp.size() < 68 || negResp.mid(4, 4) != QByteArrayLiteral("\xFE" "SMB")) {
        socket.abort();
        return info;
    }

    // SMB2 SessionSetup request with SPNEGO + NTLMSSP_NEGOTIATE
    static const unsigned char sessReq[158] = {
        0x00, 0x00, 0x00, 0x9A,
        0xFE, 'S', 'M', 'B', 64, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
        0xFF, 0xFE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        25, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 88, 0, 66, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0x60, 0x40, 0x06, 0x06, 0x2B, 0x06, 0x01, 0x05, 0x05, 0x02,
        0xA0, 0x36, 0x30, 0x34, 0xA0, 0x0E, 0x30, 0x0C, 0x06, 0x0A,
        0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x02, 0x0A,
        0xA2, 0x22, 0x04, 0x20,
        'N', 'T', 'L', 'M', 'S', 'S', 'P', 0,
        1, 0, 0, 0,
        0x07, 0x82, 0x08, 0xA0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0
    };
    socket.write(reinterpret_cast<const char *>(sessReq), sizeof(sessReq));
    socket.flush();

    const QByteArray sessResp = readNetBiosSmbFrame(socket, timeoutMs);
    socket.abort();

    static const QByteArray ntlmChallengeSig("NTLMSSP\0\x02\x00\x00\x00", 12);
    const int pos = sessResp.indexOf(ntlmChallengeSig);
    if (pos < 0 || pos + 48 > sessResp.size())
        return info;

    const unsigned char *b = reinterpret_cast<const unsigned char *>(sessResp.constData() + pos);
    const quint32 rem = static_cast<quint32>(sessResp.size() - pos);
    const quint16 tiLen = static_cast<quint16>(b[40] | (b[41] << 8));
    const quint32 tiOff = static_cast<quint32>(b[44])
                        | (static_cast<quint32>(b[45]) << 8)
                        | (static_cast<quint32>(b[46]) << 16)
                        | (static_cast<quint32>(b[47]) << 24);

    if (tiLen == 0 || tiOff < 48 || tiOff > rem || tiLen > rem - tiOff)
        return info;

    auto decodeUtf16Le = [](const unsigned char *ptr, quint16 byteLen) -> QString {
        const int chars = byteLen / 2;
        QString out;
        out.reserve(chars);
        for (int i = 0; i < chars; ++i) {
            const ushort codeUnit = static_cast<ushort>(ptr[i * 2] | (ptr[i * 2 + 1] << 8));
            out.append(QChar(codeUnit));
        }
        return sanitizeNetworkText(out, 253);
    };

    QString nbComputerName;
    QString dnsComputerName;
    quint32 cursor = tiOff;
    const quint32 tiEnd = tiOff + tiLen;
    while (cursor + 4 <= tiEnd) {
        const quint16 avId = static_cast<quint16>(b[cursor] | (b[cursor + 1] << 8));
        const quint16 avLen = static_cast<quint16>(b[cursor + 2] | (b[cursor + 3] << 8));
        cursor += 4;
        if (avId == 0 || avLen > tiEnd - cursor)
            break;

        if (avId == 1 && nbComputerName.isEmpty()) {
            nbComputerName = decodeUtf16Le(b + cursor, avLen);
        } else if (avId == 2 && info.workgroup.isEmpty()) {
            info.workgroup = decodeUtf16Le(b + cursor, avLen);
        } else if (avId == 3 && dnsComputerName.isEmpty()) {
            dnsComputerName = decodeUtf16Le(b + cursor, avLen);
        }
        cursor += avLen;
    }

    info.computerName = !nbComputerName.isEmpty() ? nbComputerName : dnsComputerName;
    info.success = !info.computerName.isEmpty() || !info.workgroup.isEmpty();
    return info;
}
