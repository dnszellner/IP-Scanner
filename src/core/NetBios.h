// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

struct NetBiosInfo
{
    bool success = false;
    QString computerName;
    QString workgroup;
    QString userName;
    QString macAddress;
};

class NetBios
{
public:
    /// Query NetBIOS Node Status over UDP 137.
    /// Extracts Computer Name, Workgroup/Domain, Logged on User, and Adapter MAC.
    static NetBiosInfo query(quint32 ip, int timeoutMs = 800);

    /// Extract Computer Name, DNS Hostname, and Domain/Workgroup via unauthenticated SMB2 NTLMSSP challenge on TCP 445.
    static NetBiosInfo querySmbNtlm(quint32 ip, int timeoutMs = 450);
};
