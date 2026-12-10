// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

struct MdnsInfo
{
    bool success = false;
    QString hostName;
};

class Mdns
{
public:
    /// Query mDNS reverse PTR on UDP 5353 for the target host
    static MdnsInfo query(quint32 ip, int timeoutMs = 600, bool isLocalSubnet = true);

    /// Query LLMNR reverse PTR on UDP 5355 for the target host
    static MdnsInfo queryLlmnr(quint32 ip, int timeoutMs = 400, bool isLocalSubnet = true);

    /// Query SNMPv2c sysName.0 (1.3.6.1.2.1.1.5.0) on UDP 161 ("public")
    static QString querySnmpSysName(quint32 ip, int timeoutMs = 250);
};
