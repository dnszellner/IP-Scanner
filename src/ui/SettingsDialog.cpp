// SPDX-License-Identifier: GPL-3.0-or-later
#include "SettingsDialog.h"
#include "AppIcons.h"
#include "LanguageManager.h"
#include "PortProbe.h"
#include "ThemeManager.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>

static void showResourceDocumentDialog(QWidget *parent, const QString &title, const QString &resourcePath)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setWindowIcon(AppIcons::dialogWindowIcon(QStringLiteral("text-x-generic"), AppIcons::license()));
    dlg.resize(680, 520);

    auto *layout = new QVBoxLayout(&dlg);
    auto *viewer = new QPlainTextEdit(&dlg);
    viewer->setReadOnly(true);
    viewer->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    viewer->setAccessibleName(title);
    viewer->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    QFile f(resourcePath);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&f);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        in.setEncoding(QStringConverter::Utf8);
#else
        in.setCodec("UTF-8");
#endif
        viewer->setPlainText(in.readAll());
    } else {
        viewer->setPlainText(SettingsDialog::tr("Unable to load embedded license resource: %1").arg(resourcePath));
    }

    layout->addWidget(viewer, 1);
    auto *closeBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    if (auto *closeBtn = closeBox->button(QDialogButtonBox::Close))
        closeBtn->setText(SettingsDialog::tr("Close"));
    QObject::connect(closeBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(closeBox);

    dlg.exec();
}

void SettingsDialog::showHelpAndAboutDialog(QWidget *parent)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(tr("Help & About OpenIPScanner"));
    dlg.setWindowIcon(AppIcons::dialogWindowIcon(QStringLiteral("help-about"), AppIcons::info()));
    dlg.resize(640, 600);

    auto *outerLayout = new QVBoxLayout(&dlg);

    auto *aboutHeader = new QHBoxLayout();
    auto *logoLabel = new QLabel(&dlg);
    logoLabel->setPixmap(AppIcons::appIcon().pixmap(56, 56));
    logoLabel->setFixedSize(64, 64);
    aboutHeader->addWidget(logoLabel);

    const QString homepage = QStringLiteral(APP_HOMEPAGE).toHtmlEscaped();
    auto *titleLabel = new QLabel(
        QStringLiteral("<h2>OpenIPScanner %1</h2>").arg(QStringLiteral(APP_VERSION).toHtmlEscaped())
        + tr("<p>Network scanner for Windows &amp; Linux.<br>"
             "Copyright &copy; 2026 Open IP Scanner Contributors &mdash; "
             "<a href=\"%1\">github.com/dnszellner/IP-Scanner</a></p>").arg(homepage),
        &dlg);
    titleLabel->setWordWrap(true);
    titleLabel->setOpenExternalLinks(true);
    titleLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
    aboutHeader->addWidget(titleLabel, 1);
    outerLayout->addLayout(aboutHeader);

    auto *licenseBtnsLayout = new QHBoxLayout();
    auto *viewGplBtn = new QPushButton(AppIcons::license(), tr("View License..."), &dlg);
    auto *viewNoticesBtn = new QPushButton(AppIcons::copy(), tr("Third-Party Notices..."), &dlg);
    auto *aboutQtBtn = new QPushButton(AppIcons::qtLogo(), tr("About Qt..."), &dlg);
    viewGplBtn->setAutoDefault(false);
    viewGplBtn->setDefault(false);
    viewNoticesBtn->setAutoDefault(false);
    viewNoticesBtn->setDefault(false);
    aboutQtBtn->setAutoDefault(false);
    aboutQtBtn->setDefault(false);

    QObject::connect(viewGplBtn, &QPushButton::clicked, &dlg, [&dlg]() {
        showResourceDocumentDialog(&dlg, tr("GNU General Public License v3.0 (LICENSE)"), QStringLiteral(":/LICENSE"));
    });
    QObject::connect(viewNoticesBtn, &QPushButton::clicked, &dlg, [&dlg]() {
        showResourceDocumentDialog(&dlg, tr("Third-Party Notices & Licenses"), QStringLiteral(":/THIRD_PARTY_NOTICES.md"));
    });
    QObject::connect(aboutQtBtn, &QPushButton::clicked, qApp, &QApplication::aboutQt);

    licenseBtnsLayout->addWidget(viewGplBtn);
    licenseBtnsLayout->addWidget(viewNoticesBtn);
    licenseBtnsLayout->addWidget(aboutQtBtn);
    outerLayout->addLayout(licenseBtnsLayout);

    auto *scroll = new QScrollArea(&dlg);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);

    auto *scrollContent = new QWidget(scroll);
    scrollContent->setAutoFillBackground(false);
    auto *helpLayout = new QVBoxLayout(scrollContent);
    helpLayout->setContentsMargins(0, 4, 4, 0);

    auto *helpBox = new QGroupBox(tr("Quick Guide && Features"), scrollContent);
    auto *helpBoxLayout = new QVBoxLayout(helpBox);
    auto *helpText = new QLabel(
        tr(
            "<b>Supported IP Range Formats:</b>"
            "<ul>"
            "  <li><b>Octet Range:</b> <code>192.168.1.1-254</code></li>"
            "  <li><b>Full Range:</b> <code>192.168.1.1-192.168.2.254</code></li>"
            "  <li><b>CIDR Subnet:</b> <code>192.168.1.0/24</code></li>"
            "  <li><b>Multiple Ranges:</b> <code>192.168.1.1-50, 10.0.0.1-20</code></li>"
            "</ul>"
            "<b>Capabilities &amp; Shortcuts:</b>"
            "<ul>"
            "  <li><b>Ctrl+Enter:</b> Start / Stop Scan</li>"
            "  <li><b>F1:</b> Open Help &amp; About</li>"
            "  <li><b>Double-Click Service / Host:</b> Launch HTTP, HTTPS, FTP, Shared Folders, RDP, SSH, Telnet, or VNC (or expand host details)</li>"
            "  <li><b>Right-Click Host:</b> Context menu for Remote Desktop, SSH, Telnet, VNC, Wake-on-LAN, Remote Shutdown, Live Ping/Traceroute, Favorites &amp; Comments</li>"
            "</ul>"
        ),
        helpBox);
    helpText->setWordWrap(true);
    helpText->setTextFormat(Qt::RichText);
    helpText->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    helpBoxLayout->addWidget(helpText);
    helpLayout->addWidget(helpBox);

    auto *licenseBox = new QGroupBox(tr("License, Disclaimer && Notices"), scrollContent);
    auto *licenseLayout = new QVBoxLayout(licenseBox);
    auto *licenseText = new QLabel(
        tr(
            "<p>Licensed under the <b>GNU General Public License v3.0 or later (GPLv3+)</b>.</p>"
            "<p><b>Disclaimer (No Warranty &amp; No Liability):</b> This software, its documentation, and all scan results or displayed information are provided &quot;as is&quot;, without warranty of any kind and without guarantee of accuracy or completeness. The author and contributors assume no liability whatsoever for any damages, data loss, network disruptions, or legal consequences arising from the use or misuse of this software. Use is entirely at your own risk.</p>"
            "<p><b>Authorized &amp; Lawful Use Only:</b> OpenIPScanner is intended strictly for legitimate network administration and diagnostics on networks you own or are explicitly authorized to scan. Using this software for hacking, unauthorized scanning or access, or any illegal activity is strictly prohibited.</p>"
            "<p><b>Third-Party Components:</b></p>"
            "<ul>"
            "  <li><b>Qt Toolkit</b> &mdash; Copyright &copy; The Qt Company Ltd. and contributors (LGPLv3 / GPLv3).</li>"
            "  <li><b>IEEE OUI Registry &amp; Wireshark <code>manuf</code></b> &mdash; Copyright &copy; Gerald Combs and contributors (GPLv2+).</li>"
            "  <li><b>AppImageKit</b> &mdash; Copyright &copy; Simon Peter and contributors (MIT License).</li>"
            "</ul>"
        ),
        licenseBox);
    licenseText->setWordWrap(true);
    licenseText->setTextFormat(Qt::RichText);
    licenseText->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    licenseLayout->addWidget(licenseText);

    helpLayout->addWidget(licenseBox);
    helpLayout->addStretch();

    scroll->setWidget(scrollContent);
    outerLayout->addWidget(scroll, 1);

    auto *closeBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    if (auto *closeBtn = closeBox->button(QDialogButtonBox::Close))
        closeBtn->setText(tr("Close"));
    QObject::connect(closeBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    outerLayout->addWidget(closeBox);

    dlg.exec();
}

static QString displayNameForRemoteOption(const RemoteClientOption &opt)
{
    if (opt.id == QLatin1String("openssh"))
        return SettingsDialog::tr("OpenSSH (System Terminal)");
    if (opt.id == QLatin1String("telnet-terminal"))
        return SettingsDialog::tr("Telnet (System Terminal)");
    return opt.displayName;
}

SettingsDialog::SettingsDialog(const ScanOptions &options,
                               const RemoteClientPreferences &remotePrefs,
                               QWidget *parent)
    : QDialog(parent), m_options(options), m_remotePrefs(remotePrefs)
{
    setWindowTitle(tr("Options"));
    setWindowIcon(AppIcons::dialogWindowIcon(QStringLiteral("configure"), AppIcons::settings()));
    QSize targetSize(640, 600);
    if (QScreen *screen = parent ? parent->screen() : QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        targetSize.setWidth(qMin(targetSize.width(), qMax(420, avail.width() - 40)));
        targetSize.setHeight(qMin(targetSize.height(), qMax(360, avail.height() - 60)));
    }
    resize(targetSize);

    const LanguageMode initialLang = LanguageManager::instance().languageMode();
    const ThemeMode initialTheme = ThemeManager::instance().themeMode();
    const StyleMode initialStyle = ThemeManager::instance().styleMode();

    auto *mainLayout = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);

    // Tab 1: General
    auto *perfScroll = new QScrollArea(this);
    perfScroll->setWidgetResizable(true);
    perfScroll->setFrameShape(QFrame::NoFrame);
    perfScroll->viewport()->setAutoFillBackground(false);

    auto *perfWidget = new QWidget(perfScroll);
    perfWidget->setAutoFillBackground(false);
    auto *perfLayout = new QVBoxLayout(perfWidget);
    perfLayout->setSpacing(8);

    auto *appearanceBox = new QGroupBox(tr("Appearance && Theme"), perfWidget);
    auto *appearanceForm = new QFormLayout(appearanceBox);

    m_langCombo = new QComboBox(appearanceBox);
    for (const LanguageDescriptor &desc : LanguageManager::instance().availableLanguages()) {
        m_langCombo->addItem(AppIcons::languageForCode(desc.isoCode),
                             LanguageManager::instance().languageDisplayName(desc.mode),
                             int(desc.mode));
    }
    const int initialLangIdx = m_langCombo->findData(int(initialLang));
    m_langCombo->setCurrentIndex(initialLangIdx >= 0 ? initialLangIdx : 0);
    m_langCombo->setAccessibleName(tr("Language:"));
    auto *langLabel = new QLabel(tr("Language:"), appearanceBox);
    langLabel->setBuddy(m_langCombo);
    appearanceForm->addRow(langLabel, m_langCombo);

    m_themeCombo = new QComboBox(appearanceBox);
    m_themeCombo->addItem(AppIcons::themeSystem(), tr("System (Follow OS Theme)"), int(ThemeMode::System));
    m_themeCombo->addItem(AppIcons::themeLight(), tr("Light"), int(ThemeMode::Light));
    m_themeCombo->addItem(AppIcons::themeDark(), tr("Dark"), int(ThemeMode::Dark));
    const int initialThemeIdx = m_themeCombo->findData(int(initialTheme));
    m_themeCombo->setCurrentIndex(initialThemeIdx >= 0 ? initialThemeIdx : 0);
    m_themeCombo->setAccessibleName(tr("Color Theme:"));
    auto *themeLabel = new QLabel(tr("Color Theme:"), appearanceBox);
    themeLabel->setBuddy(m_themeCombo);
    appearanceForm->addRow(themeLabel, m_themeCombo);

    m_styleCombo = new QComboBox(appearanceBox);
    m_styleCombo->addItem(AppIcons::styleNative(),
                          tr("Native OS Style"),
                          int(StyleMode::Native));
    m_styleCombo->addItem(AppIcons::theme(), tr("Fusion (Cross-Platform Qt Style)"), int(StyleMode::Fusion));
    const int initialStyleIdx = m_styleCombo->findData(int(initialStyle));
    m_styleCombo->setCurrentIndex(initialStyleIdx >= 0 ? initialStyleIdx : 0);
    m_styleCombo->setAccessibleName(tr("Widget Style:"));
    auto *styleLabel = new QLabel(tr("Widget Style:"), appearanceBox);
    styleLabel->setBuddy(m_styleCombo);
    appearanceForm->addRow(styleLabel, m_styleCombo);

    perfLayout->addWidget(appearanceBox);

    auto *speedBox = new QGroupBox(tr("Scanning Speed / Accuracy"), perfWidget);
    auto *speedLayout = new QVBoxLayout(speedBox);
    auto *speedLabels = new QHBoxLayout();
    auto *slowLbl = new QLabel(tr("Slow (High Accuracy)"), speedBox);
    auto *fastLbl = new QLabel(tr("Fast"), speedBox);
    speedLabels->addWidget(slowLbl);
    speedLabels->addStretch();
    speedLabels->addWidget(fastLbl);
    speedLayout->addLayout(speedLabels);

    m_speedSlider = new QSlider(Qt::Horizontal, speedBox);
    m_speedSlider->setRange(1, 5);
    m_speedSlider->setValue(m_options.speedLevel);
    m_speedSlider->setTickPosition(QSlider::TicksBelow);
    m_speedSlider->setTickInterval(1);
    m_speedSlider->setAccessibleName(tr("Scanning Speed / Accuracy"));
    speedLayout->addWidget(m_speedSlider);
    perfLayout->addWidget(speedBox);

    auto *advancedBox = new QGroupBox(tr("Advanced Performance"), perfWidget);
    auto *advForm = new QFormLayout(advancedBox);

    m_threadsSpin = new QSpinBox(advancedBox);
    m_threadsSpin->setRange(1, 256);
    m_threadsSpin->setValue(m_options.maxThreads);
    m_threadsSpin->setAccessibleName(tr("Maximum Threads:"));
    auto *threadsLabel = new QLabel(tr("Maximum Threads:"), advancedBox);
    threadsLabel->setBuddy(m_threadsSpin);
    advForm->addRow(threadsLabel, m_threadsSpin);

    m_pingTimeoutSpin = new QSpinBox(advancedBox);
    m_pingTimeoutSpin->setRange(100, 10000);
    m_pingTimeoutSpin->setSingleStep(100);
    m_pingTimeoutSpin->setSuffix(QStringLiteral(" ms"));
    m_pingTimeoutSpin->setValue(m_options.pingTimeoutMs);
    m_pingTimeoutSpin->setAccessibleName(tr("Ping Timeout:"));
    auto *pingTimeoutLabel = new QLabel(tr("Ping Timeout:"), advancedBox);
    pingTimeoutLabel->setBuddy(m_pingTimeoutSpin);
    advForm->addRow(pingTimeoutLabel, m_pingTimeoutSpin);

    m_portTimeoutSpin = new QSpinBox(advancedBox);
    m_portTimeoutSpin->setRange(50, 5000);
    m_portTimeoutSpin->setSingleStep(50);
    m_portTimeoutSpin->setSuffix(QStringLiteral(" ms"));
    m_portTimeoutSpin->setValue(m_options.portTimeoutMs);
    m_portTimeoutSpin->setAccessibleName(tr("Port Probe Timeout:"));
    auto *portTimeoutLabel = new QLabel(tr("Port Probe Timeout:"), advancedBox);
    portTimeoutLabel->setBuddy(m_portTimeoutSpin);
    advForm->addRow(portTimeoutLabel, m_portTimeoutSpin);

    perfLayout->addWidget(advancedBox);

    auto *notificationsBox = new QGroupBox(tr("Notifications"), perfWidget);
    auto *notificationsLayout = new QVBoxLayout(notificationsBox);
    m_notificationsCheck = new QCheckBox(tr("Notify when a new device is found (while minimized)"), notificationsBox);
    m_notificationsCheck->setChecked(m_options.enableNotifications);
    notificationsLayout->addWidget(m_notificationsCheck);
    perfLayout->addWidget(notificationsBox);

    auto *privacyBox = new QGroupBox(tr("History && Privacy"), perfWidget);
    auto *privacyLayout = new QVBoxLayout(privacyBox);
    m_persistResultsCheck = new QCheckBox(tr("Remember scan results between sessions"), privacyBox);
    m_persistResultsCheck->setChecked(m_options.persistScanResults);
    privacyLayout->addWidget(m_persistResultsCheck);
    perfLayout->addWidget(privacyBox);

    perfLayout->addStretch();
    perfScroll->setWidget(perfWidget);
    m_tabs->addTab(perfScroll, AppIcons::settings(), tr("General"));

    // Tab 2: Discovery & Protocols
    auto *protoScroll = new QScrollArea(this);
    protoScroll->setWidgetResizable(true);
    protoScroll->setFrameShape(QFrame::NoFrame);
    protoScroll->viewport()->setAutoFillBackground(false);

    auto *protoWidget = new QWidget(protoScroll);
    protoWidget->setAutoFillBackground(false);
    auto *protoLayout = new QVBoxLayout(protoWidget);

    auto *protoBox = new QGroupBox(tr("Detection Features"), protoWidget);
    auto *protoBoxLayout = new QVBoxLayout(protoBox);

    m_arpCheck = new QCheckBox(tr("Enable ARP Resolution (LAN MAC && Host discovery)"), protoBox);
    m_arpCheck->setChecked(m_options.enableArp);
    protoBoxLayout->addWidget(m_arpCheck);

    m_icmpCheck = new QCheckBox(tr("Enable ICMP Echo Ping"), protoBox);
    m_icmpCheck->setChecked(m_options.enableIcmp);
    protoBoxLayout->addWidget(m_icmpCheck);

    m_tcpPingCheck = new QCheckBox(tr("Enable TCP Ping Fallback (For hosts blocking ICMP)"), protoBox);
    m_tcpPingCheck->setChecked(m_options.enableTcpPing);
    protoBoxLayout->addWidget(m_tcpPingCheck);

    m_dnsCheck = new QCheckBox(tr("Resolve Hostnames via Reverse DNS"), protoBox);
    m_dnsCheck->setChecked(m_options.enableDns);
    protoBoxLayout->addWidget(m_dnsCheck);

    m_netbiosCheck = new QCheckBox(tr("Query NetBIOS (Workstation name, User, Workgroup)"), protoBox);
    m_netbiosCheck->setChecked(m_options.enableNetBios);
    protoBoxLayout->addWidget(m_netbiosCheck);

    m_mdnsCheck = new QCheckBox(tr("Query Multicast DNS (mDNS / RFC 6762 hostnames)"), protoBox);
    m_mdnsCheck->setChecked(m_options.enableMdns);
    protoBoxLayout->addWidget(m_mdnsCheck);

    m_ipv6Check = new QCheckBox(tr("Resolve IPv6 Addresses (NDP, DNS AAAA && mDNS)"), protoBox);
    m_ipv6Check->setChecked(m_options.enableIpv6);
    protoBoxLayout->addWidget(m_ipv6Check);

    m_snmpCheck = new QCheckBox(tr("Query SNMP sysName (UDP 161, community 'public')"), protoBox);
    m_snmpCheck->setChecked(m_options.enableSnmp);
    protoBoxLayout->addWidget(m_snmpCheck);

    m_portScanCheck = new QCheckBox(tr("Scan Open TCP Ports && Grab Banners"), protoBox);
    m_portScanCheck->setChecked(m_options.enablePortScan);
    protoBoxLayout->addWidget(m_portScanCheck);

    m_sharesCheck = new QCheckBox(tr("Enumerate Network Shares && Printers (SMB, NFS, IPP && Anonymous FTP)"), protoBox);
    m_sharesCheck->setChecked(m_options.enableShares);
    m_sharesCheck->setToolTip(tr("On Windows, SMB share enumeration uses your Windows user context. Only enable this on trusted networks."));
    protoBoxLayout->addWidget(m_sharesCheck);

    m_ouiCheck = new QCheckBox(tr("Resolve Hardware Manufacturer (MAC OUI Database)"), protoBox);
    m_ouiCheck->setChecked(m_options.enableOuiLookup);
    protoBoxLayout->addWidget(m_ouiCheck);

    protoLayout->addWidget(protoBox);

    auto *portsBox = new QGroupBox(tr("Ports to Scan"), protoWidget);
    auto *portsLayout = new QVBoxLayout(portsBox);
    m_portsEdit = new QLineEdit(portsBox);
    m_portsEdit->setAccessibleName(tr("Ports to Scan"));
    QStringList portList;
    for (quint16 p : m_options.ports)
        portList << QString::number(p);
    m_portsEdit->setText(portList.join(QLatin1String(", ")));
    portsLayout->addWidget(m_portsEdit);

    auto *resetPortsBtn = new QPushButton(tr("Reset to Default Ports"), portsBox);
    connect(resetPortsBtn, &QPushButton::clicked, this, &SettingsDialog::onResetPortsClicked);
    portsLayout->addWidget(resetPortsBtn);

    auto updatePortControlsEnabled = [this, resetPortsBtn](bool enabled) {
        m_portsEdit->setEnabled(enabled);
        resetPortsBtn->setEnabled(enabled);
    };
    connect(m_portScanCheck, &QCheckBox::toggled, this, updatePortControlsEnabled);
    updatePortControlsEnabled(m_options.enablePortScan);

    protoLayout->addWidget(portsBox);
    protoLayout->addStretch();
    protoScroll->setWidget(protoWidget);
    m_tabs->addTab(protoScroll, AppIcons::network(), tr("Discovery"));

    // Tab 3: Remote Tools (RDP / SSH / VNC)
    auto *remoteScroll = new QScrollArea(this);
    remoteScroll->setWidgetResizable(true);
    remoteScroll->setFrameShape(QFrame::NoFrame);
    remoteScroll->viewport()->setAutoFillBackground(false);

    auto *remoteWidget = new QWidget(remoteScroll);
    remoteWidget->setAutoFillBackground(false);
    auto *remoteLayout = new QVBoxLayout(remoteWidget);
    remoteLayout->setSpacing(6);

    auto *remoteIntroLabel = new QLabel(
        tr("Choose which client applications to launch for VNC, RDP, SSH, and Telnet connections. "
           "\"System Default\" honours your OS protocol handlers and automatically detects installed programs."),
        remoteWidget);
    remoteIntroLabel->setWordWrap(true);
    remoteLayout->addWidget(remoteIntroLabel);

    auto buildRemoteGroup = [this, remoteWidget, remoteLayout](RemoteProtocol protocol,
                                                               RemoteToolControls &ctrl,
                                                               const RemoteClientChoice &initialChoice,
                                                               const QIcon &protoIcon,
                                                               const QString &title,
                                                               const QString &argsPlaceholder,
                                                               const QString &dialogTitle) {
        ctrl.protocol = protocol;
        ctrl.presets = Launcher::availableClients(protocol);
        ctrl.autoDetectedDesc = Launcher::resolveAutoClientDescription(protocol);

        ctrl.box = new QGroupBox(title, remoteWidget);
        auto *boxLayout = new QVBoxLayout(ctrl.box);
        boxLayout->setSpacing(4);

        auto *topGrid = new QGridLayout();
        topGrid->setContentsMargins(0, 0, 0, 0);
        topGrid->setHorizontalSpacing(8);
        topGrid->setVerticalSpacing(4);

        auto *iconLbl = new QLabel(ctrl.box);
        iconLbl->setPixmap(protoIcon.pixmap(18, 18));
        iconLbl->setFixedSize(20, 20);
        iconLbl->setAlignment(Qt::AlignCenter);

        ctrl.programLabel = new QLabel(tr("Program:"), ctrl.box);
        ctrl.combo = new QComboBox(ctrl.box);
        ctrl.combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        ctrl.combo->setAccessibleName(title + QLatin1Char(' ') + tr("Program:"));
        ctrl.programLabel->setBuddy(ctrl.combo);

        ctrl.combo->addItem(AppIcons::styleNative(), tr("System Default (Auto-Detect)"), QStringLiteral("auto"));

        bool hasVisiblePreset = false;
        bool hasInstalled = false;
        for (const RemoteClientOption &opt : ctrl.presets) {
            if (opt.installed) {
                hasInstalled = true;
                break;
            }
        }

        bool separatorInserted = false;
        for (const RemoteClientOption &opt : ctrl.presets) {
            if (!opt.installed && opt.id != initialChoice.clientId)
                continue;
            if (!opt.installed && hasInstalled && !separatorInserted) {
                ctrl.combo->insertSeparator(ctrl.combo->count());
                separatorInserted = true;
            }
            const QString label = opt.installed
                ? displayNameForRemoteOption(opt)
                : tr("%1 (not detected)").arg(displayNameForRemoteOption(opt));
            ctrl.combo->addItem(opt.installed ? AppIcons::hostAlive() : AppIcons::hostDead(), label, opt.id);
            hasVisiblePreset = true;
        }
        if (hasVisiblePreset)
            ctrl.combo->insertSeparator(ctrl.combo->count());
        ctrl.combo->addItem(AppIcons::openFile(), tr("Custom Program..."), QStringLiteral("custom"));

        const int initIdx = ctrl.combo->findData(initialChoice.clientId);
        ctrl.combo->setCurrentIndex(initIdx >= 0 ? initIdx : 0);

        ctrl.statusLabel = new QLabel(ctrl.box);
        ctrl.statusLabel->setWordWrap(true);
        ctrl.statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        QFont statusFont = ctrl.statusLabel->font();
        if (statusFont.pointSizeF() > 0.0)
            statusFont.setPointSizeF(qMax(8.0, statusFont.pointSizeF() - 0.5));
        ctrl.statusLabel->setFont(statusFont);

        topGrid->addWidget(iconLbl, 0, 0);
        topGrid->addWidget(ctrl.programLabel, 0, 1);
        topGrid->addWidget(ctrl.combo, 0, 2);
        topGrid->addWidget(ctrl.statusLabel, 1, 2);
        topGrid->setColumnStretch(2, 1);
        boxLayout->addLayout(topGrid);

        // Collapsible Custom Executable + Arguments section
        ctrl.customContainer = new QWidget(ctrl.box);
        auto *customForm = new QFormLayout(ctrl.customContainer);
        customForm->setContentsMargins(24, 4, 0, 0);
        customForm->setVerticalSpacing(6);

        auto *pathRow = new QHBoxLayout();
        pathRow->setContentsMargins(0, 0, 0, 0);
        ctrl.pathEdit = new QLineEdit(ctrl.customContainer);
        ctrl.pathEdit->setText(initialChoice.customPath);
        ctrl.pathEdit->setPlaceholderText(tr("Path or command name"));
        ctrl.pathEdit->setClearButtonEnabled(true);
        ctrl.pathEdit->setAccessibleName(title + QLatin1Char(' ') + tr("Executable:"));

        ctrl.browseBtn = new QPushButton(AppIcons::openFile(), tr("Browse..."), ctrl.customContainer);
        pathRow->addWidget(ctrl.pathEdit, 1);
        pathRow->addWidget(ctrl.browseBtn);

        ctrl.pathLabel = new QLabel(tr("Executable:"), ctrl.customContainer);
        ctrl.pathLabel->setBuddy(ctrl.pathEdit);
        customForm->addRow(ctrl.pathLabel, pathRow);

        ctrl.argsEdit = new QLineEdit(ctrl.customContainer);
        ctrl.argsEdit->setText(initialChoice.customArgs);
        ctrl.argsEdit->setPlaceholderText(argsPlaceholder);
        ctrl.argsEdit->setClearButtonEnabled(true);
        ctrl.argsEdit->setToolTip(tr("Optional custom arguments. Supported placeholders: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Leave empty to detect sensible defaults automatically."));
        ctrl.argsEdit->setAccessibleName(title + QLatin1Char(' ') + tr("Arguments:"));

        ctrl.argsLabel = new QLabel(tr("Arguments:"), ctrl.customContainer);
        ctrl.argsLabel->setBuddy(ctrl.argsEdit);
        customForm->addRow(ctrl.argsLabel, ctrl.argsEdit);

        boxLayout->addWidget(ctrl.customContainer);
        remoteLayout->addWidget(ctrl.box);

        connect(ctrl.combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, &ctrl](int) {
            updateRemoteGroupStatus(ctrl);
        });
        connect(ctrl.pathEdit, &QLineEdit::textChanged, this, [this, &ctrl](const QString &) {
            updateRemoteGroupStatus(ctrl);
        });
        connect(ctrl.browseBtn, &QPushButton::clicked, this, [this, &ctrl, dialogTitle]() {
            QString startDir = QDir::homePath();
            const QString current = ctrl.pathEdit->text().trimmed();
            if (!current.isEmpty()) {
                const QFileInfo fi(current);
                if (fi.dir().exists())
                    startDir = fi.absolutePath();
            }
#ifdef Q_OS_WIN
            const QString filter = tr("Programs (*.exe *.bat *.cmd);;All Files (*)");
#else
            const QString filter = tr("All Files (*)");
#endif
            const QString chosen = QFileDialog::getOpenFileName(this, dialogTitle, startDir, filter);
            if (!chosen.isEmpty())
                ctrl.pathEdit->setText(QDir::toNativeSeparators(chosen));
        });

        updateRemoteGroupStatus(ctrl);
    };

    buildRemoteGroup(RemoteProtocol::Vnc,
                     m_vncControls,
                     m_remotePrefs.vnc,
                     AppIcons::vnc(),
                     tr("VNC Viewer"),
                     tr("Auto-detected, or e.g. {host_vnc}"),
                     tr("Select VNC Viewer Executable"));
    buildRemoteGroup(RemoteProtocol::Rdp,
                     m_rdpControls,
                     m_remotePrefs.rdp,
                     AppIcons::rdp(),
                     tr("Remote Desktop (RDP)"),
                     tr("Auto-detected, or e.g. /v:{host_port}"),
                     tr("Select RDP Client Executable"));
    buildRemoteGroup(RemoteProtocol::Ssh,
                     m_sshControls,
                     m_remotePrefs.ssh,
                     AppIcons::ssh(),
                     tr("SSH Terminal"),
                     tr("Auto-detected, or e.g. -ssh -P {port} {target}"),
                     tr("Select SSH Client Executable"));
    buildRemoteGroup(RemoteProtocol::Telnet,
                     m_telnetControls,
                     m_remotePrefs.telnet,
                     AppIcons::telnet(),
                     tr("Telnet"),
                     tr("Auto-detected, or e.g. -telnet -P {port} {host}"),
                     tr("Select Telnet Client Executable"));

    auto *remoteBtnRow = new QHBoxLayout();
    auto *resetRemoteBtn = new QPushButton(AppIcons::autoDetect(), tr("Reset Remote Tools to System Default"), remoteWidget);
    connect(resetRemoteBtn, &QPushButton::clicked, this, [this]() {
        for (RemoteToolControls *ctrl : {&m_vncControls, &m_rdpControls, &m_sshControls, &m_telnetControls}) {
            ctrl->combo->setCurrentIndex(0);
            ctrl->pathEdit->clear();
            ctrl->argsEdit->clear();
            updateRemoteGroupStatus(*ctrl);
        }
    });
    remoteBtnRow->addWidget(resetRemoteBtn);
    remoteBtnRow->addStretch();
    remoteLayout->addLayout(remoteBtnRow);
    remoteLayout->addStretch();

    remoteScroll->setWidget(remoteWidget);
    m_tabs->addTab(remoteScroll, AppIcons::tools(), tr("Remote Tools"));

    mainLayout->addWidget(m_tabs);

    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (auto *okBtn = btnBox->button(QDialogButtonBox::Ok))
        okBtn->setText(tr("OK"));
    if (auto *cancelBtn = btnBox->button(QDialogButtonBox::Cancel))
        cancelBtn->setText(tr("Cancel"));
    mainLayout->addWidget(btnBox);

    auto retranslateDialog = [this,
                              appearanceBox,
                              langLabel,
                              themeLabel,
                              styleLabel,
                              speedBox,
                              slowLbl,
                              fastLbl,
                              advancedBox,
                              threadsLabel,
                              pingTimeoutLabel,
                              portTimeoutLabel,
                              privacyBox,
                              protoBox,
                              portsBox,
                              resetPortsBtn,
                              remoteIntroLabel,
                              resetRemoteBtn,
                              btnBox]() {
        setWindowTitle(tr("Options"));
        appearanceBox->setTitle(tr("Appearance && Theme"));
        langLabel->setText(tr("Language:"));
        m_langCombo->setAccessibleName(tr("Language:"));
        for (int i = 0; i < m_langCombo->count(); ++i) {
            const auto mode = static_cast<LanguageMode>(m_langCombo->itemData(i).toInt());
            m_langCombo->setItemText(i, LanguageManager::instance().languageDisplayName(mode));
        }
        themeLabel->setText(tr("Color Theme:"));
        m_themeCombo->setAccessibleName(tr("Color Theme:"));
        m_themeCombo->setItemText(0, tr("System (Follow OS Theme)"));
        m_themeCombo->setItemText(1, tr("Light"));
        m_themeCombo->setItemText(2, tr("Dark"));
        styleLabel->setText(tr("Widget Style:"));
        m_styleCombo->setAccessibleName(tr("Widget Style:"));
        m_styleCombo->setItemText(0, tr("Native OS Style"));
        m_styleCombo->setItemText(1, tr("Fusion (Cross-Platform Qt Style)"));
        speedBox->setTitle(tr("Scanning Speed / Accuracy"));
        m_speedSlider->setAccessibleName(tr("Scanning Speed / Accuracy"));
        slowLbl->setText(tr("Slow (High Accuracy)"));
        fastLbl->setText(tr("Fast"));
        advancedBox->setTitle(tr("Advanced Performance"));
        threadsLabel->setText(tr("Maximum Threads:"));
        m_threadsSpin->setAccessibleName(tr("Maximum Threads:"));
        pingTimeoutLabel->setText(tr("Ping Timeout:"));
        m_pingTimeoutSpin->setAccessibleName(tr("Ping Timeout:"));
        portTimeoutLabel->setText(tr("Port Probe Timeout:"));
        m_portTimeoutSpin->setAccessibleName(tr("Port Probe Timeout:"));
        privacyBox->setTitle(tr("History && Privacy"));
        m_persistResultsCheck->setText(tr("Remember scan results between sessions"));
        m_tabs->setTabText(0, tr("General"));

        protoBox->setTitle(tr("Detection Features"));
        m_arpCheck->setText(tr("Enable ARP Resolution (LAN MAC && Host discovery)"));
        m_icmpCheck->setText(tr("Enable ICMP Echo Ping"));
        m_tcpPingCheck->setText(tr("Enable TCP Ping Fallback (For hosts blocking ICMP)"));
        m_dnsCheck->setText(tr("Resolve Hostnames via Reverse DNS"));
        m_netbiosCheck->setText(tr("Query NetBIOS (Workstation name, User, Workgroup)"));
        m_mdnsCheck->setText(tr("Query Multicast DNS (mDNS / RFC 6762 hostnames)"));
        m_snmpCheck->setText(tr("Query SNMP sysName (UDP 161, community 'public')"));
        m_portScanCheck->setText(tr("Scan Open TCP Ports && Grab Banners"));
        m_sharesCheck->setText(tr("Enumerate Shared Folders and Printers (SMB)"));
        m_sharesCheck->setToolTip(tr("On Windows, SMB share enumeration uses your Windows user context. Only enable this on trusted networks."));
        m_ouiCheck->setText(tr("Resolve Hardware Manufacturer (MAC OUI Database)"));
        portsBox->setTitle(tr("Ports to Scan"));
        m_portsEdit->setAccessibleName(tr("Ports to Scan"));
        resetPortsBtn->setText(tr("Reset to Default Ports"));
        m_tabs->setTabText(1, tr("Discovery"));

        m_tabs->setTabText(2, tr("Remote Tools"));
        remoteIntroLabel->setText(
            tr("Choose which client applications to launch for VNC, RDP, SSH, and Telnet connections. "
               "\"System Default\" honours your OS protocol handlers and automatically detects installed programs."));
        resetRemoteBtn->setText(tr("Reset Remote Tools to System Default"));

        auto retranslateRemote = [this](RemoteToolControls &ctrl, const QString &title, const QString &argsPlaceholder) {
            ctrl.box->setTitle(title);
            ctrl.programLabel->setText(tr("Program:"));
            ctrl.combo->setAccessibleName(title + QLatin1Char(' ') + tr("Program:"));
            for (int i = 0; i < ctrl.combo->count(); ++i) {
                const QString id = ctrl.combo->itemData(i).toString();
                if (id == QLatin1String("auto")) {
                    ctrl.combo->setItemText(i, tr("System Default (Auto-Detect)"));
                } else if (id == QLatin1String("custom")) {
                    ctrl.combo->setItemText(i, tr("Custom Program..."));
                } else if (!id.isEmpty()) {
                    for (const RemoteClientOption &opt : ctrl.presets) {
                        if (opt.id == id) {
                            ctrl.combo->setItemText(i,
                                opt.installed
                                    ? displayNameForRemoteOption(opt)
                                    : tr("%1 (not detected)").arg(displayNameForRemoteOption(opt)));
                            break;
                        }
                    }
                }
            }
            ctrl.pathLabel->setText(tr("Executable:"));
            ctrl.pathEdit->setPlaceholderText(tr("Path or command name"));
            ctrl.pathEdit->setAccessibleName(title + QLatin1Char(' ') + tr("Executable:"));
            ctrl.browseBtn->setText(tr("Browse..."));
            ctrl.argsLabel->setText(tr("Arguments:"));
            ctrl.argsEdit->setPlaceholderText(argsPlaceholder);
            ctrl.argsEdit->setToolTip(tr("Optional custom arguments. Supported placeholders: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Leave empty to detect sensible defaults automatically."));
            ctrl.argsEdit->setAccessibleName(title + QLatin1Char(' ') + tr("Arguments:"));
            updateRemoteGroupStatus(ctrl);
        };

        retranslateRemote(m_rdpControls, tr("Remote Desktop (RDP)"), tr("Auto-detected, or e.g. /v:{host_port}"));
        retranslateRemote(m_sshControls, tr("SSH Terminal"), tr("Auto-detected, or e.g. -ssh -P {port} {target}"));
        retranslateRemote(m_telnetControls, tr("Telnet"), tr("Auto-detected, or e.g. -telnet -P {port} {host}"));
        retranslateRemote(m_vncControls, tr("VNC Viewer"), tr("Auto-detected, or e.g. {host_vnc}"));

        if (auto *okBtn = btnBox->button(QDialogButtonBox::Ok))
            okBtn->setText(tr("OK"));
        if (auto *cancelBtn = btnBox->button(QDialogButtonBox::Cancel))
            cancelBtn->setText(tr("Cancel"));
    };

    auto applySelectedAppearance = [this, retranslateDialog]() {
        const auto lang = static_cast<LanguageMode>(m_langCombo->currentData().toInt());
        LanguageManager::instance().setLanguageMode(lang);
        retranslateDialog();

        const auto theme = static_cast<ThemeMode>(m_themeCombo->currentData().toInt());
        const auto style = static_cast<StyleMode>(m_styleCombo->currentData().toInt());
        ThemeManager::instance().setAppearance(theme, style);
    };

    connect(m_langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, applySelectedAppearance);
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, applySelectedAppearance);
    connect(m_styleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, applySelectedAppearance);

    connect(m_speedSlider, &QSlider::valueChanged, this, &SettingsDialog::onSpeedSliderChanged);
    connect(btnBox, &QDialogButtonBox::accepted, this, [this, applySelectedAppearance]() {
        if (m_portScanCheck->isChecked()) {
            bool hasValidPort = false;
            const QStringList parts = m_portsEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (const QString &p : parts) {
                bool ok = false;
                const int v = p.trimmed().toInt(&ok);
                if (ok && v > 0 && v <= 65535) {
                    hasValidPort = true;
                    break;
                }
            }
            if (!hasValidPort) {
                QMessageBox::warning(
                    this,
                    tr("Invalid Ports"),
                    tr("No valid port numbers (1-65535) were entered. Default ports will be used."));
                onResetPortsClicked();
            }
        }
        for (RemoteToolControls *ctrl : {&m_vncControls, &m_rdpControls, &m_sshControls, &m_telnetControls}) {
            if (ctrl->combo->currentData().toString() == QLatin1String("custom")
                && ctrl->pathEdit->text().trimmed().isEmpty()) {
                m_tabs->setCurrentIndex(2);
                ctrl->pathEdit->setFocus();
                QMessageBox::warning(
                    this,
                    tr("Custom Program Required"),
                    tr("Please specify an executable path or command for %1, or choose System Default.")
                        .arg(ctrl->box->title()));
                return;
            }
        }
        applySelectedAppearance();
        accept();
    });
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(this, &QDialog::rejected, this, [initialLang, initialTheme, initialStyle]() {
        LanguageManager::instance().setLanguageMode(initialLang);
        ThemeManager::instance().setAppearance(initialTheme, initialStyle);
    });
}

void SettingsDialog::onSpeedSliderChanged(int value)
{
    ScanOptions temp;
    temp.applySpeedLevel(value);
    m_threadsSpin->setValue(temp.maxThreads);
    m_pingTimeoutSpin->setValue(temp.pingTimeoutMs);
    m_portTimeoutSpin->setValue(temp.portTimeoutMs);
}

void SettingsDialog::onResetPortsClicked()
{
    QStringList portList;
    for (quint16 p : PortProbe::defaultPorts())
        portList << QString::number(p);
    m_portsEdit->setText(portList.join(QLatin1String(", ")));
}

ScanOptions SettingsDialog::options() const
{
    ScanOptions opt = m_options;
    opt.speedLevel = m_speedSlider->value();
    opt.maxThreads = m_threadsSpin->value();
    opt.pingTimeoutMs = m_pingTimeoutSpin->value();
    opt.portTimeoutMs = m_portTimeoutSpin->value();

    opt.enableArp = m_arpCheck->isChecked();
    opt.enableIcmp = m_icmpCheck->isChecked();
    opt.enableTcpPing = m_tcpPingCheck->isChecked();
    opt.enableDns = m_dnsCheck->isChecked();
    opt.enableNetBios = m_netbiosCheck->isChecked();
    opt.enableMdns = m_mdnsCheck->isChecked();
    opt.enableIpv6 = m_ipv6Check->isChecked();
    opt.enableSnmp = m_snmpCheck->isChecked();
    opt.enablePortScan = m_portScanCheck->isChecked();
    opt.enableShares = m_sharesCheck->isChecked();
    opt.enableOuiLookup = m_ouiCheck->isChecked();
    opt.enableNotifications = m_notificationsCheck->isChecked();
    opt.persistScanResults = m_persistResultsCheck->isChecked();

    opt.ports.clear();
    const QStringList parts = m_portsEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        bool ok = false;
        const int v = p.trimmed().toInt(&ok);
        if (ok && v > 0 && v <= 65535 && !opt.ports.contains(quint16(v)) && opt.ports.size() < 256)
            opt.ports.append(quint16(v));
    }

    return opt;
}

void SettingsDialog::selectTab(int index)
{
    if (m_tabs && index >= 0 && index < m_tabs->count())
        m_tabs->setCurrentIndex(index);
}

void SettingsDialog::updateRemoteGroupStatus(RemoteToolControls &ctrl)
{
    const QString selectedId = ctrl.combo->currentData().toString();
    const bool isCustom = (selectedId == QLatin1String("custom"));
    ctrl.customContainer->setVisible(isCustom);

    QString text;
    bool warnOrMuted = false;

    if (selectedId == QLatin1String("auto")) {
        if (!ctrl.autoDetectedDesc.isEmpty()) {
            text = tr("Detected: %1").arg(ctrl.autoDetectedDesc);
        } else {
            text = tr("Not detected on this system (OS protocol handlers will still be checked on launch)");
            warnOrMuted = true;
        }
    } else if (isCustom) {
        const QString rawPath = ctrl.pathEdit->text().trimmed();
        if (rawPath.isEmpty()) {
            text = tr("Enter an executable path or command name above");
            warnOrMuted = true;
        } else {
            const QString resolved = Launcher::resolveCustomExecutable(rawPath);
            if (!resolved.isEmpty()) {
                text = tr("Executable: %1").arg(QDir::toNativeSeparators(resolved));
            } else {
                text = tr("Executable not found: %1").arg(rawPath);
                warnOrMuted = true;
            }
        }
    } else {
        bool foundOpt = false;
        for (const RemoteClientOption &opt : ctrl.presets) {
            if (opt.id == selectedId) {
                foundOpt = true;
                if (opt.installed) {
                    text = tr("Detected: %1").arg(opt.detectedPath);
                } else {
                    text = tr("Not detected — install this client or select another option");
                    warnOrMuted = true;
                }
                break;
            }
        }
        if (!foundOpt) {
            text = tr("Not detected — install this client or select another option");
            warnOrMuted = true;
        }
    }

    ctrl.statusLabel->setText(text);
    QFont f = ctrl.statusLabel->font();
    f.setItalic(warnOrMuted);
    ctrl.statusLabel->setFont(f);
}

RemoteClientChoice SettingsDialog::choiceFromControls(const RemoteToolControls &ctrl) const
{
    RemoteClientChoice choice;
    const QString id = ctrl.combo ? ctrl.combo->currentData().toString().trimmed() : QString();
    choice.clientId = id.isEmpty() ? QStringLiteral("auto") : id;
    choice.customPath = ctrl.pathEdit ? ctrl.pathEdit->text().trimmed() : QString();
    choice.customArgs = ctrl.argsEdit ? ctrl.argsEdit->text().trimmed() : QString();
    return choice;
}

RemoteClientPreferences SettingsDialog::remoteClientPreferences() const
{
    RemoteClientPreferences prefs;
    prefs.rdp = choiceFromControls(m_rdpControls);
    prefs.ssh = choiceFromControls(m_sshControls);
    prefs.telnet = choiceFromControls(m_telnetControls);
    prefs.vnc = choiceFromControls(m_vncControls);
    return prefs;
}
