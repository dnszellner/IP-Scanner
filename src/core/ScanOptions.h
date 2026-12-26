// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSettings>
#include <QVector>

struct ScanOptions
{
    int maxThreads = 64;
    int pingTimeoutMs = 800;
    int portTimeoutMs = 500;
    int speedLevel = 4; // 1 (Slow/Careful) to 5 (Maximum Speed)

    bool enableArp = true;
    bool enableIcmp = true;
    bool enableTcpPing = true;
    bool enableDns = true;
    bool enableNetBios = true;
    bool enableMdns = true;
    bool enablePortScan = true;
    bool enableShares = true;
    bool enableOuiLookup = true;
    bool enableSnmp = true;
    bool enableIpv6 = true;
    bool enableNotifications = true;
    bool persistScanResults = true;

    QVector<quint16> ports;

    ScanOptions();

    /// Adjust timeouts and thread counts based on speed slider (1 to 5)
    void applySpeedLevel(int level);

    void save(QSettings &settings) const;
    void load(QSettings &settings);
};
