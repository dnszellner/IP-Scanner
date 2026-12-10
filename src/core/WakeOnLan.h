// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

class WakeOnLan
{
public:
    /// Send a Wake-on-LAN magic packet to the target MAC address.
    /// Broadcasts to 255.255.255.255 and active interface subnet broadcasts on UDP `port` (default 9).
    static bool sendMagicPacket(const QString &macAddress, quint16 port = 9);
};
