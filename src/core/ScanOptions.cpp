// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScanOptions.h"
#include "PortProbe.h"

#include <QStringList>

ScanOptions::ScanOptions()
{
    ports = PortProbe::defaultPorts();
    applySpeedLevel(4);
}

void ScanOptions::applySpeedLevel(int level)
{
    speedLevel = qBound(1, level, 5);
    switch (speedLevel) {
    case 1: // Very slow / careful
        maxThreads = 8;
        pingTimeoutMs = 1500;
        portTimeoutMs = 1000;
        break;
    case 2: // Moderate
        maxThreads = 24;
        pingTimeoutMs = 1200;
        portTimeoutMs = 800;
        break;
    case 3: // Normal
        maxThreads = 48;
        pingTimeoutMs = 900;
        portTimeoutMs = 600;
        break;
    case 4: // Fast (Default)
        maxThreads = 80;
        pingTimeoutMs = 600;
        portTimeoutMs = 400;
        break;
    case 5: // Maximum speed
        maxThreads = 128;
        pingTimeoutMs = 400;
        portTimeoutMs = 250;
        break;
    }
}

void ScanOptions::save(QSettings &settings) const
{
    settings.beginGroup(QStringLiteral("Scanner"));
    settings.setValue(QStringLiteral("speedLevel"), speedLevel);
    settings.setValue(QStringLiteral("maxThreads"), maxThreads);
    settings.setValue(QStringLiteral("pingTimeoutMs"), pingTimeoutMs);
    settings.setValue(QStringLiteral("portTimeoutMs"), portTimeoutMs);

    settings.setValue(QStringLiteral("enableArp"), enableArp);
    settings.setValue(QStringLiteral("enableIcmp"), enableIcmp);
    settings.setValue(QStringLiteral("enableTcpPing"), enableTcpPing);
    settings.setValue(QStringLiteral("enableDns"), enableDns);
    settings.setValue(QStringLiteral("enableNetBios"), enableNetBios);
    settings.setValue(QStringLiteral("enableMdns"), enableMdns);
    settings.setValue(QStringLiteral("enablePortScan"), enablePortScan);
    settings.setValue(QStringLiteral("enableShares"), enableShares);
    settings.setValue(QStringLiteral("enableOuiLookup"), enableOuiLookup);
    settings.setValue(QStringLiteral("enableSnmp"), enableSnmp);
    settings.setValue(QStringLiteral("enableIpv6"), enableIpv6);
    settings.setValue(QStringLiteral("enableNotifications"), enableNotifications);
    settings.setValue(QStringLiteral("persistScanResults"), persistScanResults);

    QStringList portStrings;
    for (quint16 p : ports)
        portStrings.append(QString::number(p));
    settings.setValue(QStringLiteral("ports"), portStrings.join(QLatin1Char(',')));
    settings.endGroup();
}

void ScanOptions::load(QSettings &settings)
{
    settings.beginGroup(QStringLiteral("Scanner"));
    speedLevel = qBound(1, settings.value(QStringLiteral("speedLevel"), speedLevel).toInt(), 5);
    maxThreads = qBound(1, settings.value(QStringLiteral("maxThreads"), maxThreads).toInt(), 256);
    pingTimeoutMs = qBound(100, settings.value(QStringLiteral("pingTimeoutMs"), pingTimeoutMs).toInt(), 10000);
    portTimeoutMs = qBound(50, settings.value(QStringLiteral("portTimeoutMs"), portTimeoutMs).toInt(), 5000);

    enableArp = settings.value(QStringLiteral("enableArp"), enableArp).toBool();
    enableIcmp = settings.value(QStringLiteral("enableIcmp"), enableIcmp).toBool();
    enableTcpPing = settings.value(QStringLiteral("enableTcpPing"), enableTcpPing).toBool();
    enableDns = settings.value(QStringLiteral("enableDns"), enableDns).toBool();
    enableNetBios = settings.value(QStringLiteral("enableNetBios"), enableNetBios).toBool();
    enableMdns = settings.value(QStringLiteral("enableMdns"), enableMdns).toBool();
    enablePortScan = settings.value(QStringLiteral("enablePortScan"), enablePortScan).toBool();
    enableShares = settings.value(QStringLiteral("enableShares"), true).toBool();
    enableOuiLookup = settings.value(QStringLiteral("enableOuiLookup"), true).toBool();
    enableSnmp = settings.value(QStringLiteral("enableSnmp"), true).toBool();
    enableIpv6 = settings.value(QStringLiteral("enableIpv6"), true).toBool();
    enableNotifications = settings.value(QStringLiteral("enableNotifications"), true).toBool();
    persistScanResults = settings.value(QStringLiteral("persistScanResults"), true).toBool();

    const QString portStr = settings.value(QStringLiteral("ports")).toString();
    if (!portStr.isEmpty()) {
        ports.clear();
        const QStringList parts = portStr.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &p : parts) {
            bool ok = false;
            const int v = p.trimmed().toInt(&ok);
            if (ok && v > 0 && v <= 65535 && !ports.contains(quint16(v)) && ports.size() < 256)
                ports.append(quint16(v));
        }
        if (ports.isEmpty())
            ports = PortProbe::defaultPorts();
    }
    settings.endGroup();
}
