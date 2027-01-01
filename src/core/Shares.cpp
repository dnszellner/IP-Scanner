// SPDX-License-Identifier: GPL-3.0-or-later
#include "Shares.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QHostAddress>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QTcpSocket>
#include <QUdpSocket>

#ifdef Q_OS_WIN
#include <windows.h>
#include <lm.h>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#endif

QVector<ShareInfo> Shares::enumerateShares(quint32 ip,
                                          const QString &hostName,
                                          int timeoutMs,
                                          const std::atomic_bool *cancelFlag)
{
    Q_UNUSED(hostName);
    QVector<ShareInfo> shares;
    if (cancelFlag && cancelFlag->load())
        return shares;

    const QString targetStr = ipToString(ip);
    const int clampedTimeoutMs = qMax(250, timeoutMs);

#ifdef Q_OS_WIN
    struct EnumState {
        std::mutex mtx;
        std::condition_variable cv;
        bool done = false;
        QVector<ShareInfo> shares;
    };

    auto state = std::make_shared<EnumState>();
    const std::wstring wTarget = QStringLiteral("\\\\%1").arg(targetStr).toStdWString();

    std::thread([state, wTarget]() {
        PSHARE_INFO_1 pBuf = nullptr;
        DWORD entriesRead = 0;
        DWORD totalEntries = 0;
        DWORD resumeHandle = 0;

        const NET_API_STATUS res = NetShareEnum(
            const_cast<LPWSTR>(wTarget.c_str()),
            1,
            reinterpret_cast<LPBYTE *>(&pBuf),
            MAX_PREFERRED_LENGTH,
            &entriesRead,
            &totalEntries,
            &resumeHandle
        );

        QVector<ShareInfo> localShares;
        if ((res == NERR_Success || res == ERROR_MORE_DATA) && pBuf) {
            const DWORD maxEntries = qMin<DWORD>(entriesRead, 128);
            for (DWORD i = 0; i < maxEntries; ++i) {
                ShareInfo si;
                si.name = sanitizeNetworkText(QString::fromWCharArray(pBuf[i].shi1_netname), 80);
                si.remark = sanitizeNetworkText(QString::fromWCharArray(pBuf[i].shi1_remark), 256);
                const DWORD type = pBuf[i].shi1_type & ~STYPE_SPECIAL;
                si.printer = (type == STYPE_PRINTQ);
                si.protocol = QStringLiteral("SMB");

                // Exclude IPC$ and empty names
                if (!si.name.isEmpty() && si.name != QLatin1String("IPC$")) {
                    localShares.append(si);
                }
            }
        }
        if (pBuf) {
            NetApiBufferFree(pBuf);
            pBuf = nullptr;
        }

        {
            std::lock_guard<std::mutex> lock(state->mtx);
            state->shares = std::move(localShares);
            state->done = true;
        }
        state->cv.notify_one();
    }).detach();

    QElapsedTimer timer;
    timer.start();
    std::unique_lock<std::mutex> lock(state->mtx);
    while (!state->done) {
        if (cancelFlag && cancelFlag->load())
            return shares;
        const int remaining = clampedTimeoutMs - static_cast<int>(timer.elapsed());
        if (remaining <= 0)
            return shares;
        state->cv.wait_for(lock, std::chrono::milliseconds(qMin(50, remaining)));
    }
    return state->shares;
#else
    // Linux: smbclient -L //ip -N -g (sanitized for AppImage; via flatpak-spawn --host inside Flatpak)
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

    QProcess smb;
    smb.setProcessEnvironment(env);
    const QStringList smbArgs = {
        QStringLiteral("-L"), QStringLiteral("//%1").arg(targetStr),
        QStringLiteral("-N"),
        QStringLiteral("-g")
    };
    if (QFileInfo::exists(QStringLiteral("/.flatpak-info"))) {
        QString spawner = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
        if (spawner.isEmpty() && QFileInfo::exists(QStringLiteral("/usr/bin/flatpak-spawn")))
            spawner = QStringLiteral("/usr/bin/flatpak-spawn");
        if (spawner.isEmpty())
            spawner = QStringLiteral("flatpak-spawn");
        QStringList spawnArgs = {QStringLiteral("--host"), QStringLiteral("smbclient")};
        spawnArgs.append(smbArgs);
        smb.start(spawner, spawnArgs);
    } else {
        smb.start(QStringLiteral("smbclient"), smbArgs);
    }

    QElapsedTimer timer;
    timer.start();
    bool finished = false;
    while (true) {
        if (cancelFlag && cancelFlag->load())
            break;
        const int remaining = clampedTimeoutMs - static_cast<int>(timer.elapsed());
        if (remaining <= 0)
            break;
        if (smb.waitForFinished(qMin(100, remaining))) {
            finished = true;
            break;
        }
        if (smb.state() == QProcess::NotRunning) {
            finished = true;
            break;
        }
    }

    if (finished && !(cancelFlag && cancelFlag->load())) {
        const QString out = QString::fromUtf8(smb.read(65536));
        const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QStringList parts = line.split(QLatin1Char('|'));
            if (parts.size() >= 3) {
                const QString kind = parts[0].trimmed();
                const QString name = sanitizeNetworkText(parts[1], 80);
                const QString comment = sanitizeNetworkText(parts[2], 256);

                if (kind == QLatin1String("Disk") || kind == QLatin1String("Printer")) {
                    if (!name.isEmpty() && name != QLatin1String("IPC$") && shares.size() < 128) {
                        ShareInfo si;
                        si.name = name;
                        si.remark = comment;
                        si.printer = (kind == QLatin1String("Printer"));
                        si.protocol = QStringLiteral("SMB");
                        shares.append(si);
                    }
                }
            }
        }
    } else if (smb.state() != QProcess::NotRunning) {
        smb.kill();
        smb.waitForFinished(500);
    }

    return shares;
#endif
}

namespace {

constexpr quint32 kRpcProgPortmap = 100000;
constexpr quint32 kRpcProgMount = 100005;
constexpr quint32 kRpcProcGetPort = 3;
constexpr quint32 kRpcProcExport = 5;
constexpr quint32 kRpcProtoTcp = 6;
constexpr quint32 kRpcProtoUdp = 17;
constexpr int kMaxRpcPayloadBytes = 262144;
constexpr int kMaxFtpListingBytes = 65536;

void appendXdrU32(QByteArray &buf, quint32 val)
{
    buf.append(static_cast<char>((val >> 24) & 0xFF));
    buf.append(static_cast<char>((val >> 16) & 0xFF));
    buf.append(static_cast<char>((val >> 8) & 0xFF));
    buf.append(static_cast<char>(val & 0xFF));
}

bool readXdrU32(const QByteArray &buf, int &offset, quint32 &out)
{
    if (offset < 0 || offset + 4 > buf.size())
        return false;
    const auto *p = reinterpret_cast<const unsigned char *>(buf.constData() + offset);
    out = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
    offset += 4;
    return true;
}

bool readXdrString(const QByteArray &buf, int &offset, QString &out, quint32 maxLen = 4096)
{
    quint32 len = 0;
    if (!readXdrU32(buf, offset, len))
        return false;
    if (len > maxLen)
        return false;
    const quint32 padded = (len + 3u) & ~3u;
    if (offset < 0 || padded > static_cast<quint32>(buf.size() - offset))
        return false;
    out = QString::fromUtf8(buf.constData() + offset, static_cast<int>(len));
    offset += static_cast<int>(padded);
    return true;
}

bool parseAcceptedRpcReplyHeader(const QByteArray &buf, int &offset, quint32 expectedXid, bool checkXid)
{
    offset = 0;
    quint32 xid = 0, msgType = 0, replyStat = 0, verfFlavor = 0, verfLen = 0, acceptStat = 0;
    if (!readXdrU32(buf, offset, xid) ||
        !readXdrU32(buf, offset, msgType) ||
        !readXdrU32(buf, offset, replyStat) ||
        !readXdrU32(buf, offset, verfFlavor) ||
        !readXdrU32(buf, offset, verfLen)) {
        return false;
    }
    if (checkXid && xid != expectedXid)
        return false;
    if (msgType != 1 || replyStat != 0) // REPLY & MSG_ACCEPTED
        return false;
    if (verfLen > 400)
        return false;
    const quint32 verfPadded = (verfLen + 3u) & ~3u;
    if (verfPadded > static_cast<quint32>(buf.size() - offset))
        return false;
    offset += static_cast<int>(verfPadded);
    if (!readXdrU32(buf, offset, acceptStat) || acceptStat != 0) // SUCCESS
        return false;
    return true;
}

QByteArray buildRpcCallPacket(quint32 xid, quint32 prog, quint32 vers, quint32 proc, const QByteArray &args = {})
{
    QByteArray pkt;
    pkt.reserve(40 + args.size());
    appendXdrU32(pkt, xid);
    appendXdrU32(pkt, 0);    // CALL
    appendXdrU32(pkt, 2);    // RPC version 2
    appendXdrU32(pkt, prog);
    appendXdrU32(pkt, vers);
    appendXdrU32(pkt, proc);
    appendXdrU32(pkt, 0);    // cred: AUTH_NONE
    appendXdrU32(pkt, 0);    // cred len: 0
    appendXdrU32(pkt, 0);    // verf: AUTH_NONE
    appendXdrU32(pkt, 0);    // verf len: 0
    pkt.append(args);
    return pkt;
}

QByteArray rpcCallUdp(quint32 ip, quint16 port, const QByteArray &callPkt, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    if (port == 0 || (cancelFlag && cancelFlag->load()))
        return {};
    QUdpSocket sock;
    if (!sock.bind(QHostAddress::AnyIPv4, 0))
        return {};
    const QHostAddress target(ip);
    if (sock.writeDatagram(callPkt, target, port) <= 0)
        return {};

    QElapsedTimer timer;
    timer.start();
    const int budget = qMax(120, timeoutMs);
    while (timer.elapsed() < budget) {
        if (cancelFlag && cancelFlag->load())
            return {};
        const int rem = qMin(80, budget - static_cast<int>(timer.elapsed()));
        if (rem <= 0 || !sock.waitForReadyRead(rem))
            continue;
        while (sock.hasPendingDatagrams()) {
            const qint64 sz = sock.pendingDatagramSize();
            if (sz <= 0 || sz > kMaxRpcPayloadBytes) {
                char discard[256];
                sock.readDatagram(discard, sizeof(discard));
                continue;
            }
            QByteArray reply(static_cast<int>(sz), 0);
            QHostAddress sender;
            const qint64 got = sock.readDatagram(reply.data(), reply.size(), &sender);
            if (got >= 24 && sender.toIPv4Address() == ip) {
                reply.resize(static_cast<int>(got));
                return reply;
            }
        }
    }
    return {};
}

QByteArray rpcCallTcp(quint32 ip, quint16 port, const QByteArray &callPkt, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    if (port == 0 || (cancelFlag && cancelFlag->load()))
        return {};
    QElapsedTimer timer;
    timer.start();
    const int budget = qMax(150, timeoutMs);

    QTcpSocket sock;
    sock.connectToHost(QHostAddress(ip), port);
    if (!sock.waitForConnected(qMin(400, budget)))
        return {};
    if (cancelFlag && cancelFlag->load())
        return {};

    QByteArray framed;
    framed.reserve(4 + callPkt.size());
    appendXdrU32(framed, 0x80000000u | static_cast<quint32>(callPkt.size()));
    framed.append(callPkt);
    if (sock.write(framed) != framed.size() || !sock.waitForBytesWritten(qMax(100, budget - static_cast<int>(timer.elapsed()))))
        return {};

    QByteArray raw;
    QByteArray payload;
    bool expectingHeader = true;
    quint32 fragLen = 0;
    bool isLast = false;

    while (timer.elapsed() < budget) {
        if (cancelFlag && cancelFlag->load())
            return {};
        const int rem = qMin(80, budget - static_cast<int>(timer.elapsed()));
        if (rem <= 0)
            break;
        if (sock.bytesAvailable() == 0 && !sock.waitForReadyRead(rem)) {
            if (sock.state() != QAbstractSocket::ConnectedState)
                break;
            continue;
        }
        raw.append(sock.read(qMin<qint64>(sock.bytesAvailable(), kMaxRpcPayloadBytes)));
        if (raw.size() > kMaxRpcPayloadBytes)
            return {};

        while (true) {
            if (expectingHeader) {
                if (raw.size() < 4)
                    break;
                int off = 0;
                quint32 hdr = 0;
                readXdrU32(raw, off, hdr);
                raw.remove(0, 4);
                isLast = (hdr & 0x80000000u) != 0;
                fragLen = hdr & 0x7FFFFFFFu;
                if (fragLen > static_cast<quint32>(kMaxRpcPayloadBytes - payload.size()))
                    return {};
                expectingHeader = false;
            }
            if (static_cast<quint32>(raw.size()) < fragLen)
                break;
            payload.append(raw.constData(), static_cast<int>(fragLen));
            raw.remove(0, static_cast<int>(fragLen));
            expectingHeader = true;
            if (isLast)
                return payload;
        }
    }
    return {};
}

quint16 queryPortmapperPort(quint32 ip, quint32 prog, quint32 vers, quint32 proto, int timeoutMs, const std::atomic_bool *cancelFlag)
{
    const quint32 xid = QRandomGenerator::global()->bounded(1, 0x7FFFFFFF);
    QByteArray args;
    appendXdrU32(args, prog);
    appendXdrU32(args, vers);
    appendXdrU32(args, proto);
    appendXdrU32(args, 0);
    const QByteArray callPkt = buildRpcCallPacket(xid, kRpcProgPortmap, 2, kRpcProcGetPort, args);

    const QByteArray reply = (proto == kRpcProtoUdp)
        ? rpcCallUdp(ip, 111, callPkt, timeoutMs, cancelFlag)
        : rpcCallTcp(ip, 111, callPkt, timeoutMs, cancelFlag);
    int offset = 0;
    quint32 portVal = 0;
    if (!parseAcceptedRpcReplyHeader(reply, offset, xid, true) || !readXdrU32(reply, offset, portVal))
        return 0;
    return (portVal >= 1 && portVal <= 65535) ? static_cast<quint16>(portVal) : 0;
}

int readFtpReply(QTcpSocket &sock, QElapsedTimer &timer, int budgetMs, QString *outText, const std::atomic_bool *cancelFlag)
{
    QByteArray buf;
    int lastCode = 0;
    while (timer.elapsed() < budgetMs) {
        if (cancelFlag && cancelFlag->load())
            return 0;
        const int rem = qMin(80, budgetMs - static_cast<int>(timer.elapsed()));
        if (rem <= 0)
            break;
        if (!sock.canReadLine()) {
            if (!sock.waitForReadyRead(rem)) {
                if (sock.state() != QAbstractSocket::ConnectedState)
                    break;
                continue;
            }
        }
        while (sock.canReadLine()) {
            const QByteArray line = sock.readLine(1024);
            buf.append(line);
            if (buf.size() > 8192)
                return 0;
            if (line.size() >= 4 &&
                line[0] >= '0' && line[0] <= '9' &&
                line[1] >= '0' && line[1] <= '9' &&
                line[2] >= '0' && line[2] <= '9' &&
                line[3] == ' ') {
                lastCode = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
                if (outText)
                    *outText = QString::fromLatin1(buf);
                return lastCode;
            }
        }
    }
    if (outText)
        *outText = QString::fromLatin1(buf);
    return lastCode;
}

quint16 parsePasvPort(const QString &replyText, quint32 expectedIp)
{
    static const QRegularExpression pasvRx(QStringLiteral("\\((\\d+),(\\d+),(\\d+),(\\d+),(\\d+),(\\d+)\\)"));
    const auto m = pasvRx.match(replyText);
    if (!m.hasMatch())
        return 0;
    const quint32 h1 = m.captured(1).toUInt();
    const quint32 h2 = m.captured(2).toUInt();
    const quint32 h3 = m.captured(3).toUInt();
    const quint32 h4 = m.captured(4).toUInt();
    const quint32 p1 = m.captured(5).toUInt();
    const quint32 p2 = m.captured(6).toUInt();
    if (h1 > 255 || h2 > 255 || h3 > 255 || h4 > 255 || p1 > 255 || p2 > 255)
        return 0;

    // Reject redirected PASV addresses to avoid FTP bounce / SSRF attacks
    const quint32 pasvIp = (h1 << 24) | (h2 << 16) | (h3 << 8) | h4;
    if (pasvIp != 0 && pasvIp != expectedIp)
        return 0;

    const quint32 port = (p1 << 8) | p2;
    return (port >= 1 && port <= 65535) ? static_cast<quint16>(port) : 0;
}

} // namespace

QVector<ShareInfo> Shares::parseNfsExportReply(const QByteArray &xdrPayload)
{
    QVector<ShareInfo> exports;
    int offset = 0;
    if (!parseAcceptedRpcReplyHeader(xdrPayload, offset, 0, false))
        return exports;

    while (exports.size() < 128) {
        quint32 valueFollows = 0;
        if (!readXdrU32(xdrPayload, offset, valueFollows))
            return {}; // Truncated reply
        if (valueFollows == 0)
            break;

        QString rawPath;
        if (!readXdrString(xdrPayload, offset, rawPath, 1024))
            return {};

        QStringList groups;
        while (true) {
            quint32 grpFollows = 0;
            if (!readXdrU32(xdrPayload, offset, grpFollows))
                return {};
            if (grpFollows == 0)
                break;
            QString grpName;
            if (!readXdrString(xdrPayload, offset, grpName, 256))
                return {};
            if (groups.size() < 64) {
                const QString cleanGrp = sanitizeNetworkText(grpName, 80);
                if (!cleanGrp.isEmpty())
                    groups.append(cleanGrp);
            }
        }

        const QString cleanPath = sanitizeNetworkText(rawPath, 160);
        if (!cleanPath.isEmpty()) {
            ShareInfo si;
            si.name = cleanPath;
            si.remark = sanitizeNetworkText(groups.join(QStringLiteral(", ")), 256);
            si.printer = false;
            si.protocol = QStringLiteral("NFS");
            exports.append(si);
        }
    }

    return exports;
}

QVector<ShareInfo> Shares::enumerateNfsExports(quint32 ip,
                                               int timeoutMs,
                                               const std::atomic_bool *cancelFlag)
{
    if (cancelFlag && cancelFlag->load())
        return {};

    const int budget = qMax(300, timeoutMs);
    QElapsedTimer timer;
    timer.start();
    auto remaining = [&timer, budget]() -> int {
        return qMax(120, budget - static_cast<int>(timer.elapsed()));
    };

    auto tryQueryMount = [&](quint32 vers, quint32 proto) -> QVector<ShareInfo> {
        if (cancelFlag && cancelFlag->load())
            return {};
        const quint16 mountPort = queryPortmapperPort(ip, kRpcProgMount, vers, proto, qMin(350, remaining()), cancelFlag);
        if (mountPort == 0 || (cancelFlag && cancelFlag->load()))
            return {};
        const quint32 xid = QRandomGenerator::global()->bounded(1, 0x7FFFFFFF);
        const QByteArray callPkt = buildRpcCallPacket(xid, kRpcProgMount, vers, kRpcProcExport);
        const QByteArray reply = (proto == kRpcProtoUdp)
            ? rpcCallUdp(ip, mountPort, callPkt, qMin(450, remaining()), cancelFlag)
            : rpcCallTcp(ip, mountPort, callPkt, qMin(450, remaining()), cancelFlag);
        int off = 0;
        if (!parseAcceptedRpcReplyHeader(reply, off, xid, true))
            return {};
        return parseNfsExportReply(reply);
    };

    // Prefer MOUNT v3 over UDP, then v3/TCP, then v1/UDP, then v1/TCP
    for (const quint32 vers : {3u, 1u}) {
        for (const quint32 proto : {kRpcProtoUdp, kRpcProtoTcp}) {
            if (timer.elapsed() >= budget || (cancelFlag && cancelFlag->load()))
                return {};
            const QVector<ShareInfo> found = tryQueryMount(vers, proto);
            if (!found.isEmpty())
                return found;
        }
    }
    return {};
}

QVector<ShareInfo> Shares::parseFtpDirectoryListing(const QByteArray &listing, bool isMlsd)
{
    QVector<ShareInfo> out;
    QStringList seen;
    const QList<QByteArray> lines = listing.split('\n');

    for (const QByteArray &rawLine : lines) {
        if (out.size() >= 64)
            break;
        QString line = QString::fromUtf8(rawLine);
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        if (line.trimmed().isEmpty())
            continue;

        QString entryName;
        if (isMlsd) {
            const int semiIdx = line.indexOf(QLatin1Char(';'));
            if (semiIdx < 0)
                continue;
            // Format: fact1=val1;fact2=val2; filename
            const int lastSemi = line.lastIndexOf(QLatin1Char(';'));
            const QString factsPart = line.left(lastSemi).toLower();
            entryName = line.mid(lastSemi + 1);
            if (entryName.startsWith(QLatin1Char(' ')))
                entryName.remove(0, 1);

            bool isDir = false;
            const QStringList facts = factsPart.split(QLatin1Char(';'), Qt::SkipEmptyParts);
            for (const QString &fact : facts) {
                const QString f = fact.trimmed();
                if (f.startsWith(QLatin1String("type="))) {
                    const QString typeVal = f.mid(5).trimmed();
                    isDir = (typeVal == QLatin1String("dir"));
                    break;
                }
            }
            if (!isDir)
                continue;
        } else {
            entryName = line.trimmed();
        }

        const QString clean = sanitizeNetworkText(entryName, 160);
        if (clean.isEmpty() || clean == QLatin1String(".") || clean == QLatin1String(".."))
            continue;
        if (seen.contains(clean))
            continue;
        seen.append(clean);

        ShareInfo si;
        si.name = clean;
        si.remark = QStringLiteral("Anonymous FTP");
        si.printer = false;
        si.protocol = QStringLiteral("FTP");
        out.append(si);
    }

    return out;
}

QVector<ShareInfo> Shares::enumerateFtpDirectories(quint32 ip,
                                                   quint16 port,
                                                   int timeoutMs,
                                                   const std::atomic_bool *cancelFlag)
{
    if (port == 0 || (cancelFlag && cancelFlag->load()))
        return {};

    const int budget = qMax(350, timeoutMs);
    QElapsedTimer timer;
    timer.start();

    QTcpSocket ctrl;
    ctrl.connectToHost(QHostAddress(ip), port);
    if (!ctrl.waitForConnected(qMin(400, budget)))
        return {};

    auto sendCmd = [&](const char *cmd) -> int {
        if (cancelFlag && cancelFlag->load())
            return 0;
        ctrl.write(cmd);
        if (!ctrl.waitForBytesWritten(qMax(100, budget - static_cast<int>(timer.elapsed()))))
            return 0;
        return readFtpReply(ctrl, timer, budget, nullptr, cancelFlag);
    };

    if (readFtpReply(ctrl, timer, budget, nullptr, cancelFlag) != 220)
        return {};

    const int userCode = sendCmd("USER anonymous\r\n");
    if (userCode == 331) {
        if (sendCmd("PASS openipscanner@local\r\n") != 230)
            return {};
    } else if (userCode != 230) {
        return {};
    }

    auto fetchListing = [&](const char *listCmd) -> QPair<bool, QByteArray> {
        if (cancelFlag && cancelFlag->load())
            return {false, {}};
        ctrl.write("PASV\r\n");
        if (!ctrl.waitForBytesWritten(qMax(100, budget - static_cast<int>(timer.elapsed()))))
            return {false, {}};
        QString pasvReply;
        if (readFtpReply(ctrl, timer, budget, &pasvReply, cancelFlag) != 227)
            return {false, {}};
        const quint16 dataPort = parsePasvPort(pasvReply, ip);
        if (dataPort == 0)
            return {false, {}};

        QTcpSocket data;
        data.connectToHost(QHostAddress(ip), dataPort);
        if (!data.waitForConnected(qMax(100, qMin(350, budget - static_cast<int>(timer.elapsed())))))
            return {false, {}};

        ctrl.write(listCmd);
        if (!ctrl.waitForBytesWritten(qMax(100, budget - static_cast<int>(timer.elapsed()))))
            return {false, {}};
        const int preCode = readFtpReply(ctrl, timer, budget, nullptr, cancelFlag);
        if (preCode != 125 && preCode != 150)
            return {false, {}};

        QByteArray bytes;
        while (timer.elapsed() < budget && bytes.size() < kMaxFtpListingBytes) {
            if (cancelFlag && cancelFlag->load())
                break;
            if (data.bytesAvailable() > 0) {
                bytes.append(data.read(qMin<qint64>(data.bytesAvailable(), kMaxFtpListingBytes - bytes.size())));
                continue;
            }
            if (data.state() != QAbstractSocket::ConnectedState)
                break;
            const int rem = qMin(80, budget - static_cast<int>(timer.elapsed()));
            if (rem <= 0)
                break;
            data.waitForReadyRead(rem);
        }
        data.disconnectFromHost();
        readFtpReply(ctrl, timer, qMin(budget + 150, static_cast<int>(timer.elapsed()) + 150), nullptr, cancelFlag);
        return {true, bytes};
    };

    QVector<ShareInfo> result;
    const QPair<bool, QByteArray> mlsd = fetchListing("MLSD\r\n");
    if (mlsd.first) {
        result = parseFtpDirectoryListing(mlsd.second, true);
    } else if (timer.elapsed() < budget && !(cancelFlag && cancelFlag->load())) {
        const QPair<bool, QByteArray> nlst = fetchListing("NLST\r\n");
        if (nlst.first)
            result = parseFtpDirectoryListing(nlst.second, false);
    }

    ctrl.write("QUIT\r\n");
    ctrl.waitForBytesWritten(100);
    ctrl.disconnectFromHost();
    return result;
}

namespace {

constexpr int kMaxIppResponseBytes = 131072;

void appendIppU16(QByteArray &buf, quint16 val)
{
    buf.append(static_cast<char>((val >> 8) & 0xFF));
    buf.append(static_cast<char>(val & 0xFF));
}

void appendIppAttr(QByteArray &buf, char valueTag, const QByteArray &name, const QByteArray &value)
{
    buf.append(valueTag);
    appendIppU16(buf, static_cast<quint16>(name.size()));
    buf.append(name);
    appendIppU16(buf, static_cast<quint16>(value.size()));
    buf.append(value);
}

QByteArray buildIppRequest(quint16 operationId, const QByteArray &printerUri)
{
    QByteArray req;
    req.reserve(256);
    req.append(char(0x01)); req.append(char(0x01)); // IPP 1.1
    appendIppU16(req, operationId);
    appendXdrU32(req, 1);                           // request-id = 1
    req.append(char(0x01));                         // operation-attributes-tag

    appendIppAttr(req, char(0x47), "attributes-charset", "utf-8");
    appendIppAttr(req, char(0x48), "attributes-natural-language", "en");
    if (!printerUri.isEmpty())
        appendIppAttr(req, char(0x45), "printer-uri", printerUri);

    appendIppAttr(req, char(0x44), "requested-attributes", "printer-name");
    appendIppAttr(req, char(0x44), "", "printer-info");
    appendIppAttr(req, char(0x44), "", "printer-make-and-model");
    appendIppAttr(req, char(0x44), "", "printer-uri-supported");
    req.append(char(0x03)); // end-of-attributes-tag
    return req;
}

QByteArray decodeHttpChunked(const QByteArray &chunked)
{
    QByteArray out;
    int pos = 0;
    while (pos < chunked.size() && out.size() < kMaxIppResponseBytes) {
        const int lineEnd = chunked.indexOf("\r\n", pos);
        if (lineEnd < 0)
            break;
        QByteArray sizeToken = chunked.mid(pos, lineEnd - pos);
        const int semi = sizeToken.indexOf(';');
        if (semi >= 0)
            sizeToken.truncate(semi);
        bool ok = false;
        const int chunkLen = sizeToken.trimmed().toInt(&ok, 16);
        if (!ok || chunkLen < 0 || chunkLen > kMaxIppResponseBytes)
            return {};
        if (chunkLen == 0)
            break;
        pos = lineEnd + 2;
        if (pos + chunkLen > chunked.size())
            break;
        out.append(chunked.constData() + pos, qMin(chunkLen, kMaxIppResponseBytes - out.size()));
        pos += chunkLen;
        if (chunked.mid(pos, 2) == "\r\n")
            pos += 2;
    }
    return out;
}

QByteArray postIppHttp(quint32 ip,
                       quint16 port,
                       const QByteArray &httpPath,
                       const QByteArray &ippPayload,
                       int timeoutMs,
                       const std::atomic_bool *cancelFlag,
                       int *httpStatusOut = nullptr)
{
    if (httpStatusOut)
        *httpStatusOut = 0;
    if (cancelFlag && cancelFlag->load())
        return {};

    QElapsedTimer timer;
    timer.start();
    const int budget = qMax(200, timeoutMs);

    QTcpSocket sock;
    sock.connectToHost(QHostAddress(ip), port);
    if (!sock.waitForConnected(qMin(400, budget)))
        return {};

    const QByteArray hostHeader = (port == 631)
        ? ipToString(ip).toLatin1()
        : QStringLiteral("%1:%2").arg(ipToString(ip)).arg(port).toLatin1();

    QByteArray httpReq;
    httpReq.append("POST " + httpPath + " HTTP/1.1\r\n");
    httpReq.append("Host: " + hostHeader + "\r\n");
    httpReq.append("Content-Type: application/ipp\r\n");
    httpReq.append("Content-Length: " + QByteArray::number(ippPayload.size()) + "\r\n");
    httpReq.append("Connection: close\r\n\r\n");
    httpReq.append(ippPayload);

    if (sock.write(httpReq) != httpReq.size() || !sock.waitForBytesWritten(qMax(100, budget - static_cast<int>(timer.elapsed()))))
        return {};

    QByteArray raw;
    while (timer.elapsed() < budget && raw.size() < kMaxIppResponseBytes + 8192) {
        if (cancelFlag && cancelFlag->load())
            return {};
        if (sock.bytesAvailable() > 0) {
            raw.append(sock.read(qMin<qint64>(sock.bytesAvailable(), (kMaxIppResponseBytes + 8192) - raw.size())));
            continue;
        }
        if (sock.state() != QAbstractSocket::ConnectedState)
            break;
        const int rem = qMin(80, budget - static_cast<int>(timer.elapsed()));
        if (rem <= 0)
            break;
        sock.waitForReadyRead(rem);
    }

    const int headerEnd = raw.indexOf("\r\n\r\n");
    if (headerEnd < 0)
        return {};

    const QByteArray headers = raw.left(headerEnd);
    const QByteArray body = raw.mid(headerEnd + 4);

    const int firstLineEnd = headers.indexOf("\r\n");
    const QByteArray statusLine = (firstLineEnd >= 0) ? headers.left(firstLineEnd) : headers;
    const QList<QByteArray> statusParts = statusLine.split(' ');
    const int httpStatus = (statusParts.size() >= 2) ? statusParts.at(1).toInt() : 0;
    if (httpStatusOut)
        *httpStatusOut = httpStatus;
    if (httpStatus < 200 || httpStatus >= 300)
        return {};

    if (headers.toLower().contains("transfer-encoding: chunked"))
        return decodeHttpChunked(body);
    return body.left(kMaxIppResponseBytes);
}

} // namespace

QVector<ShareInfo> Shares::parseIppPrintersResponse(const QByteArray &ippBody)
{
    QVector<ShareInfo> printers;
    if (ippBody.size() < 9)
        return printers;

    const auto *buf = reinterpret_cast<const unsigned char *>(ippBody.constData());
    const int len = ippBody.size();

    const unsigned char major = buf[0];
    if (major < 1 || major > 2)
        return printers;

    const quint16 statusCode = (quint16(buf[2]) << 8) | quint16(buf[3]);
    if (statusCode >= 0x0400) // Client/server error status
        return printers;

    int offset = 8;
    bool inPrinterGroup = false;
    QString lastAttrName;
    QString curName;
    QString curInfo;
    QString curModel;
    QStringList seen;

    auto flushPrinter = [&]() {
        if (!inPrinterGroup || printers.size() >= 64) {
            curName.clear();
            curInfo.clear();
            curModel.clear();
            return;
        }
        QString finalName = curName;
        if (finalName.isEmpty())
            finalName = curModel;
        if (finalName.isEmpty())
            finalName = curInfo;
        finalName = sanitizeNetworkText(finalName, 160);

        QString remark;
        if (!curModel.isEmpty() && curModel != finalName)
            remark = curModel;
        if (!curInfo.isEmpty() && curInfo != finalName && curInfo != curModel) {
            if (!remark.isEmpty())
                remark += QStringLiteral(" — ");
            remark += curInfo;
        }
        remark = sanitizeNetworkText(remark, 256);

        if (!finalName.isEmpty() && !seen.contains(finalName, Qt::CaseInsensitive)) {
            seen.append(finalName);
            ShareInfo si;
            si.name = finalName;
            si.remark = remark;
            si.printer = true;
            si.protocol = QStringLiteral("IPP");
            printers.append(si);
        }
        curName.clear();
        curInfo.clear();
        curModel.clear();
    };

    while (offset < len) {
        const unsigned char tag = buf[offset++];
        if (tag == 0x03) { // end-of-attributes-tag
            flushPrinter();
            break;
        }
        if (tag <= 0x05) { // delimiter tag (0x01 op, 0x02 job, 0x04 printer, 0x05 unsupported)
            flushPrinter();
            inPrinterGroup = (tag == 0x04);
            lastAttrName.clear();
            continue;
        }
        if (tag < 0x10 || tag == 0x7F)
            return {};

        if (offset + 2 > len)
            return {};
        const quint16 nameLen = (quint16(buf[offset]) << 8) | quint16(buf[offset + 1]);
        offset += 2;
        if (offset + nameLen + 2 > len)
            return {};

        QString attrName;
        if (nameLen > 0) {
            attrName = QString::fromLatin1(reinterpret_cast<const char *>(buf + offset), nameLen);
            lastAttrName = attrName;
            offset += nameLen;
        } else {
            attrName = lastAttrName;
        }

        const quint16 valLen = (quint16(buf[offset]) << 8) | quint16(buf[offset + 1]);
        offset += 2;
        if (offset + valLen > len)
            return {};

        if (inPrinterGroup && valLen > 0 && (tag >= 0x41 && tag <= 0x49)) {
            const QString val = sanitizeNetworkText(
                QString::fromUtf8(reinterpret_cast<const char *>(buf + offset), valLen),
                160);
            if (!val.isEmpty()) {
                if (attrName == QLatin1String("printer-name") && curName.isEmpty())
                    curName = val;
                else if (attrName == QLatin1String("printer-make-and-model") && curModel.isEmpty())
                    curModel = val;
                else if (attrName == QLatin1String("printer-info") && curInfo.isEmpty())
                    curInfo = val;
            }
        }

        offset += valLen;
    }

    return printers;
}

QVector<ShareInfo> Shares::enumerateIppPrinters(quint32 ip,
                                                quint16 port,
                                                int timeoutMs,
                                                const std::atomic_bool *cancelFlag)
{
    if (port == 0 || (cancelFlag && cancelFlag->load()))
        return {};

    const int budget = qMax(300, timeoutMs);
    QElapsedTimer timer;
    timer.start();
    auto remaining = [&timer, budget]() -> int {
        return qMax(150, budget - static_cast<int>(timer.elapsed()));
    };

    // 1. Try CUPS-Get-Printers (0x4002) for print servers exposing multiple queues
    const QByteArray cupsReq = buildIppRequest(0x4002, QByteArray());
    const QByteArray cupsBody = postIppHttp(ip, port, "/", cupsReq, qMin(500, remaining()), cancelFlag);
    QVector<ShareInfo> found = parseIppPrintersResponse(cupsBody);
    if (!found.isEmpty() || (cancelFlag && cancelFlag->load()))
        return found;

    // 2. Fall back to Get-Printer-Attributes (0x000B) for standalone IPP printers
    const QByteArray uri = QStringLiteral("ipp://%1:%2/ipp/print").arg(ipToString(ip)).arg(port).toLatin1();
    const QByteArray singleReq = buildIppRequest(0x000B, uri);
    int httpStatus = 0;
    const QByteArray body1 = postIppHttp(ip, port, "/ipp/print", singleReq, qMin(450, remaining()), cancelFlag, &httpStatus);
    found = parseIppPrintersResponse(body1);
    if (!found.isEmpty() || httpStatus != 404 || timer.elapsed() >= budget || (cancelFlag && cancelFlag->load()))
        return found;

    const QByteArray rootUri = QStringLiteral("ipp://%1:%2/").arg(ipToString(ip)).arg(port).toLatin1();
    const QByteArray rootReq = buildIppRequest(0x000B, rootUri);
    const QByteArray body2 = postIppHttp(ip, port, "/", rootReq, remaining(), cancelFlag);
    return parseIppPrintersResponse(body2);
}
