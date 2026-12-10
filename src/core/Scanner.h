// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"
#include "IpRange.h"
#include "ScanOptions.h"

#include <QMutex>
#include <QObject>
#include <QThreadPool>
#include <QTimer>
#include <QVector>
#include <atomic>
#include <cstdint>
#include <memory>

struct ScanControl;

class Scanner : public QObject
{
    Q_OBJECT
public:
    explicit Scanner(QObject *parent = nullptr);
    ~Scanner() override;

    bool isScanning() const { return m_scanning.load(); }
    bool isPaused() const { return m_paused.load(); }
    bool isContinuous() const { return m_continuous.load(); }
    int cycleCount() const { return m_cycleCount.load(); }
    int repeatDelayMs() const { return m_repeatDelayMs; }

    void setContinuous(bool enabled);
    void setRepeatDelayMs(int ms);
    void startScan(const QString &rangeText, const ScanOptions &options);
    void startScan(const QVector<IpRange> &ranges, const ScanOptions &options);
    void pauseScan();
    void resumeScan();
    void stopScan();

signals:
    void scanStarted(int totalHosts);
    void hostDiscovered(const HostInfo &host);
    void progressChanged(int scanned, int total);
    void scanCycleCompleted(int cycle);
    void scanFinished();
    void scanPaused();
    void scanResumed();
    void scanStopped();

private:
    void launchCycle();
    void workerFinishedOne(uint64_t scanId, const HostInfo &host);
    void stopScanInternal(bool emitSignal);

    QThreadPool m_threadPool;
    ScanOptions m_options;
    QVector<IpRange> m_activeRanges;
    QTimer m_repeatTimer;

    std::atomic<uint64_t> m_scanId{0};
    std::atomic_bool m_scanning{false};
    std::atomic_bool m_paused{false};
    std::atomic_bool m_continuous{false};
    std::atomic_bool m_waitingForNextCycle{false};
    std::atomic_int m_cycleCount{0};
    int m_repeatDelayMs = 400;

    std::shared_ptr<ScanControl> m_activeControl;

    QMutex m_statsMutex;
    int m_totalHosts = 0;
    int m_scannedHosts = 0;
    QVector<HostInfo> m_pausedPendingHosts;

    friend class ScanWorker;
};
