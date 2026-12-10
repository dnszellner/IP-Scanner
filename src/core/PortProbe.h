// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QVector>
#include <atomic>

class PortProbe
{
public:
    /// Default TCP ports scanned during host discovery
    static QVector<quint16> defaultPorts();

    /// Human-friendly name for standard ports
    static QString serviceNameForPort(quint16 port);

    /// Probe a single port and optionally grab banner/title (info.port == 0 if closed)
    static ServiceInfo probePort(quint32 ip, quint16 port, int timeoutMs = 500, bool grabBanner = true);

    /// Probe a list of ports concurrently for a host
    static QVector<ServiceInfo> probePorts(quint32 ip,
                                           const QVector<quint16> &ports,
                                           int timeoutMs = 500,
                                           const std::atomic_bool *cancelFlag = nullptr);

    /// Connect to a TLS/RDP port (e.g. 443, 8443, 3389) and extract a hostname from the peer certificate's CN or SAN.
    static QString queryTlsHostName(quint32 ip, quint16 port, int timeoutMs = 450);
};
