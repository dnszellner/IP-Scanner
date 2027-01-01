// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QProcessEnvironment>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVector>

enum class RemoteProtocol
{
    Rdp,
    Ssh,
    Telnet,
    Vnc
};

struct RemoteClientOption
{
    QString id;
    QString displayName;
    QString detectedPath;
    bool installed = false;
};

struct RemoteClientChoice
{
    QString clientId = QStringLiteral("auto");
    QString customPath;
    QString customArgs;

    bool operator==(const RemoteClientChoice &o) const
    {
        return clientId == o.clientId && customPath == o.customPath && customArgs == o.customArgs;
    }
    bool operator!=(const RemoteClientChoice &o) const { return !(*this == o); }
};

struct RemoteClientPreferences
{
    RemoteClientChoice rdp;
    RemoteClientChoice ssh;
    RemoteClientChoice telnet;
    RemoteClientChoice vnc;

    void save(QSettings &settings) const;
    void load(QSettings &settings);

    bool operator==(const RemoteClientPreferences &o) const
    {
        return rdp == o.rdp && ssh == o.ssh && telnet == o.telnet && vnc == o.vnc;
    }
    bool operator!=(const RemoteClientPreferences &o) const { return !(*this == o); }
};

class Launcher
{
public:
    static RemoteClientPreferences loadClientPreferences();
    static void saveClientPreferences(const RemoteClientPreferences &prefs);
    static QVector<RemoteClientOption> availableClients(RemoteProtocol protocol);
    static QString resolveAutoClientDescription(RemoteProtocol protocol);
    static QString resolveCustomExecutable(const QString &pathOrCommand);
    static QStringList buildCustomArguments(RemoteProtocol protocol,
                                            const QString &programPath,
                                            const QString &customArgsTemplate,
                                            quint32 ip,
                                            quint16 port,
                                            const QString &user = QString());

    static QProcessEnvironment sanitizeLinuxChildEnvironment(const QProcessEnvironment &env);
    static QStringList buildLinuxTerminalArguments(const QString &terminalName,
                                                   const QStringList &baseArgs,
                                                   const QString &execArgHint,
                                                   const QStringList &command);
    static QStringList parseDesktopExecLine(const QString &execValue);

    static bool exploreShares(quint32 ip, const QString &shareName = QString());
    static bool openShare(quint32 ip, const ShareInfo &share);
    static bool openHttp(quint32 ip, quint16 port = 80);
    static bool openHttps(quint32 ip, quint16 port = 443);
    static bool openFtp(quint32 ip, quint16 port = 21);
    static bool launchRdp(quint32 ip, quint16 port = 3389);
    static bool launchSsh(quint32 ip, quint16 port = 22, const QString &user = QString());
    static bool launchTelnet(quint32 ip, quint16 port = 23);
    static bool launchVnc(quint32 ip, quint16 port = 5900);

    static bool launchPingTerminal(quint32 ip);
    static bool launchPingLogTerminal(quint32 ip, const QString &hostName = QString());
    static bool launchTracerouteTerminal(quint32 ip);
};
