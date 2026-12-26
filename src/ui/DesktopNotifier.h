// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QObject>
#include <QPair>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class QSystemTrayIcon;

class DesktopNotifier : public QObject
{
    Q_OBJECT
public:
    explicit DesktopNotifier(QObject *parent = nullptr);
    ~DesktopNotifier() override;

    void onScanRangeStarted(const QString &rangeKey);
    void onResultsCleared();
    void onInitialPassCompleted(const QVector<HostInfo> &currentHosts);
    void onHostDiscovered(const HostInfo &host, bool windowMinimized);
    void onWindowRestored();

    void setCoalesceDelayMs(int ms);
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    void setSystemDeliveryEnabled(bool enabled);

    static QString formatDeviceLabel(const HostInfo &host);
    static QPair<QString, QString> formatNotification(const QVector<HostInfo> &devices);

signals:
    void activateRequested();
    void notificationDispatched(const QString &title, const QString &body);

private slots:
    void flushPending();
    void onPortalActionInvoked(const QString &id, const QString &action, const QVariantList &parameter);
    void onFreedesktopActionInvoked(uint id, const QString &actionKey);

private:
    void dispatchNativeNotification(const QString &title, const QString &body);
    bool showWindowsToast(const QString &title, const QString &body);
    void showTrayNotification(const QString &title, const QString &body);
    void ensureTrayIcon();

    QString m_activeRangeKey;
    QSet<quint32> m_knownIps;
    bool m_baselineCompleted = false;

    QVector<HostInfo> m_pendingBatch;
    QTimer m_coalesceTimer;
    int m_coalesceMs = 1500;
    bool m_enabled = true;
    bool m_systemDeliveryEnabled = true;

    QSystemTrayIcon *m_trayIcon = nullptr;

    QSet<quint32> m_activeFdoIds;
    quint64 m_portalSeq = 0;
    bool m_portalConnected = false;
    bool m_fdoConnected = false;
};
