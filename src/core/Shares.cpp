// SPDX-License-Identifier: GPL-3.0-or-later
#include "Shares.h"

#include <QElapsedTimer>
#include <QProcess>
#include <QStringList>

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
    // Linux: smbclient -L //ip -N -g
    QProcess smb;
    smb.start(QStringLiteral("smbclient"), {
        QStringLiteral("-L"), QStringLiteral("//%1").arg(targetStr),
        QStringLiteral("-N"),
        QStringLiteral("-g")
    });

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
