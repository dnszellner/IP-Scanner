// SPDX-License-Identifier: GPL-3.0-or-later
#include "PortProbe.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QRegularExpression>
#include <QSemaphore>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>

#ifndef QT_NO_SSL
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslSocket>
#endif

QVector<quint16> PortProbe::defaultPorts()
{
    // Common network services inspected during port discovery
    return {
        21,   // FTP
        22,   // SSH
        23,   // Telnet
        80,   // HTTP
        139,  // NetBIOS Session
        443,  // HTTPS
        445,  // SMB
        515,  // LPD (Printer)
        631,  // IPP (CUPS / Printer)
        2049, // NFS
        3389, // RDP
        5900, // VNC
        8080, // HTTP-Alt
        9100  // RAW / JetDirect (Printer)
    };
}

QString PortProbe::serviceNameForPort(quint16 port)
{
    switch (port) {
    case 21:   return QStringLiteral("FTP");
    case 22:   return QStringLiteral("SSH");
    case 23:   return QStringLiteral("Telnet");
    case 53:   return QStringLiteral("DNS");
    case 80:   return QStringLiteral("HTTP");
    case 110:  return QStringLiteral("POP3");
    case 111:  return QStringLiteral("RPC");
    case 139:  return QStringLiteral("NetBIOS");
    case 143:  return QStringLiteral("IMAP");
    case 443:  return QStringLiteral("HTTPS");
    case 445:  return QStringLiteral("SMB");
    case 515:  return QStringLiteral("LPD (Printer)");
    case 548:  return QStringLiteral("AFP");
    case 631:  return QStringLiteral("IPP (Printer)");
    case 993:  return QStringLiteral("IMAPS");
    case 995:  return QStringLiteral("POP3S");
    case 1433: return QStringLiteral("MSSQL");
    case 2049: return QStringLiteral("NFS");
    case 3306: return QStringLiteral("MySQL");
    case 3389: return QStringLiteral("RDP (Remote Desktop)");
    case 5432: return QStringLiteral("PostgreSQL");
    case 5900: return QStringLiteral("VNC");
    case 8080: return QStringLiteral("HTTP-Proxy");
    case 8443: return QStringLiteral("HTTPS-Alt");
    case 9100: return QStringLiteral("RAW (Printer)");
    default:   return QStringLiteral("Port %1").arg(port);
    }
}

static QString sanitizeBannerString(const QString &raw)
{
    return sanitizeNetworkText(raw, 120).simplified();
}

static QString extractHttpDetail(const QByteArray &data)
{
    const QString text = QString::fromUtf8(data);
    static const QRegularExpression titleRegex(
        QStringLiteral("<title[^>]*>\\s*(.*?)\\s*</title>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const auto match = titleRegex.match(text);
    if (match.hasMatch()) {
        QString title = sanitizeBannerString(match.captured(1));
        if (!title.isEmpty())
            return title;
    }

    static const QRegularExpression serverRegex(
        QStringLiteral("Server:\\s*([^\r\n]+)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto sMatch = serverRegex.match(text);
    if (sMatch.hasMatch()) {
        return sanitizeBannerString(sMatch.captured(1));
    }

    static const QRegularExpression locationRegex(
        QStringLiteral("^Location:\\s*([^\r\n]+)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    const auto lMatch = locationRegex.match(text);
    if (lMatch.hasMatch()) {
        const QUrl redirectUrl(lMatch.captured(1).trimmed());
        const QString redirHost = sanitizeBannerString(redirectUrl.host());
        if (!redirHost.isEmpty())
            return redirHost;
    }
    return QString();
}

static bool isHttpBannerPort(quint16 port)
{
    return port == 80 || port == 631 || port == 8080;
}

static bool isLineBannerPort(quint16 port)
{
    return port == 21 || port == 22 || port == 23 || port == 5900;
}

static bool isBannerPort(quint16 port)
{
    return isHttpBannerPort(port) || isLineBannerPort(port);
}

static QString extractLineBannerDetail(const QByteArray &data)
{
    const int nlIdx = data.indexOf('\n');
    const QByteArray firstLine = (nlIdx >= 0 ? data.left(nlIdx) : data.left(256)).trimmed();
    if (firstLine.isEmpty())
        return QString();
    return sanitizeBannerString(QString::fromUtf8(firstLine));
}

static bool hasClosingTitleTag(const QByteArray &data)
{
    return QString::fromLatin1(data).contains(QLatin1String("</title>"), Qt::CaseInsensitive);
}

static void grabBannerOnConnectedSocket(QTcpSocket &socket, quint32 ip, quint16 port, ServiceInfo &info)
{
    if (isHttpBannerPort(port)) {
        const QByteArray req = "GET / HTTP/1.0\r\nHost: " + ipToString(ip).toLatin1()
            + "\r\nUser-Agent: OpenIPScanner\r\nConnection: close\r\n\r\n";
        socket.write(req);
        socket.flush();

        QByteArray data;
        QElapsedTimer timer;
        timer.start();
        while (data.size() < 8192 && timer.elapsed() < 250) {
            if (socket.bytesAvailable() == 0) {
                const int rem = 250 - static_cast<int>(timer.elapsed());
                if (rem <= 0 || !socket.waitForReadyRead(rem))
                    break;
            }
            data.append(socket.read(8192 - data.size()));
            if (hasClosingTitleTag(data))
                break;
        }
        if (!data.isEmpty())
            info.detail = extractHttpDetail(data);
    } else if (isLineBannerPort(port)) {
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(250)) {
            info.detail = extractLineBannerDetail(socket.readLine(256));
        }
    }
}

ServiceInfo PortProbe::probePort(quint32 ip, quint16 port, int timeoutMs, bool grabBanner)
{
    ServiceInfo info;
    info.port = 0; // 0 indicates closed

    QTcpSocket socket;
    socket.connectToHost(QHostAddress(ip), port);
    if (!socket.waitForConnected(timeoutMs))
        return info;

    // Port is open
    info.port = port;
    info.name = serviceNameForPort(port);

    if (grabBanner) {
        grabBannerOnConnectedSocket(socket, ip, port, info);
    }

    socket.abort();
    return info;
}

namespace {

constexpr int kMaxConcurrentPortSockets = 384;
constexpr int kPortBatchSize = 6;

QSemaphore &portSocketBudget()
{
    static QSemaphore s_budget(kMaxConcurrentPortSockets);
    return s_budget;
}

struct SocketPermitGuard
{
    int count = 0;
    explicit SocketPermitGuard(int n) : count(n) {}
    ~SocketPermitGuard()
    {
        if (count > 0)
            portSocketBudget().release(count);
    }
    SocketPermitGuard(const SocketPermitGuard &) = delete;
    SocketPermitGuard &operator=(const SocketPermitGuard &) = delete;
};

} // namespace

static QVector<ServiceInfo> probePortBatch(quint32 ip,
                                           const QVector<quint16> &ports,
                                           int timeoutMs,
                                           const std::atomic_bool *cancelFlag)
{
    QVector<ServiceInfo> results;
    if (ports.isEmpty() || (cancelFlag && cancelFlag->load()))
        return results;

    const QHostAddress addr(ip);
    const QByteArray ipHostBytes = ipToString(ip).toLatin1();
    const int n = ports.size();
    const int connectBudgetMs = qMax(50, timeoutMs);

    // State MUST be declared before QEventLoop so loop/child sockets are destroyed first.
    QVector<QTcpSocket *> sockets(n, nullptr);
    QVector<bool> connected(n, false);
    QVector<bool> finished(n, false);
    QVector<QByteArray> bannerBufs(n);
    int pendingCount = n;

    QEventLoop loop;

    auto checkAllDone = [&]() {
        if (pendingCount <= 0 || (cancelFlag && cancelFlag->load())) {
            loop.quit();
        }
    };

    auto drainSocketBanner = [&](int idx) {
        QTcpSocket *sock = sockets[idx];
        const quint16 port = ports[idx];
        if (!sock || !connected[idx] || !isBannerPort(port))
            return;
        const int maxBytes = isHttpBannerPort(port) ? 8192 : 256;
        if (sock->bytesAvailable() > 0 && bannerBufs[idx].size() < maxBytes) {
            bannerBufs[idx].append(sock->read(maxBytes - bannerBufs[idx].size()));
        }
    };

    auto finishSocket = [&](int idx) {
        if (!finished[idx]) {
            drainSocketBanner(idx);
            finished[idx] = true;
            --pendingCount;
            if (sockets[idx])
                sockets[idx]->abort();
            checkAllDone();
        }
    };

    for (int i = 0; i < n; ++i) {
        auto *sock = new QTcpSocket(&loop);
        sockets[i] = sock;
        const quint16 port = ports[i];

        QObject::connect(sock, &QTcpSocket::connected, &loop, [&, i, port, sock]() {
            if (finished[i])
                return;
            connected[i] = true;

            if (!isBannerPort(port) || (cancelFlag && cancelFlag->load())) {
                finishSocket(i);
                return;
            }

            if (isHttpBannerPort(port)) {
                const QByteArray req = "GET / HTTP/1.0\r\nHost: " + ipHostBytes
                    + "\r\nUser-Agent: OpenIPScanner\r\nConnection: close\r\n\r\n";
                sock->write(req);
                sock->flush();
            }

            auto *bannerTimer = new QTimer(sock);
            bannerTimer->setSingleShot(true);
            QObject::connect(bannerTimer, &QTimer::timeout, &loop, [&, i]() {
                finishSocket(i);
            });
            bannerTimer->start(250);
        });

        QObject::connect(sock, &QTcpSocket::readyRead, &loop, [&, i, port, sock]() {
            if (finished[i] || !connected[i] || !isBannerPort(port))
                return;
            const int maxBytes = isHttpBannerPort(port) ? 8192 : 256;
            if (bannerBufs[i].size() < maxBytes) {
                bannerBufs[i].append(sock->read(maxBytes - bannerBufs[i].size()));
            } else {
                finishSocket(i);
                return;
            }

            if (isHttpBannerPort(port)) {
                if (bannerBufs[i].size() >= maxBytes || hasClosingTitleTag(bannerBufs[i])) {
                    finishSocket(i);
                }
            } else {
                if (bannerBufs[i].contains('\n') || bannerBufs[i].size() >= maxBytes) {
                    finishSocket(i);
                }
            }
        });

        QObject::connect(sock, &QTcpSocket::disconnected, &loop, [&, i]() {
            finishSocket(i);
        });

        QObject::connect(sock, &QTcpSocket::errorOccurred, &loop, [&, i](QAbstractSocket::SocketError) {
            finishSocket(i);
        });

        sock->connectToHost(addr, port);
    }

    QTimer connectTimer(&loop);
    connectTimer.setSingleShot(true);
    QObject::connect(&connectTimer, &QTimer::timeout, &loop, [&]() {
        for (int i = 0; i < n; ++i) {
            if (!connected[i] && !finished[i]) {
                finishSocket(i);
            }
        }
    });
    connectTimer.start(connectBudgetMs);

    QTimer hardCapTimer(&loop);
    hardCapTimer.setSingleShot(true);
    QObject::connect(&hardCapTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
    hardCapTimer.start(connectBudgetMs + 280);

    if (cancelFlag) {
        auto *cancelTimer = new QTimer(&loop);
        QObject::connect(cancelTimer, &QTimer::timeout, &loop, [&]() {
            if (cancelFlag->load())
                loop.quit();
        });
        cancelTimer->start(75);
    }

    if (pendingCount > 0 && !(cancelFlag && cancelFlag->load())) {
        loop.exec();
    }

    connectTimer.stop();
    hardCapTimer.stop();
    for (int i = 0; i < n; ++i) {
        drainSocketBanner(i);
        if (sockets[i])
            sockets[i]->abort();
    }

    if (cancelFlag && cancelFlag->load())
        return results;

    for (int i = 0; i < n; ++i) {
        if (!connected[i])
            continue;
        ServiceInfo svc;
        svc.port = ports[i];
        svc.name = PortProbe::serviceNameForPort(ports[i]);
        if (!bannerBufs[i].isEmpty()) {
            if (isHttpBannerPort(ports[i]))
                svc.detail = extractHttpDetail(bannerBufs[i]);
            else if (isLineBannerPort(ports[i]))
                svc.detail = extractLineBannerDetail(bannerBufs[i]);
        }
        results.append(svc);
    }

    return results;
}

QVector<ServiceInfo> PortProbe::probePorts(quint32 ip,
                                           const QVector<quint16> &ports,
                                           int timeoutMs,
                                           const std::atomic_bool *cancelFlag)
{
    QVector<ServiceInfo> results;
    if (ports.isEmpty() || (cancelFlag && cancelFlag->load()))
        return results;

    QSemaphore &budget = portSocketBudget();
    for (int offset = 0; offset < ports.size(); offset += kPortBatchSize) {
        if (cancelFlag && cancelFlag->load())
            break;

        const int batchLen = qMin(kPortBatchSize, ports.size() - offset);
        const int permits = qMin(batchLen, kMaxConcurrentPortSockets);
        while (!budget.tryAcquire(permits, 50)) {
            if (cancelFlag && cancelFlag->load())
                return results;
        }
        SocketPermitGuard permitGuard(permits);

        const QVector<quint16> batch = ports.mid(offset, batchLen);
        results.append(probePortBatch(ip, batch, timeoutMs, cancelFlag));
    }

    return results;
}

static bool isUsableCertHostName(const QString &candidate, const QString &ipStr)
{
    if (candidate.isEmpty() || candidate == ipStr)
        return false;
    if (candidate.contains(QLatin1Char('*')) || candidate.contains(QLatin1Char(' ')))
        return false;
    if (candidate.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0 ||
        candidate.compare(QLatin1String("localhost.localdomain"), Qt::CaseInsensitive) == 0)
        return false;
    QHostAddress parsedIp;
    if (parsedIp.setAddress(candidate))
        return false;
    return true;
}

QString PortProbe::queryTlsHostName(quint32 ip, quint16 port, int timeoutMs)
{
#ifndef QT_NO_SSL
    if (!QSslSocket::supportsSsl())
        return QString();

    QSslSocket socket;
    socket.setPeerVerifyMode(QSslSocket::VerifyNone);
    socket.connectToHost(QHostAddress(ip), port);
    if (!socket.waitForConnected(timeoutMs))
        return QString();

    // RDP (3389) requires an X.224 Connection Request negotiating SSL/CredSSP before TLS starts
    if (port == 3389) {
        static const unsigned char x224Neg[19] = {
            0x03, 0x00, 0x00, 0x13, // TPKT header (19 bytes)
            0x0E, 0xE0, 0x00, 0x00, // X.224 CR TPDU
            0x00, 0x00, 0x00,
            0x01, 0x00, 0x08, 0x00, // RDP_NEG_REQ (length 8)
            0x03, 0x00, 0x00, 0x00  // PROTOCOL_SSL (0x01) | PROTOCOL_HYBRID (0x02)
        };
        socket.write(reinterpret_cast<const char *>(x224Neg), sizeof(x224Neg));
        socket.flush();
        if (!socket.waitForReadyRead(timeoutMs)) {
            socket.abort();
            return QString();
        }
        const QByteArray x224Resp = socket.read(256);
        if (x224Resp.size() < 7 || static_cast<unsigned char>(x224Resp[5]) != 0xD0) {
            socket.abort();
            return QString();
        }
    }

    socket.startClientEncryption();
    socket.waitForEncrypted(timeoutMs);

    const QSslCertificate cert = socket.peerCertificate();
    socket.abort();
    if (cert.isNull())
        return QString();

    const QString ipStr = ipToString(ip);

    // Prefer SubjectAlternativeName DNS entries first, then CommonName
    const QMultiMap<QSsl::AlternativeNameEntryType, QString> sans = cert.subjectAlternativeNames();
    const QList<QString> dnsNames = sans.values(QSsl::DnsEntry);
    for (const QString &rawName : dnsNames) {
        const QString clean = sanitizeNetworkText(rawName, 253);
        if (isUsableCertHostName(clean, ipStr))
            return clean;
    }

    const QStringList commonNames = cert.subjectInfo(QSslCertificate::CommonName);
    for (const QString &rawCn : commonNames) {
        const QString clean = sanitizeNetworkText(rawCn, 253);
        if (isUsableCertHostName(clean, ipStr))
            return clean;
    }
#else
    Q_UNUSED(ip);
    Q_UNUSED(port);
    Q_UNUSED(timeoutMs);
#endif
    return QString();
}
