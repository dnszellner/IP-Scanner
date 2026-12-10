// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVector>

struct PingResult
{
    bool alive = false;
    int rttMs = -1;
    QString method; ///< "ICMP", "TCP", "Local"
    QString error;
};

class Pinger
{
public:
    /// Attempt ICMP ping (using IcmpSendEcho on Windows, ping binary or socket on Linux)
    static PingResult pingIcmp(quint32 ip, int timeoutMs = 800);

    /// Fallback TCP ping: attempts to connect to a set of quick response ports (80, 443, 445, 139, 22, 3389)
    static PingResult pingTcp(quint32 ip, const QVector<quint16> &ports = {445, 139, 80, 443, 22, 3389}, int timeoutMs = 600);

    /// Combined ping: tries ICMP first, falls back to TCP ping if ICMP fails/times out
    static PingResult ping(quint32 ip, int timeoutMs = 800, bool fallbackTcp = true);
};
