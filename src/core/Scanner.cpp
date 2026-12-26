// SPDX-License-Identifier: GPL-3.0-or-later
#include "Scanner.h"
#include "HostProber.h"
#include "Ipv6Resolver.h"
#include "NetworkInfo.h"
#include "OuiDatabase.h"

#include <QMetaObject>
#include <QMutexLocker>
#include <QPointer>
#include <QRunnable>
#include <QWaitCondition>
#include <utility>

struct ScanControl
{
    uint64_t scanId = 0;
    ScanOptions options;
    QVector<quint32> hosts;
    std::atomic<int> nextIndex{0};
    std::atomic_bool cancelled{false};
    std::atomic_bool paused{false};
    QMutex pauseMutex;
    QWaitCondition pauseCond;

    QMutex receiverMutex;
    Scanner *scanner = nullptr;

    void checkPause()
    {
        if (!paused.load(std::memory_order_acquire))
            return;

        QMutexLocker locker(&pauseMutex);
        while (paused.load(std::memory_order_acquire) && !cancelled.load(std::memory_order_acquire)) {
            pauseCond.wait(&pauseMutex, 200);
        }
    }

    void setPaused(bool value)
    {
        QMutexLocker locker(&pauseMutex);
        paused.store(value, std::memory_order_release);
        if (!value)
            pauseCond.wakeAll();
    }

    void cancel()
    {
        QMutexLocker locker(&pauseMutex);
        cancelled.store(true, std::memory_order_release);
        paused.store(false, std::memory_order_release);
        pauseCond.wakeAll();
    }
};

class ScanWorker : public QRunnable
{
public:
    explicit ScanWorker(std::shared_ptr<ScanControl> control)
        : m_control(std::move(control))
    {
        setAutoDelete(true);
    }

    void run() override
    {
        const std::shared_ptr<ScanControl> &ctrl = m_control;
        while (!ctrl->cancelled.load(std::memory_order_acquire)) {
            ctrl->checkPause();
            if (ctrl->cancelled.load(std::memory_order_acquire))
                break;

            const int idx = ctrl->nextIndex.fetch_add(1, std::memory_order_relaxed);
            if (idx >= ctrl->hosts.size())
                break;

            const quint32 ip = ctrl->hosts.at(idx);
            const HostInfo host = HostProber::probe(
                ip,
                ctrl->options,
                &ctrl->cancelled,
                [&ctrl]() { ctrl->checkPause(); });

            ctrl->checkPause();
            if (ctrl->cancelled.load(std::memory_order_acquire))
                break;

            QMutexLocker locker(&ctrl->receiverMutex);
            if (!ctrl->scanner || ctrl->cancelled.load(std::memory_order_acquire))
                break;

            const uint64_t id = ctrl->scanId;
            QPointer<Scanner> safeScanner(ctrl->scanner);
            QMetaObject::invokeMethod(ctrl->scanner, [safeScanner, id, host]() {
                if (safeScanner)
                    safeScanner->workerFinishedOne(id, host);
            }, Qt::QueuedConnection);
        }
    }

private:
    std::shared_ptr<ScanControl> m_control;
};

Scanner::Scanner(QObject *parent)
    : QObject(parent)
{
    m_threadPool.setMaxThreadCount(64);
    m_repeatTimer.setSingleShot(true);
    connect(&m_repeatTimer, &QTimer::timeout, this, [this]() {
        if (!m_scanning.load() || m_paused.load() || !m_waitingForNextCycle.load())
            return;
        m_waitingForNextCycle.store(false);
        if (m_continuous.load()) {
            launchCycle();
        } else {
            m_scanning.store(false);
            emit scanFinished();
        }
    });
}

Scanner::~Scanner()
{
    stopScanInternal(false);
    m_threadPool.waitForDone(500);
}

void Scanner::setRepeatDelayMs(int ms)
{
    m_repeatDelayMs = qMax(0, ms);
}

void Scanner::setContinuous(bool enabled)
{
    m_continuous.store(enabled);
    if (!enabled && m_waitingForNextCycle.load()) {
        m_repeatTimer.stop();
        m_waitingForNextCycle.store(false);
        m_paused.store(false);
        m_activeControl.reset();
        if (m_scanning.exchange(false))
            emit scanFinished();
    }
}

void Scanner::startScan(const QString &rangeText, const ScanOptions &options)
{
    const QVector<IpRange> ranges = IpRange::parseMultiple(rangeText);
    startScan(ranges, options);
}

void Scanner::startScan(const QVector<IpRange> &ranges, const ScanOptions &options)
{
    if (m_scanning.load())
        stopScan();

    NetworkInfo::refreshCache();
    if (options.enableOuiLookup)
        (void)OuiDatabase::instance();

    m_options = options;
    m_activeRanges = ranges;
    m_cycleCount.store(0);
    m_waitingForNextCycle.store(false);
    m_repeatTimer.stop();

    const int workerThreads = qMax(1, options.maxThreads);
    m_threadPool.setMaxThreadCount(workerThreads);

    const QVector<quint32> hosts = IpRange::expand(m_activeRanges);
    if (hosts.isEmpty()) {
        emit scanFinished();
        return;
    }

    launchCycle();
}

void Scanner::launchCycle()
{
    const QVector<quint32> hosts = IpRange::expand(m_activeRanges);
    if (hosts.isEmpty()) {
        m_waitingForNextCycle.store(false);
        m_scanning.store(false);
        emit scanFinished();
        return;
    }

    const int workerThreads = qMax(1, m_options.maxThreads);
    m_threadPool.setMaxThreadCount(workerThreads);

    if (m_options.enableIpv6)
        Ipv6Resolver::invalidateCache();

    const uint64_t currentId = ++m_scanId;
    ++m_cycleCount;
    m_waitingForNextCycle.store(false);
    m_paused.store(false);
    m_scanning.store(true);

    auto control = std::make_shared<ScanControl>();
    control->scanId = currentId;
    control->options = m_options;
    control->hosts = hosts;
    control->scanner = this;
    m_activeControl = control;

    {
        QMutexLocker locker(&m_statsMutex);
        m_totalHosts = hosts.size();
        m_scannedHosts = 0;
        m_pausedPendingHosts.clear();
    }

    emit scanStarted(m_totalHosts);

    if (m_scanId.load() != currentId || control->cancelled.load(std::memory_order_acquire))
        return;

    const int workerCount = qMin(workerThreads, hosts.size());
    for (int i = 0; i < workerCount; ++i) {
        if (control->cancelled.load(std::memory_order_acquire) || m_scanId.load() != currentId)
            break;
        m_threadPool.start(new ScanWorker(control));
    }
}

void Scanner::pauseScan()
{
    if (!m_scanning.load() || m_paused.load())
        return;

    if (m_waitingForNextCycle.load()) {
        m_repeatTimer.stop();
        m_paused.store(true);
        emit scanPaused();
        return;
    }

    if (!m_activeControl)
        return;

    m_paused.store(true);
    m_activeControl->setPaused(true);
    emit scanPaused();
}

void Scanner::resumeScan()
{
    if (!m_scanning.load() || !m_paused.load())
        return;

    if (m_waitingForNextCycle.load()) {
        m_paused.store(false);
        emit scanResumed();
        if (m_continuous.load()) {
            m_repeatTimer.start(m_repeatDelayMs);
        } else {
            m_waitingForNextCycle.store(false);
            m_scanning.store(false);
            emit scanFinished();
        }
        return;
    }

    if (!m_activeControl)
        return;

    m_paused.store(false);
    m_activeControl->setPaused(false);
    emit scanResumed();

    QVector<HostInfo> pending;
    pending.swap(m_pausedPendingHosts);
    const uint64_t currentId = m_scanId.load();
    for (int i = 0; i < pending.size(); ++i) {
        if (!m_scanning.load() || m_paused.load() || !m_activeControl || m_activeControl->cancelled.load()) {
            if (m_scanning.load() && m_paused.load() && m_scanId.load() == currentId) {
                QVector<HostInfo> remaining = pending.mid(i);
                remaining.append(m_pausedPendingHosts);
                m_pausedPendingHosts = std::move(remaining);
            }
            break;
        }
        workerFinishedOne(currentId, pending.at(i));
    }
}

void Scanner::stopScan()
{
    stopScanInternal(true);
}

void Scanner::stopScanInternal(bool emitSignal)
{
    m_repeatTimer.stop();
    m_waitingForNextCycle.store(false);

    const std::shared_ptr<ScanControl> ctrl = m_activeControl;
    if (ctrl) {
        ctrl->cancel();
        QMutexLocker locker(&ctrl->receiverMutex);
        ctrl->scanner = nullptr;
    }

    if (!m_scanning.load()) {
        m_activeControl.reset();
        return;
    }

    ++m_scanId;
    m_paused.store(false);
    m_pausedPendingHosts.clear();
    m_activeControl.reset();
    m_activeRanges.clear();

    m_threadPool.clear();

    m_scanning.store(false);
    if (emitSignal)
        emit scanStopped();
}

void Scanner::workerFinishedOne(uint64_t scanId, const HostInfo &host)
{
    if (!m_scanning.load() || m_scanId.load() != scanId || !m_activeControl || m_activeControl->cancelled.load())
        return;

    if (m_paused.load()) {
        m_pausedPendingHosts.append(host);
        return;
    }

    int scanned = 0;
    int total = 0;
    {
        QMutexLocker locker(&m_statsMutex);
        m_scannedHosts++;
        scanned = m_scannedHosts;
        total = m_totalHosts;
    }

    emit hostDiscovered(host);
    emit progressChanged(scanned, total);

    if (scanned >= total) {
        m_activeControl.reset();
        const int completedCycle = m_cycleCount.load();
        emit scanCycleCompleted(completedCycle);
        if (!m_scanning.load() || m_scanId.load() != scanId)
            return;

        if (m_continuous.load()) {
            m_waitingForNextCycle.store(true);
            if (!m_paused.load())
                m_repeatTimer.start(m_repeatDelayMs);
        } else {
            m_scanning.store(false);
            emit scanFinished();
        }
    }
}
