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

    /// Enumerate exported NFS directories via ONC-RPC portmapper (111) + MOUNT EXPORT.
    static QVector<ShareInfo> enumerateNfsExports(quint32 ip,
                                                  int timeoutMs = 1000,
                                                  const std::atomic_bool *cancelFlag = nullptr);

    /// Parse a raw ONC-RPC MOUNT EXPORT reply payload (without TCP record-marking header).
    static QVector<ShareInfo> parseNfsExportReply(const QByteArray &xdrPayload);

    /// Enumerate top-level directories exposed via anonymous FTP login (MLSD, fallback NLST).
    static QVector<ShareInfo> enumerateFtpDirectories(quint32 ip,
                                                      quint16 port = 21,
                                                      int timeoutMs = 1000,
                                                      const std::atomic_bool *cancelFlag = nullptr);

    /// Parse an FTP MLSD or NLST directory listing into ShareInfo entries.
    static QVector<ShareInfo> parseFtpDirectoryListing(const QByteArray &listing, bool isMlsd);

    /// Enumerate printers / print-server queues via binary IPP (RFC 8010/8011) on port 631.
    static QVector<ShareInfo> enumerateIppPrinters(quint32 ip,
                                                   quint16 port = 631,
                                                   int timeoutMs = 1000,
                                                   const std::atomic_bool *cancelFlag = nullptr);

    /// Parse a binary IPP response body (CUPS-Get-Printers or Get-Printer-Attributes).
    static QVector<ShareInfo> parseIppPrintersResponse(const QByteArray &ippBody);
};
