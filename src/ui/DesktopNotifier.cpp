// SPDX-License-Identifier: GPL-3.0-or-later
#include "DesktopNotifier.h"
#include "AppIcons.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QStringList>
#include <QSystemTrayIcon>
#include <QVariantMap>

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(OPENIPSCANNER_HAS_QT_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

DesktopNotifier::DesktopNotifier(QObject *parent)
    : QObject(parent)
{
    m_coalesceTimer.setSingleShot(true);
    connect(&m_coalesceTimer, &QTimer::timeout, this, &DesktopNotifier::flushPending);

    m_trayHideTimer.setSingleShot(true);
    connect(&m_trayHideTimer, &QTimer::timeout, this, [this]() {
        if (m_trayIcon)
            m_trayIcon->hide();
    });
}

DesktopNotifier::~DesktopNotifier()
{
    m_coalesceTimer.stop();
    m_trayHideTimer.stop();
    if (m_trayIcon)
        m_trayIcon->hide();
}

void DesktopNotifier::onScanRangeStarted(const QString &rangeKey)
{
    if (rangeKey != m_activeRangeKey) {
        m_activeRangeKey = rangeKey;
        m_baselineCompleted = false;
        m_knownIps.clear();
        m_pendingBatch.clear();
        m_coalesceTimer.stop();
    }
}

void DesktopNotifier::onResultsCleared()
{
    m_baselineCompleted = false;
    m_knownIps.clear();
    m_pendingBatch.clear();
    m_coalesceTimer.stop();
}

void DesktopNotifier::onInitialPassCompleted(const QVector<HostInfo> &currentHosts)
{
    for (const HostInfo &host : currentHosts) {
        if (host.status == HostStatus::Alive)
            m_knownIps.insert(host.ip);
    }
    m_baselineCompleted = true;
}

void DesktopNotifier::onHostDiscovered(const HostInfo &host, bool windowMinimized)
{
    if (host.status != HostStatus::Alive)
        return;

    if (!m_baselineCompleted) {
        m_knownIps.insert(host.ip);
        return;
    }

    if (m_knownIps.contains(host.ip))
        return;

    m_knownIps.insert(host.ip);
    if (!m_enabled || !windowMinimized)
        return;

    m_pendingBatch.append(host);
    if (m_coalesceMs <= 0) {
        flushPending();
    } else if (!m_coalesceTimer.isActive()) {
        m_coalesceTimer.start(m_coalesceMs);
    }
}

void DesktopNotifier::onWindowRestored()
{
    m_coalesceTimer.stop();
    m_pendingBatch.clear();
    m_trayHideTimer.stop();
    if (m_trayIcon)
        m_trayIcon->hide();
}

void DesktopNotifier::setCoalesceDelayMs(int ms)
{
    m_coalesceMs = qMax(0, ms);
}

void DesktopNotifier::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!m_enabled) {
        m_coalesceTimer.stop();
        m_pendingBatch.clear();
        m_trayHideTimer.stop();
        if (m_trayIcon)
            m_trayIcon->hide();
    }
}

void DesktopNotifier::setSystemDeliveryEnabled(bool enabled)
{
    m_systemDeliveryEnabled = enabled;
}

QString DesktopNotifier::formatDeviceLabel(const HostInfo &host)
{
    const QString ipStr = host.ipString();
    const QString name = host.displayName().trimmed();
    if (!name.isEmpty() && name != ipStr)
        return QStringLiteral("%1 (%2)").arg(name, ipStr);

    const QString vendor = host.vendor.trimmed();
    if (!vendor.isEmpty())
        return QStringLiteral("%1 (%2)").arg(ipStr, vendor);

    return ipStr;
}

QPair<QString, QString> DesktopNotifier::formatNotification(const QVector<HostInfo> &devices)
{
    const int count = devices.size();
    if (count <= 0)
        return {};

    if (count == 1) {
        return {tr("Device Found"),
                tr("New device: %1").arg(formatDeviceLabel(devices.at(0)))};
    }

    const QString title = tr("Device Found (%1)").arg(count);
    if (count <= 3) {
        QStringList labels;
        labels.reserve(count);
        for (const HostInfo &host : devices)
            labels.append(formatDeviceLabel(host));
        return {title, tr("%1 new devices: %2").arg(count).arg(labels.join(QStringLiteral(", ")))};
    }

    const QString summary = tr("%1, %2 and %3 more")
                                .arg(formatDeviceLabel(devices.at(0)),
                                     formatDeviceLabel(devices.at(1)))
                                .arg(count - 2);
    return {title, tr("%1 new devices: %2").arg(count).arg(summary)};
}

void DesktopNotifier::flushPending()
{
    if (m_pendingBatch.isEmpty())
        return;

    const QVector<HostInfo> batch = std::move(m_pendingBatch);
    m_pendingBatch.clear();

    const QPair<QString, QString> content = formatNotification(batch);
    if (content.first.isEmpty())
        return;

    emit notificationDispatched(content.first, content.second);

    if (m_systemDeliveryEnabled)
        dispatchNativeNotification(content.first, content.second);
}

void DesktopNotifier::onPortalActionInvoked(const QString &id, const QString &action, const QVariantList &parameter)
{
    Q_UNUSED(parameter);
    if (id.startsWith(QLatin1String("device-found-")) && action == QLatin1String("activate"))
        emit activateRequested();
}

void DesktopNotifier::onFreedesktopActionInvoked(uint id, const QString &actionKey)
{
    if (m_activeFdoIds.contains(id) && actionKey == QLatin1String("default"))
        emit activateRequested();
}

void DesktopNotifier::dispatchNativeNotification(const QString &title, const QString &body)
{
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(OPENIPSCANNER_HAS_QT_DBUS)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        const bool isFlatpak = QFileInfo::exists(QStringLiteral("/.flatpak-info"));
        if (isFlatpak) {
            if (!m_portalConnected) {
                m_portalConnected = bus.connect(
                    QStringLiteral("org.freedesktop.portal.Desktop"),
                    QStringLiteral("/org/freedesktop/portal/desktop"),
                    QStringLiteral("org.freedesktop.portal.Notification"),
                    QStringLiteral("ActionInvoked"),
                    this,
                    SLOT(onPortalActionInvoked(QString, QString, QVariantList)));
            }

            QVariantMap payload;
            payload.insert(QStringLiteral("title"), title);
            payload.insert(QStringLiteral("body"), body);
            payload.insert(QStringLiteral("category"), QStringLiteral("device.added"));
            payload.insert(QStringLiteral("priority"), QStringLiteral("normal"));
            payload.insert(QStringLiteral("default-action"), QStringLiteral("activate"));

            QDBusMessage msg = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.portal.Desktop"),
                QStringLiteral("/org/freedesktop/portal/desktop"),
                QStringLiteral("org.freedesktop.portal.Notification"),
                QStringLiteral("AddNotification"));
            msg << QStringLiteral("device-found-%1").arg(++m_portalSeq) << payload;

            QDBusPendingCall pending = bus.asyncCall(msg, 2000);
            auto *watcher = new QDBusPendingCallWatcher(pending, this);
            connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, title, body](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                const QDBusPendingReply<> reply(*w);
                if (reply.isError())
                    showTrayNotification(title, body);
            });
            return;
        }

        if (!m_fdoConnected) {
            m_fdoConnected = bus.connect(
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("/org/freedesktop/Notifications"),
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("ActionInvoked"),
                this,
                SLOT(onFreedesktopActionInvoked(uint, QString)));
        }

        QVariantMap hints;
        const QString desktopFile = QGuiApplication::desktopFileName();
        if (!desktopFile.isEmpty())
            hints.insert(QStringLiteral("desktop-entry"), desktopFile);
        hints.insert(QStringLiteral("category"), QStringLiteral("device.added"));
        hints.insert(QStringLiteral("x-kde-eventname"), QStringLiteral("deviceFound"));
        hints.insert(QStringLiteral("x-kde-display-appname"), QStringLiteral("OpenIPScanner"));
        hints.insert(QStringLiteral("urgency"), QVariant::fromValue<uchar>(1));

        const QStringList actions = {QStringLiteral("default"), tr("Show OpenIPScanner")};

        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("Notify"));
        msg << QStringLiteral("OpenIPScanner")
            << quint32(0)
            << QStringLiteral("org.openipscanner.OpenIPScanner")
            << title
            << body
            << actions
            << hints
            << -1;

        QDBusPendingCall pending = bus.asyncCall(msg, 2000);
        auto *watcher = new QDBusPendingCallWatcher(pending, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, title, body](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusPendingReply<uint> reply(*w);
            if (reply.isValid()) {
                if (m_activeFdoIds.size() > 64)
                    m_activeFdoIds.clear();
                m_activeFdoIds.insert(reply.value());
            } else {
                showTrayNotification(title, body);
            }
        });
        return;
    }
#endif
    showTrayNotification(title, body);
}

void DesktopNotifier::ensureTrayIcon()
{
    if (m_trayIcon)
        return;

    m_trayIcon = new QSystemTrayIcon(AppIcons::appWindowIcon(), this);
    m_trayIcon->setToolTip(QStringLiteral("OpenIPScanner"));
    connect(m_trayIcon, &QSystemTrayIcon::messageClicked, this, &DesktopNotifier::activateRequested);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            emit activateRequested();
    });
}

void DesktopNotifier::showTrayNotification(const QString &title, const QString &body)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;

    ensureTrayIcon();
    if (!m_trayIcon->isVisible())
        m_trayIcon->show();

    m_trayIcon->showMessage(title, body, AppIcons::appWindowIcon(), 8000);
    m_trayHideTimer.start(15000);
}
