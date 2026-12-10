// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "IpRange.h"

#include <QHostAddress>
#include <QList>
#include <QNetworkInterface>
#include <QString>

struct LocalInterface
{
    QString id;
    QString name;
    QString friendlyName;
    QHostAddress ip;
    QHostAddress netmask;
    QHostAddress broadcast;
    QString hardwareAddress;
    bool isLoopback = false;
    bool isRunning = false;

    IpRange scanRange() const;
    QString displayText() const;
};

class NetworkInfo
{
public:
    /// Force refresh of cached local interface list
    static void refreshCache();

    /// Return all active IPv4 network interfaces
    static QList<LocalInterface> localInterfaces();

    /// Find the primary active interface (first non-loopback running interface)
    static LocalInterface primaryInterface();

    /// Return scan range strings for all active IPv4 network interfaces
    static QStringList allActiveScanRanges();

    /// Provide the combined default scan range string across all active interfaces (e.g. "192.168.1.1-254, 10.0.0.1-254")
    static QString defaultScanRange();

    /// Check if the specified IPv4 is bound to any local interface (O(1) cached)
    static bool isLocalIp(quint32 ip);

    /// Check if the specified IPv4 belongs to any directly-connected local subnet
    static bool isOnLocalSubnet(quint32 ip);

    /// Get local MAC address if available (O(1) cached)
    static QString localMacForIp(quint32 ip);

    /// Return the active network interface matching the given local subnet IP, if any
    static QNetworkInterface interfaceForSubnet(quint32 ip);
};
