// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QVector>
#include <atomic>

class Shares
{
public:
    /// Enumerate SMB shares (disks, printers, public folders) on a remote host.
    /// On Windows: uses NetShareEnum (netapi32) with bounded timeout & cancellation.
    /// On Linux: uses smbclient CLI if available.
    static QVector<ShareInfo> enumerateShares(quint32 ip,
                                            const QString &hostName = QString(),
                                            int timeoutMs = 1500,
                                            const std::atomic_bool *cancelFlag = nullptr);
};
