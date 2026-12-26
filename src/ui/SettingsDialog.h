// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Launcher.h"
#include "ScanOptions.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QWidget>

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(const ScanOptions &options,
                            const RemoteClientPreferences &remotePrefs = Launcher::loadClientPreferences(),
                            QWidget *parent = nullptr);

    ScanOptions options() const;
    RemoteClientPreferences remoteClientPreferences() const;
    void selectTab(int index);

    static void showHelpAndAboutDialog(QWidget *parent = nullptr);

private slots:
    void onSpeedSliderChanged(int value);
    void onResetPortsClicked();

private:
    struct RemoteToolControls
    {
        RemoteProtocol protocol = RemoteProtocol::Rdp;
        QGroupBox *box = nullptr;
        QLabel *programLabel = nullptr;
        QComboBox *combo = nullptr;
        QLabel *statusLabel = nullptr;
        QWidget *customContainer = nullptr;
        QLabel *pathLabel = nullptr;
        QLineEdit *pathEdit = nullptr;
        QPushButton *browseBtn = nullptr;
        QLabel *argsLabel = nullptr;
        QLineEdit *argsEdit = nullptr;
        QVector<RemoteClientOption> presets;
        QString autoDetectedDesc;
    };

    void updateRemoteGroupStatus(RemoteToolControls &ctrl);
    RemoteClientChoice choiceFromControls(const RemoteToolControls &ctrl) const;

    ScanOptions m_options;
    RemoteClientPreferences m_remotePrefs;
    QTabWidget *m_tabs = nullptr;

    // Appearance & Language
    QComboBox *m_langCombo = nullptr;
    QComboBox *m_themeCombo = nullptr;
    QComboBox *m_styleCombo = nullptr;

    // Performance
    QSlider *m_speedSlider = nullptr;
    QSpinBox *m_threadsSpin = nullptr;
    QSpinBox *m_pingTimeoutSpin = nullptr;
    QSpinBox *m_portTimeoutSpin = nullptr;

    // Toggles & Privacy
    QCheckBox *m_notificationsCheck = nullptr;
    QCheckBox *m_persistResultsCheck = nullptr;
    QCheckBox *m_arpCheck = nullptr;
    QCheckBox *m_icmpCheck = nullptr;
    QCheckBox *m_tcpPingCheck = nullptr;
    QCheckBox *m_dnsCheck = nullptr;
    QCheckBox *m_netbiosCheck = nullptr;
    QCheckBox *m_mdnsCheck = nullptr;
    QCheckBox *m_ipv6Check = nullptr;
    QCheckBox *m_snmpCheck = nullptr;
    QCheckBox *m_portScanCheck = nullptr;
    QCheckBox *m_sharesCheck = nullptr;
    QCheckBox *m_ouiCheck = nullptr;

    // Ports
    QLineEdit *m_portsEdit = nullptr;

    // Remote Tools
    RemoteToolControls m_rdpControls;
    RemoteToolControls m_sshControls;
    RemoteToolControls m_telnetControls;
    RemoteToolControls m_vncControls;
};
