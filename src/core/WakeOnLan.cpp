// SPDX-License-Identifier: GPL-3.0-or-later
#include "WakeOnLan.h"
#include "ArpResolver.h"
#include "NetworkInfo.h"

#include <QHostAddress>
#include <QStringList>
#include <QUdpSocket>
#include <cstring>

bool WakeOnLan::sendMagicPacket(const QString &macAddress, quint16 port)
{
    const QString normalized = ArpResolver::normalizeMac(macAddress);
    if (normalized.isEmpty())
        return false;

    const QStringList parts = normalized.split(QLatin1Char(':'));
    if (parts.size() != 6)
        return false;

    unsigned char macBytes[6];
    for (int i = 0; i < 6; ++i) {
        bool ok = false;
        macBytes[i] = static_cast<unsigned char>(parts[i].toUInt(&ok, 16));
        if (!ok)
            return false;
    }

    // Construct 102-byte Magic Packet: 6x 0xFF followed by 16x 6-byte MAC
    QByteArray packet;
    packet.resize(102);
    char *p = packet.data();

    memset(p, 0xFF, 6);
    for (int i = 0; i < 16; ++i) {
        memcpy(p + 6 + (i * 6), macBytes, 6);
    }

    QUdpSocket socket;
    bool anySent = false;

    // Broadcast to 255.255.255.255
    if (socket.writeDatagram(packet, QHostAddress::Broadcast, port) > 0)
        anySent = true;

    // Also broadcast to each active interface subnet broadcast
    const QList<LocalInterface> ifaces = NetworkInfo::localInterfaces();
    for (const LocalInterface &iface : ifaces) {
        if (iface.isRunning && !iface.broadcast.isNull()) {
            if (socket.writeDatagram(packet, iface.broadcast, port) > 0)
                anySent = true;
        }
    }

    return anySent;
}
