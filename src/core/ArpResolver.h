// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

struct ArpResult
{
    bool success = false;
    QString mac;       ///< "00:11:22:33:44:55"
    quint32 ip = 0;
};

class ArpResolver
{
public:
    /// Resolve MAC address for an IPv4.
    /// On Windows uses SendARP (fast and works even if ICMP ping is blocked by firewall).
    /// On Linux parses /proc/net/arp (with a short cache unless forceRefresh is true) and falls back to `ip neigh`.
    static ArpResult resolve(quint32 ip, bool forceRefresh = false);

    /// Format a 6-byte buffer to "AA:BB:CC:DD:EE:FF"
    static QString formatMac(const unsigned char *bytes, int len = 6);

    /// Normalize any MAC string format (e.g. "aa-bb-cc-dd-ee-ff" -> "AA:BB:CC:DD:EE:FF")
    static QString normalizeMac(const QString &rawMac);
};
