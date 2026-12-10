// SPDX-License-Identifier: GPL-3.0-or-later
#include "Pinger.h"
#include "HostInfo.h"
#include "NetworkInfo.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>

#include <atomic>
#include <cstring>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>

namespace {

struct ThreadIcmpHandle
{
    HANDLE handle = INVALID_HANDLE_VALUE;

    HANDLE get()
    {
        if (handle == INVALID_HANDLE_VALUE)
            handle = IcmpCreateFile();
        return handle;
    }

    ~ThreadIcmpHandle()
    {
        if (handle != INVALID_HANDLE_VALUE) {
            IcmpCloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
        }
    }
};

HANDLE threadIcmpHandle()
{
    thread_local ThreadIcmpHandle tlsHandle;
    return tlsHandle.get();
}

} // namespace
#elif defined(Q_OS_LINUX)
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#ifndef Q_OS_WIN
namespace {

void stopProcessCleanly(QProcess &process, int waitMs = 1000)
{
    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(waitMs);
    }
}

QProcessEnvironment cLocaleEnvironment()
{
    static const QProcessEnvironment env = []() {
        QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
        e.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
        return e;
    }();
    return env;
}

bool pingSupportsFractionalTimeout()
{
    static const bool supported = []() {
        QProcess probe;
        probe.setProcessEnvironment(cLocaleEnvironment());
        probe.start(QStringLiteral("ping"), {
            QStringLiteral("-n"),
            QStringLiteral("-c"), QStringLiteral("1"),
            QStringLiteral("-W"), QStringLiteral("0.1"),
            QStringLiteral("127.0.0.1")
        });
        const bool finished = probe.waitForFinished(500);
        if (!finished) {
            stopProcessCleanly(probe, 500);
            return false;
        }
        return probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0;
    }();
    return supported;
}

} // namespace
#endif

PingResult Pinger::pingIcmp(quint32 ip, int timeoutMs)
{
    PingResult res;

    // Check if this is localhost
    if (NetworkInfo::isLocalIp(ip) || ip == 0x7F000001) {
        res.alive = true;
        res.rttMs = 0;
        res.method = QStringLiteral("Local");
        return res;
    }

#ifdef Q_OS_WIN
    HANDLE hIcmp = threadIcmpHandle();
    if (hIcmp == INVALID_HANDLE_VALUE) {
        res.error = QStringLiteral("Failed to open ICMP handle");
        return res;
    }

    const IPAddr ipaddr = htonl(ip);
    char sendData[32] = "OpenIPScannerEchoProbe123456789";
    const DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(sendData) + 32;
    QByteArray replyBuffer(static_cast<int>(replySize), 0);

    const DWORD numReplies = IcmpSendEcho(
        hIcmp,
        ipaddr,
        sendData,
        sizeof(sendData),
        nullptr,
        replyBuffer.data(),
        replySize,
        static_cast<DWORD>(qMax(100, timeoutMs))
    );

    if (numReplies > 0) {
        const auto *echoReply = reinterpret_cast<const ICMP_ECHO_REPLY *>(replyBuffer.constData());
        if (echoReply && echoReply->Status == IP_SUCCESS) {
            res.alive = true;
            res.rttMs = static_cast<int>(echoReply->RoundTripTime);
            if (res.rttMs < 0)
                res.rttMs = 0;
            res.method = QStringLiteral("ICMP");
        }
    }

    return res;
#else
    const int clampedTimeoutMs = qMax(100, timeoutMs);

#ifdef Q_OS_LINUX
    // Fast path: Linux unprivileged ICMP datagram socket (when net.ipv4.ping_group_range permits it)
    static std::atomic_bool s_dgramIcmpSupported{true};
    if (s_dgramIcmpSupported.load(std::memory_order_relaxed)) {
        const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_ICMP);
        if (fd < 0) {
            if (errno == EACCES || errno == EPERM || errno == EPROTONOSUPPORT || errno == EAFNOSUPPORT) {
                s_dgramIcmpSupported.store(false, std::memory_order_relaxed);
            }
        } else {
            static std::atomic_uint16_t s_seqCounter{1};
            const uint16_t seq = s_seqCounter.fetch_add(1, std::memory_order_relaxed);

            struct {
                struct icmphdr hdr;
                char payload[24];
            } packet{};
            packet.hdr.type = ICMP_ECHO;
            packet.hdr.code = 0;
            packet.hdr.un.echo.sequence = htons(seq);
            std::memcpy(packet.payload, "OpenIPScannerEchoProbe!", sizeof(packet.payload));

            sockaddr_in dest{};
            dest.sin_family = AF_INET;
            dest.sin_addr.s_addr = htonl(ip);

            QElapsedTimer sockTimer;
            sockTimer.start();

            if (::sendto(fd, &packet, sizeof(packet), 0, reinterpret_cast<const sockaddr *>(&dest), sizeof(dest)) >= 0) {
                while (true) {
                    const int remaining = clampedTimeoutMs - static_cast<int>(sockTimer.elapsed());
                    if (remaining <= 0)
                        break;

                    pollfd pfd{};
                    pfd.fd = fd;
                    pfd.events = POLLIN;
                    const int pollRc = ::poll(&pfd, 1, remaining);
                    if (pollRc <= 0) {
                        if (pollRc < 0 && errno == EINTR)
                            continue;
                        break;
                    }
                    if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
                        break;
                    if (!(pfd.revents & POLLIN))
                        continue;

                    unsigned char recvBuf[128]{};
                    sockaddr_in from{};
                    socklen_t fromLen = sizeof(from);
                    const ssize_t n = ::recvfrom(fd, recvBuf, sizeof(recvBuf), MSG_DONTWAIT,
                                                 reinterpret_cast<sockaddr *>(&from), &fromLen);
                    if (n < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
                            continue;
                        break;
                    }
                    if (n >= static_cast<ssize_t>(sizeof(struct icmphdr))) {
                        const auto *replyHdr = reinterpret_cast<const struct icmphdr *>(recvBuf);
                        if (from.sin_addr.s_addr == dest.sin_addr.s_addr &&
                            replyHdr->type == ICMP_ECHOREPLY &&
                            replyHdr->un.echo.sequence == htons(seq)) {
                            res.alive = true;
                            res.rttMs = qMax(0, static_cast<int>(sockTimer.elapsed()));
                            res.method = QStringLiteral("ICMP");
                            ::close(fd);
                            return res;
                        }
                    }
                }
            }

            ::close(fd);
            return res;
        }
    }
#endif

    // Fallback: ICMP via system `ping` binary (e.g. WSL where ping_group_range is disabled and ping has cap_net_raw)
    const QString ipStr = ipToString(ip);
    QProcess process;
    process.setProcessEnvironment(cLocaleEnvironment());

    QString timeoutArg;
    int waitBudgetMs = clampedTimeoutMs + 350;
    if (pingSupportsFractionalTimeout()) {
        timeoutArg = QString::number(qMax(0.1, clampedTimeoutMs / 1000.0), 'f', 2);
    } else {
        const int timeoutSec = qMax(1, (clampedTimeoutMs + 999) / 1000);
        timeoutArg = QString::number(timeoutSec);
        waitBudgetMs = clampedTimeoutMs + 250;
    }

    QElapsedTimer timer;
    timer.start();

    process.start(QStringLiteral("ping"), {
        QStringLiteral("-n"),
        QStringLiteral("-c"), QStringLiteral("1"),
        QStringLiteral("-W"), timeoutArg,
        ipStr
    });

    if (process.waitForFinished(waitBudgetMs)) {
        if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
            res.alive = true;
            res.rttMs = qMax(0, static_cast<int>(timer.elapsed()));

            static const QRegularExpression rttRegex(QStringLiteral("time[=<]\\s*([0-9]+(?:\\.[0-9]+)?)\\s*ms"));
            const QString out = QString::fromLatin1(process.readAllStandardOutput());
            const QRegularExpressionMatch match = rttRegex.match(out);
            if (match.hasMatch()) {
                bool ok = false;
                const double parsedMs = match.captured(1).toDouble(&ok);
                if (ok && parsedMs >= 0.0)
                    res.rttMs = qRound(parsedMs);
            }

            res.method = QStringLiteral("ICMP");
            return res;
        }
    } else {
        stopProcessCleanly(process);
    }

    stopProcessCleanly(process);
    return res;
#endif
}

PingResult Pinger::pingTcp(quint32 ip, const QVector<quint16> &ports, int timeoutMs)
{
    PingResult res;
    if (ports.isEmpty())
        return res;

    const QHostAddress addr(ip);
    const int n = ports.size();

    // State MUST be declared before QEventLoop so loop/child sockets are destroyed first.
    QVector<QTcpSocket *> sockets;
    sockets.reserve(n);
    QVector<bool> socketDone(n, false);
    QElapsedTimer timer;
    timer.start();
    int pending = n;

    QEventLoop loop;
    for (int i = 0; i < n; ++i) {
        auto *sock = new QTcpSocket(&loop);
        sockets.append(sock);
        const quint16 port = ports[i];

        QObject::connect(sock, &QTcpSocket::connected, &loop, [&, i, port, sock]() {
            socketDone[i] = true;
            if (!res.alive) {
                res.alive = true;
                res.rttMs = static_cast<int>(timer.elapsed());
                res.method = QStringLiteral("TCP (%1)").arg(port);
                sock->abort();
                loop.quit();
            }
        });

        QObject::connect(sock, &QTcpSocket::errorOccurred, &loop, [&, i](QAbstractSocket::SocketError) {
            if (!socketDone[i]) {
                socketDone[i] = true;
                if (--pending <= 0) {
                    loop.quit();
                }
            }
        });

        sock->connectToHost(addr, port);
    }

    QTimer timeoutTimer(&loop);
    timeoutTimer.setSingleShot(true);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeoutTimer.start(qMax(50, timeoutMs));

    if (!res.alive && pending > 0) {
        loop.exec();
    }

    timeoutTimer.stop();
    for (QTcpSocket *sock : sockets) {
        if (sock)
            sock->abort();
    }

    return res;
}

PingResult Pinger::ping(quint32 ip, int timeoutMs, bool fallbackTcp)
{
    PingResult res = pingIcmp(ip, timeoutMs);
    if (res.alive)
        return res;

    if (fallbackTcp) {
        // Concurrent TCP ping fallback across common ports
        PingResult tcpRes = pingTcp(ip, {445, 139, 80, 443, 22, 3389}, qMin(timeoutMs, 350));
        if (tcpRes.alive)
            return tcpRes;
    }

    return res;
}
