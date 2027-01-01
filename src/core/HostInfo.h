// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

QString ipToString(quint32 ip);
quint32 ipFromString(const QString &text, bool *ok = nullptr);

/// Strip ASCII/Unicode control characters, Bidi override/spoofing codepoints,
/// and enforce a maximum length on untrusted network or file strings.
QString sanitizeNetworkText(const QString &input, int maxLen = 253);

/// An open TCP service detected on a host.
struct ServiceInfo
{
    quint16 port = 0;
    QString name;   ///< e.g. "HTTP", "SSH"
    QString detail; ///< banner, HTTP title, server header ...

    bool operator==(const ServiceInfo &other) const
    {
        return port == other.port && name == other.name && detail == other.detail;
    }
    bool operator!=(const ServiceInfo &other) const { return !(*this == other); }
};

/// A shared folder, export, or printer published via SMB, NFS, FTP, or IPP.
struct ShareInfo
{
    QString name;
    QString remark;
    bool printer = false;
    QString protocol = QStringLiteral("SMB"); ///< "SMB", "NFS", "FTP", "IPP"

    bool operator==(const ShareInfo &other) const
    {
        return name == other.name && remark == other.remark
            && printer == other.printer && protocol == other.protocol;
    }
    bool operator!=(const ShareInfo &other) const { return !(*this == other); }
};

enum class HostStatus { Unknown = 0, Alive = 1, Dead = 2 };

/// Everything we learned about one IP address.
struct HostInfo
{
    quint32 ip = 0;
    HostStatus status = HostStatus::Unknown;
    int rttMs = -1;
    QString detectedBy; ///< "ICMP", "ARP", "TCP", "Local"
    bool isLocalMachine = false;

    QString hostName;    ///< best available name
    QString dnsName;
    QString netbiosName;
    QString netbiosUser;
    QString workgroup;
    QString mdnsName;

    QString mac;
    QString ipv6;          ///< primary canonical RFC 5952 IPv6 address (no %scope)
    QStringList ipv6Addresses; ///< all discovered unique IPv6 addresses, ranked best-first
    QString vendor;
    QString comment;

    QVector<ServiceInfo> services;
    QVector<ShareInfo> shares;
    QDateTime lastSeen;

    QString ipString() const { return ipToString(ip); }
    QString displayName() const;
    bool hasService(quint16 port) const;
    const ServiceInfo *service(quint16 port) const;
    bool isPrinter() const;

    QJsonObject toJson() const;
    static HostInfo fromJson(const QJsonObject &obj);
};

Q_DECLARE_METATYPE(ShareInfo)
Q_DECLARE_METATYPE(QVector<ShareInfo>)
Q_DECLARE_METATYPE(HostInfo)
