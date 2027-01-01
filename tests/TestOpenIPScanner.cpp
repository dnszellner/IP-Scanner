// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest/QtTest>

#include "AppIcons.h"
#include "ArpResolver.h"
#include "CommentStore.h"
#include "DesktopNotifier.h"
#include "Exporter.h"
#include "HostFilterProxy.h"
#include "HostInfo.h"
#include "IpRange.h"
#include "Ipv6Resolver.h"
#include "LanguageManager.h"
#include "Launcher.h"
#include "OuiDatabase.h"
#include "PortProbe.h"
#include "ResultsModel.h"
#include "ScanOptions.h"
#include "Scanner.h"
#include "Shares.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <algorithm>
#include <memory>

class TestOpenIPScanner : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void testIpStringParsing();
    void testIpRangeParsingAndExpand();
    void testSanitizeNetworkText();
    void testHostInfoJsonRoundTrip();
    void testOuiDatabase();
    void testResultsModelUpdateAndComments();
    void testHostFilterProxySearchAndSort();
    void testExporterFormatsAndSecurity();
    void testScannerLifecycleAndCancellation();
    void testContinuousScanCyclesAndControls();
    void testLanguageManagerCaching();
    void testScanOptionsSaveLoad();
    void testRemoteClientPreferencesSaveLoad();
    void testRemoteClientDiscoveryAndArgs();
    void testLinuxLauncherHelpers();
    void testAppIconLoadedFromResource();
    void testLinuxDesktopIconIntegration();
    void testDesktopNotifierLogic();
    void testIpv6ResolverAndUi();
    void testMultiProtocolSharesAndTreeGrouping();
    void testIppAndPrinterDetection();
};

void TestOpenIPScanner::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("OpenIPScannerTests"));
    QCoreApplication::setApplicationName(QStringLiteral("OpenIPScannerTests"));
    LanguageManager::instance().setLanguageMode(LanguageMode::English);
    CommentStore::instance().clearCachedHosts();
}

void TestOpenIPScanner::cleanupTestCase()
{
    LanguageManager::instance().setLanguageMode(LanguageMode::English);
    CommentStore::instance().clearCachedHosts();
}

void TestOpenIPScanner::testIpStringParsing()
{
    bool ok = false;

    QCOMPARE(ipFromString(QStringLiteral("0.0.0.0"), &ok), quint32(0));
    QVERIFY(ok);

    QCOMPARE(ipFromString(QStringLiteral("255.255.255.255"), &ok), quint32(0xFFFFFFFFu));
    QVERIFY(ok);

    QCOMPARE(ipFromString(QStringLiteral("  192.168.1.42  "), &ok), quint32(0xC0A8012Au));
    QVERIFY(ok);
    QCOMPARE(ipToString(0xC0A8012Au), QStringLiteral("192.168.1.42"));

    const QStringList invalidInputs = {
        QString(),
        QStringLiteral("+1.2.3.4"),
        QStringLiteral("-1.2.3.4"),
        QStringLiteral("192.168. 1.1"),
        QStringLiteral("192.168.1 .1"),
        QStringLiteral("192.168.1.256"),
        QStringLiteral("1.2.3"),
        QStringLiteral("1.2.3.4.5"),
        QStringLiteral("192.168.1.1a"),
        QStringLiteral("192.168..1"),
        QStringLiteral("0192.168.1.1"),
    };
    for (const QString &bad : invalidInputs) {
        ok = true;
        QCOMPARE(ipFromString(bad, &ok), quint32(0));
        QVERIFY2(!ok, qPrintable(QStringLiteral("Expected failure for: %1").arg(bad)));
    }
}

void TestOpenIPScanner::testIpRangeParsingAndExpand()
{
    bool ok = false;

    const IpRange r24 = IpRange::fromString(QStringLiteral("192.168.1.0/24"), &ok);
    QVERIFY(ok);
    QVERIFY(r24.isValid());
    QCOMPARE(r24.startIp(), ipFromString(QStringLiteral("192.168.1.1")));
    QCOMPARE(r24.endIp(), ipFromString(QStringLiteral("192.168.1.254")));
    QCOMPARE(r24.count(), quint64(254));

    // /16 must also exclude network (.0.0) and broadcast (.255.255)
    const IpRange r16 = IpRange::fromString(QStringLiteral("10.20.0.0/16"), &ok);
    QVERIFY(ok);
    QVERIFY(r16.isValid());
    QCOMPARE(r16.startIp(), ipFromString(QStringLiteral("10.20.0.1")));
    QCOMPARE(r16.endIp(), ipFromString(QStringLiteral("10.20.255.254")));
    QCOMPARE(r16.count(), quint64(65534));

    const IpRange r30 = IpRange::fromString(QStringLiteral("172.16.0.0/30"), &ok);
    QVERIFY(ok);
    QCOMPARE(r30.startIp(), ipFromString(QStringLiteral("172.16.0.1")));
    QCOMPARE(r30.endIp(), ipFromString(QStringLiteral("172.16.0.2")));
    QCOMPARE(r30.count(), quint64(2));

    const IpRange r31 = IpRange::fromString(QStringLiteral("192.168.10.0/31"), &ok);
    QVERIFY(ok);
    QCOMPARE(r31.startIp(), ipFromString(QStringLiteral("192.168.10.0")));
    QCOMPARE(r31.endIp(), ipFromString(QStringLiteral("192.168.10.1")));
    QCOMPARE(r31.count(), quint64(2));

    const IpRange r32 = IpRange::fromString(QStringLiteral("192.168.10.5/32"), &ok);
    QVERIFY(ok);
    QCOMPARE(r32.startIp(), ipFromString(QStringLiteral("192.168.10.5")));
    QCOMPARE(r32.endIp(), ipFromString(QStringLiteral("192.168.10.5")));
    QCOMPARE(r32.count(), quint64(1));

    for (const QString &invalidRange : {
             QStringLiteral("0.0.0.0/0"),
             QStringLiteral("0.0.0.0"),
             QStringLiteral("0.0.0.0/32"),
             QStringLiteral("192.168.1.0/33"),
             QStringLiteral("0.0.0.0-192.168.1.5"),
         }) {
        ok = true;
        const IpRange bad = IpRange::fromString(invalidRange, &ok);
        QVERIFY2(!ok && !bad.isValid(), qPrintable(invalidRange));
    }

    const IpRange dashOctet = IpRange::fromString(QStringLiteral("192.168.1.10-20"), &ok);
    QVERIFY(ok);
    QCOMPARE(dashOctet.count(), quint64(11));

    const IpRange dashReversed = IpRange::fromString(QStringLiteral("192.168.1.50-192.168.1.10"), &ok);
    QVERIFY(ok);
    QCOMPARE(dashReversed.startIp(), ipFromString(QStringLiteral("192.168.1.10")));
    QCOMPARE(dashReversed.endIp(), ipFromString(QStringLiteral("192.168.1.50")));
    QCOMPARE(dashReversed.count(), quint64(41));

    const QVector<IpRange> multi = IpRange::parseMultiple(
        QStringLiteral("192.168.1.1-5, 192.168.1.3-8; 10.0.0.1, invalid"));
    QCOMPARE(multi.size(), 3);

    const QVector<quint32> expanded = IpRange::expand(multi);
    QCOMPARE(expanded.size(), 9);
    QCOMPARE(IpRange::expand(multi, 4).size(), 4);
}

void TestOpenIPScanner::testSanitizeNetworkText()
{
    const QString ctrl = QStringLiteral("\x01\x08Hello\x1F\x7FWorld\u0085!");
    QCOMPARE(sanitizeNetworkText(ctrl), QStringLiteral("HelloWorld!"));

    const QString bidi = QStringLiteral("abc\u202Exyz\u2066def");
    QCOMPARE(sanitizeNetworkText(bidi), QStringLiteral("abcxyzdef"));

    const QString zeroWidth = QStringLiteral("\uFEFFa\u200Bb\u200Dc");
    QCOMPARE(sanitizeNetworkText(zeroWidth), QStringLiteral("abc"));

    QCOMPARE(sanitizeNetworkText(QStringLiteral("abcdef"), 4), QStringLiteral("abcd"));
    QCOMPARE(sanitizeNetworkText(QStringLiteral("  hello  "), 20), QStringLiteral("hello"));
}

void TestOpenIPScanner::testHostInfoJsonRoundTrip()
{
    HostInfo h;
    h.ip = ipFromString(QStringLiteral("192.168.1.50"));
    h.status = HostStatus::Alive;
    h.rttMs = 12;
    h.detectedBy = QStringLiteral("ICMP");
    h.hostName = QStringLiteral("nas-box");
    h.dnsName = QStringLiteral("nas-box.lan");
    h.netbiosName = QStringLiteral("NAS-BOX");
    h.netbiosUser = QStringLiteral("admin");
    h.workgroup = QStringLiteral("WORKGROUP");
    h.mdnsName = QStringLiteral("nas-box");
    h.mac = QStringLiteral("00:11:32:AA:BB:CC");
    h.vendor = QStringLiteral("Synology Incorporated");
    h.comment = QStringLiteral("Backup NAS");
    h.lastSeen = QDateTime(QDate(2026, 11, 27), QTime(9, 0, 0));
    h.services = {{80, QStringLiteral("HTTP"), QStringLiteral("Synology DSM")},
                  {22, QStringLiteral("SSH"), QStringLiteral("OpenSSH_9.0")}};
    h.shares = {{QStringLiteral("Backups"), QStringLiteral("Daily archive"), false},
                {QStringLiteral("Printer1"), QStringLiteral("Office laser"), true}};

    const HostInfo rt = HostInfo::fromJson(h.toJson());
    QCOMPARE(rt.ip, h.ip);
    QCOMPARE(rt.status, h.status);
    QCOMPARE(rt.rttMs, 12);
    QCOMPARE(rt.hostName, h.hostName);
    QCOMPARE(rt.mac, h.mac);
    QCOMPARE(rt.vendor, h.vendor);
    QCOMPARE(rt.comment, h.comment);
    QCOMPARE(rt.services, h.services);
    QCOMPARE(rt.shares, h.shares);

    // Clamping and sanitization of untrusted JSON
    QJsonObject untrusted = h.toJson();
    untrusted.insert(QStringLiteral("rtt"), 999999);
    untrusted.insert(QStringLiteral("name"), QStringLiteral("evil\u202Ehost"));
    QJsonArray svcs = untrusted.value(QStringLiteral("services")).toArray();
    QJsonObject badSvc;
    badSvc.insert(QStringLiteral("port"), 70000);
    badSvc.insert(QStringLiteral("name"), QStringLiteral("Invalid"));
    svcs.append(badSvc);
    untrusted.insert(QStringLiteral("services"), svcs);

    const HostInfo sanitized = HostInfo::fromJson(untrusted);
    QCOMPARE(sanitized.rttMs, 60000);
    QCOMPARE(sanitized.hostName, QStringLiteral("evilhost"));
    QCOMPARE(sanitized.services.size(), 2);
}

void TestOpenIPScanner::testOuiDatabase()
{
    OuiDatabase &db = OuiDatabase::instance();
    QCOMPARE(db.lookup(QStringLiteral("00:50:56:11:22:33")), QStringLiteral("VMware, Inc."));
    QCOMPARE(db.lookup(QStringLiteral("00-50-56-AA-BB-CC")), QStringLiteral("VMware, Inc."));
    QCOMPARE(db.lookup(QStringLiteral("005056AABBCC")), QStringLiteral("VMware, Inc."));
    QCOMPARE(db.lookup(QStringLiteral("00:00:00:00:00:00")), QString());
    QCOMPARE(db.lookup(QStringLiteral("02:11:22:33:44:55")), QStringLiteral("Private / Randomized MAC"));

    const QString ouiPath = QStringLiteral(APP_SOURCE_DIR "/packaging/oui.txt");
    QVERIFY2(QFile::exists(ouiPath), qPrintable(ouiPath));
    QVERIFY(db.loadExternalFile(ouiPath));
    QVERIFY(db.count() > 30000);
    QCOMPARE(db.lookup(QStringLiteral("00:00:01:12:34:56")), QStringLiteral("Xerox Corporation"));
    QCOMPARE(db.lookup(QStringLiteral("00:00:00:00:00:00")), QString());

    // Ensure Wireshark /36 entries and indented IEEE address lines do not corrupt /24 OUI entries
    QTemporaryDir tempOuiDir;
    QVERIFY(tempOuiDir.isValid());
    const QString trickyOuiPath = tempOuiDir.filePath(QStringLiteral("tricky_manuf.txt"));
    QFile trickyFile(trickyOuiPath);
    QVERIFY(trickyFile.open(QIODevice::WriteOnly | QIODevice::Text));
    trickyFile.write("00:00:01:AA:B0:00/36\tWrongSub\n");
    trickyFile.write("    100085 Beijing\n");
    trickyFile.write("00:50:56\tVMware\t# VMware, Inc.\n");
    trickyFile.close();
    QVERIFY(db.loadExternalFile(trickyOuiPath));
    QCOMPARE(db.lookup(QStringLiteral("00:00:01:12:34:56")), QStringLiteral("Xerox Corporation"));
    QVERIFY(db.lookup(QStringLiteral("10:00:85:11:22:33")) != QStringLiteral("Beijing"));
    QCOMPARE(db.lookup(QStringLiteral("00:50:56:11:22:33")), QStringLiteral("VMware, Inc."));
}

void TestOpenIPScanner::testResultsModelUpdateAndComments()
{
    ResultsModel model;

    HostInfo h1;
    h1.ip = ipFromString(QStringLiteral("192.168.1.1"));
    h1.status = HostStatus::Alive;
    h1.rttMs = 10;
    h1.hostName = QStringLiteral("router");
    h1.services = {{80, QStringLiteral("HTTP"), QStringLiteral("Admin")}};
    h1.shares = {{QStringLiteral("Public"), QString(), false}};

    HostInfo h2;
    h2.ip = ipFromString(QStringLiteral("192.168.1.2"));
    h2.status = HostStatus::Alive;
    h2.rttMs = 3;

    HostInfo h3;
    h3.ip = ipFromString(QStringLiteral("192.168.1.3"));
    h3.status = HostStatus::Dead;

    model.addOrUpdateHost(h1);
    model.addOrUpdateHost(h2);
    model.addOrUpdateHost(h3);
    QCOMPARE(model.hostCount(), 3);
    QCOMPARE(model.aliveCount(), 2);

    // Updating a host whose services/shares are unchanged must NOT tear down child rows
    QSignalSpy spyRemove(&model, &QAbstractItemModel::rowsAboutToBeRemoved);
    QSignalSpy spyInsert(&model, &QAbstractItemModel::rowsAboutToBeInserted);
    QSignalSpy spyData(&model, &QAbstractItemModel::dataChanged);

    HostInfo h1Updated = h1;
    h1Updated.rttMs = 5;
    model.addOrUpdateHost(h1Updated);
    QCOMPARE(spyRemove.count(), 0);
    QCOMPARE(spyInsert.count(), 0);
    QCOMPARE(spyData.count(), 1);

    // Alive -> Dead updates aliveCount
    h1Updated.status = HostStatus::Dead;
    model.addOrUpdateHost(h1Updated);
    QCOMPARE(model.aliveCount(), 1);

    // updateHostComment sets and clears comment without inserting new rows
    QVERIFY(model.updateHostComment(h1.ip, QStringLiteral("Main gateway")));
    QCOMPARE(model.index(0, ResultsModel::ColComments).data(Qt::DisplayRole).toString(),
             QStringLiteral("Main gateway"));
    QVERIFY(model.updateHostComment(h1.ip, QString()));
    QCOMPARE(model.index(0, ResultsModel::ColComments).data(Qt::DisplayRole).toString(), QString());
    QVERIFY(!model.updateHostComment(ipFromString(QStringLiteral("192.0.2.99")), QStringLiteral("Missing")));
    QCOMPARE(model.hostCount(), 3);

    // setHosts deduplicates duplicate IPs
    model.setHosts({h1, h2, h1Updated});
    QCOMPARE(model.hostCount(), 2);
    QCOMPARE(model.aliveCount(), 1);

    // retranslate emits dataChanged for child rows too
    QSignalSpy spyRetranslate(&model, &QAbstractItemModel::dataChanged);
    model.retranslate();
    bool sawChildDataChanged = false;
    for (int i = 0; i < spyRetranslate.count(); ++i) {
        const QModelIndex topLeft = spyRetranslate.at(i).at(0).toModelIndex();
        if (topLeft.parent().isValid()) {
            sawChildDataChanged = true;
            break;
        }
    }
    QVERIFY(sawChildDataChanged);
}

void TestOpenIPScanner::testHostFilterProxySearchAndSort()
{
    ResultsModel model;
    HostFilterProxy proxy;
    proxy.setSourceModel(&model);

    const QDateTime now = QDateTime::currentDateTimeUtc();
    auto makeHost = [](const char *ip, HostStatus st, int rtt, bool local = false) {
        HostInfo h;
        h.ip = ipFromString(QLatin1String(ip));
        h.status = st;
        h.rttMs = rtt;
        h.isLocalMachine = local;
        return h;
    };

    HostInfo local = makeHost("192.168.1.10", HostStatus::Alive, 0, true);
    HostInfo fast = makeHost("192.168.1.2", HostStatus::Alive, 2);
    fast.services = {{3389, QStringLiteral("RDP (Remote Desktop)"), QString()}};
    HostInfo med = makeHost("192.168.1.100", HostStatus::Alive, 15);
    HostInfo noRtt = makeHost("192.168.1.50", HostStatus::Alive, -1);
    HostInfo deadNew = makeHost("192.168.1.20", HostStatus::Dead, -1);
    deadNew.lastSeen = now.addSecs(-60);
    HostInfo deadOld = makeHost("192.168.1.5", HostStatus::Dead, -1);
    deadOld.lastSeen = now.addSecs(-3600);

    model.setHosts({med, deadOld, fast, noRtt, local, deadNew});

    // Numeric IP sorting
    proxy.sort(ResultsModel::ColIp, Qt::AscendingOrder);
    QStringList ipsByIpSort;
    for (int r = 0; r < proxy.rowCount(); ++r)
        ipsByIpSort << proxy.index(r, ResultsModel::ColIp).data().toString();
    QCOMPARE(ipsByIpSort, QStringList({"192.168.1.2", "192.168.1.5", "192.168.1.10",
                                       "192.168.1.20", "192.168.1.50", "192.168.1.100"}));

    // Semantic Status sorting: Local < fast Alive < slower Alive < no-RTT Alive < Dead(newer) < Dead(older)
    proxy.sort(ResultsModel::ColStatus, Qt::AscendingOrder);
    QStringList ipsByStatusSort;
    for (int r = 0; r < proxy.rowCount(); ++r)
        ipsByStatusSort << proxy.index(r, ResultsModel::ColIp).data().toString();
    QCOMPARE(ipsByStatusSort, QStringList({"192.168.1.10", "192.168.1.2", "192.168.1.100",
                                           "192.168.1.50", "192.168.1.20", "192.168.1.5"}));

    // Port number search
    proxy.setSearchText(QStringLiteral("3389"));
    QCOMPARE(proxy.rowCount(), 1);
    QCOMPARE(proxy.index(0, ResultsModel::ColIp).data().toString(), QStringLiteral("192.168.1.2"));

    // CommentStore-backed comment search
    CommentStore::instance().setComment(QStringLiteral("192.168.1.100"), QStringLiteral("PrintersSwitch"));
    proxy.setSearchText(QStringLiteral("PrintersSwitch"));
    QCOMPARE(proxy.rowCount(), 1);
    QCOMPARE(proxy.index(0, ResultsModel::ColIp).data().toString(), QStringLiteral("192.168.1.100"));
    CommentStore::instance().setComment(QStringLiteral("192.168.1.100"), QString());

    proxy.setSearchText(QString());
    proxy.setStatusFilter(HostFilterProxy::AliveOnly);
    QCOMPARE(proxy.rowCount(), 4);
    proxy.setStatusFilter(HostFilterProxy::DeadOnly);
    QCOMPARE(proxy.rowCount(), 2);
    proxy.setStatusFilter(HostFilterProxy::ShowAll);
    QCOMPARE(proxy.rowCount(), 6);
}

void TestOpenIPScanner::testExporterFormatsAndSecurity()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    HostInfo h;
    h.ip = ipFromString(QStringLiteral("192.168.1.77"));
    h.status = HostStatus::Alive;
    h.rttMs = 4;
    h.hostName = QStringLiteral("=cmd|' /C calc'!A0");
    h.vendor = QStringLiteral("<script>alert(1)</script>");
    h.ipv6 = QStringLiteral("2001:db8::42");
    h.ipv6Addresses = {h.ipv6, QStringLiteral("fe80::1")};
    h.comment = QStringLiteral("+SUM(1,2)");
    h.services = {{80, QStringLiteral("HTTP"), QStringLiteral("Apache")}};
    h.shares = {{QStringLiteral("Docs"), QStringLiteral("Public"), false},
                {QStringLiteral("=CMD|' /C calc'!A0"), QString(), false},
                {QStringLiteral("HP"), QStringLiteral("Laser"), true}};
    const QVector<HostInfo> hosts = {h};

    // CSV: UTF-8 BOM + CWE-1236 formula injection neutralization + semicolon quoting
    const QString csvPath = dir.filePath(QStringLiteral("out.csv"));
    QVERIFY(Exporter::exportCsv(csvPath, hosts));
    QFile csvFile(csvPath);
    QVERIFY(csvFile.open(QIODevice::ReadOnly));
    const QByteArray csvBytes = csvFile.readAll();
    QVERIFY(csvBytes.startsWith("\xEF\xBB\xBF"));
    const QString csvText = QString::fromUtf8(csvBytes);
    QVERIFY(csvText.contains(QStringLiteral("'=cmd")));
    QVERIFY(csvText.contains(QStringLiteral("'+SUM(1,2)")));
    QVERIFY(csvText.contains(QStringLiteral("2001:db8::42")));
    QVERIFY(csvText.contains(QStringLiteral("\"Docs; =CMD|' /C calc'!A0; HP\"")));

    // HTML: XSS escaping + Comments column + portable HTML entities
    const QString htmlPath = dir.filePath(QStringLiteral("out.html"));
    QVERIFY(Exporter::exportHtml(htmlPath, hosts));
    QFile htmlFile(htmlPath);
    QVERIFY(htmlFile.open(QIODevice::ReadOnly));
    const QString htmlText = QString::fromUtf8(htmlFile.readAll());
    QVERIFY(!htmlText.contains(QStringLiteral("<script>")));
    QVERIFY(htmlText.contains(QStringLiteral("&lt;script&gt;alert(1)&lt;/script&gt;")));
    QVERIFY(htmlText.contains(QStringLiteral("<th>Comments</th>")));
    QVERIFY(htmlText.contains(QStringLiteral("<th>IPv6</th>")));
    QVERIFY(htmlText.contains(QStringLiteral("2001:db8::42")));
    QVERIFY(htmlText.contains(QStringLiteral("+SUM(1,2)")));
    QVERIFY(htmlText.contains(QStringLiteral("&#128193;")));
    QVERIFY(htmlText.contains(QStringLiteral("&#128424;")));
    QVERIFY(htmlText.contains(QStringLiteral("without warranty or guarantee")));

    // XML: well-formed & preserves comment
    const QString xmlPath = dir.filePath(QStringLiteral("out.xml"));
    QVERIFY(Exporter::exportXml(xmlPath, hosts));
    QFile xmlFile(xmlPath);
    QVERIFY(xmlFile.open(QIODevice::ReadOnly));
    QXmlStreamReader xml(&xmlFile);
    QString parsedComment;
    QString parsedIpv6;
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::StartElement) {
            if (xml.name() == QLatin1String("comment"))
                parsedComment = xml.readElementText();
            else if (xml.name() == QLatin1String("ipv6"))
                parsedIpv6 = xml.readElementText();
        }
    }
    QVERIFY(!xml.hasError());
    QCOMPARE(parsedComment, QStringLiteral("+SUM(1,2)"));
    QCOMPARE(parsedIpv6, QStringLiteral("2001:db8::42"));

    // JSON: valid array & round-trip
    const QString jsonPath = dir.filePath(QStringLiteral("out.json"));
    QVERIFY(Exporter::exportJson(jsonPath, hosts));
    QFile jsonFile(jsonPath);
    QVERIFY(jsonFile.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(jsonFile.readAll());
    QVERIFY(doc.isArray());
    QCOMPARE(doc.array().size(), 1);
    const HostInfo parsedJson = HostInfo::fromJson(doc.array().at(0).toObject());
    QCOMPARE(parsedJson.ip, h.ip);
    QCOMPARE(parsedJson.comment, h.comment);
}

void TestOpenIPScanner::testScannerLifecycleAndCancellation()
{
    ScanOptions opts;
    opts.maxThreads = 8;
    opts.pingTimeoutMs = 150;
    opts.portTimeoutMs = 100;
    opts.enableArp = false;
    opts.enableIcmp = true;
    opts.enableTcpPing = false;
    opts.enableDns = false;
    opts.enableNetBios = false;
    opts.enableMdns = false;
    opts.enablePortScan = false;
    opts.enableShares = false;
    opts.enableOuiLookup = false;

    // 1. Scan 127.0.0.1 completes cleanly and detects Local
    {
        Scanner scanner;
        QVector<HostInfo> discovered;
        QObject::connect(&scanner, &Scanner::hostDiscovered, &scanner, [&](const HostInfo &h) {
            discovered.append(h);
        });
        QSignalSpy finishedSpy(&scanner, &Scanner::scanFinished);

        scanner.startScan(QStringLiteral("127.0.0.1"), opts);
        QVERIFY(finishedSpy.count() > 0 || finishedSpy.wait(5000));
        QCOMPARE(discovered.size(), 1);
        QCOMPARE(discovered.first().status, HostStatus::Alive);
        QCOMPARE(discovered.first().detectedBy, QStringLiteral("Local"));
        QCOMPARE(discovered.first().rttMs, 0);
        QVERIFY(!scanner.isScanning());
    }

    // 2. Pause, resume, stop, and destroy mid-scan without crash
    {
        auto scanner = std::make_unique<Scanner>();
        QSignalSpy pausedSpy(scanner.get(), &Scanner::scanPaused);
        QSignalSpy resumedSpy(scanner.get(), &Scanner::scanResumed);
        QSignalSpy stoppedSpy(scanner.get(), &Scanner::scanStopped);

        scanner->startScan(QStringLiteral("192.0.2.1-64"), opts);
        QVERIFY(scanner->isScanning());

        scanner->pauseScan();
        QVERIFY(scanner->isPaused());
        QCOMPARE(pausedSpy.count(), 1);

        scanner->resumeScan();
        QVERIFY(!scanner->isPaused());
        QCOMPARE(resumedSpy.count(), 1);

        scanner->stopScan();
        QVERIFY(!scanner->isScanning());
        QCOMPARE(stoppedSpy.count(), 1);

        // Start again and immediately destroy mid-scan
        scanner->startScan(QStringLiteral("192.0.2.1-64"), opts);
        scanner.reset();
        QTest::qWait(100);
    }
}

void TestOpenIPScanner::testLanguageManagerCaching()
{
    LanguageManager &lm = LanguageManager::instance();

    lm.setLanguageMode(LanguageMode::German);
    QCOMPARE(lm.resolvedLanguageMode(), LanguageMode::German);
    QCOMPARE(lm.translate("Ready"), QStringLiteral("Bereit"));
    QCOMPARE(lm.translate("License, Disclaimer && Notices"),
             QStringLiteral("Lizenz, Haftungsausschluss && Hinweise"));
    QCOMPARE(lm.translate("Disclaimer: All scan results and information are provided without warranty or guarantee of accuracy. For authorized network administration and diagnostic use only."),
             QStringLiteral("Hinweis: Alle Scan-Ergebnisse und Angaben erfolgen ohne Gewähr oder Garantie auf Richtigkeit. Ausschließlich für die autorisierte Netzwerkadministration und -diagnose bestimmt."));

    lm.setLanguageMode(LanguageMode::Dutch);
    QCOMPARE(lm.resolvedLanguageMode(), LanguageMode::Dutch);
    QCOMPARE(lm.translate("Ready"), QStringLiteral("Gereed"));
    QCOMPARE(lm.translate("License, Disclaimer && Notices"),
             QStringLiteral("Licentie, disclaimer && kennisgevingen"));
    QCOMPARE(lm.translate("Disclaimer: All scan results and information are provided without warranty or guarantee of accuracy. For authorized network administration and diagnostic use only."),
             QStringLiteral("Disclaimer: Alle scanresultaten en gegevens worden verstrekt zonder garantie op juistheid. Uitsluitend bedoeld voor geautoriseerd netwerkbeheer en -diagnose."));

    lm.setLanguageMode(LanguageMode::English);
    QCOMPARE(lm.resolvedLanguageMode(), LanguageMode::English);
    QCOMPARE(lm.translate("Ready"), QStringLiteral("Ready"));
}

void TestOpenIPScanner::testScanOptionsSaveLoad()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString iniPath = dir.filePath(QStringLiteral("opts.ini"));
    QSettings settings(iniPath, QSettings::IniFormat);

    ScanOptions opts;
    QCOMPARE(opts.enableArp, true);
    QCOMPARE(opts.enableIcmp, true);
    QCOMPARE(opts.enableTcpPing, true);
    QCOMPARE(opts.enableDns, true);
    QCOMPARE(opts.enableNetBios, true);
    QCOMPARE(opts.enableMdns, true);
    QCOMPARE(opts.enablePortScan, true);
    QCOMPARE(opts.enableShares, true);
    QCOMPARE(opts.enableOuiLookup, true);
    QCOMPARE(opts.enableSnmp, true);
    QCOMPARE(opts.enableIpv6, true);
    QCOMPARE(opts.enableNotifications, true);
    QCOMPARE(opts.persistScanResults, true);

    opts.applySpeedLevel(1);
    QCOMPARE(opts.maxThreads, 8);
    QCOMPARE(opts.pingTimeoutMs, 1500);

    opts.applySpeedLevel(5);
    QCOMPARE(opts.maxThreads, 128);
    QCOMPARE(opts.portTimeoutMs, 250);

    opts.maxThreads = 32;
    opts.ports = {22, 80, 443};
    opts.enableShares = false;
    opts.enableSnmp = false;
    opts.enableIpv6 = false;
    opts.enableNotifications = false;
    opts.persistScanResults = false;
    opts.save(settings);
    settings.sync();

    ScanOptions loaded;
    loaded.load(settings);
    QCOMPARE(loaded.maxThreads, 32);
    QCOMPARE(loaded.ports, QVector<quint16>({22, 80, 443}));
    QCOMPARE(loaded.enableShares, false);
    QCOMPARE(loaded.enableSnmp, false);
    QCOMPARE(loaded.enableIpv6, false);
    QCOMPARE(loaded.enableNotifications, false);
    QCOMPARE(loaded.persistScanResults, false);

    // Clamping out-of-range values
    settings.beginGroup(QStringLiteral("Scanner"));
    settings.setValue(QStringLiteral("maxThreads"), 9999);
    settings.setValue(QStringLiteral("pingTimeoutMs"), 5);
    settings.setValue(QStringLiteral("ports"), QStringLiteral("0,70000,80"));
    settings.endGroup();
    settings.sync();

    loaded.load(settings);
    QCOMPARE(loaded.maxThreads, 256);
    QCOMPARE(loaded.pingTimeoutMs, 100);
    QCOMPARE(loaded.ports, QVector<quint16>({80}));
}

void TestOpenIPScanner::testContinuousScanCyclesAndControls()
{
    Scanner scanner;
    scanner.setRepeatDelayMs(40);
    scanner.setContinuous(true);
    QVERIFY(scanner.isContinuous());

    ScanOptions opts;
    opts.maxThreads = 2;
    opts.pingTimeoutMs = 150;
    opts.portTimeoutMs = 150;
    opts.enableDns = false;
    opts.enableNetBios = false;
    opts.enableShares = false;
    opts.enableOuiLookup = false;
    opts.ports.clear();

    QSignalSpy cycleSpy(&scanner, &Scanner::scanCycleCompleted);
    QSignalSpy finishedSpy(&scanner, &Scanner::scanFinished);
    QSignalSpy pausedSpy(&scanner, &Scanner::scanPaused);
    QSignalSpy resumedSpy(&scanner, &Scanner::scanResumed);
    QSignalSpy stoppedSpy(&scanner, &Scanner::scanStopped);

    scanner.startScan(QStringLiteral("127.0.0.1"), opts);
    QTRY_VERIFY_WITH_TIMEOUT(cycleSpy.count() >= 2, 10000);
    QVERIFY(scanner.isScanning());
    QVERIFY(scanner.cycleCount() >= 2);
    QCOMPARE(finishedSpy.count(), 0);

    // Pause continuous scanning and confirm no further cycles start while paused
    scanner.pauseScan();
    QTRY_COMPARE_WITH_TIMEOUT(pausedSpy.count(), 1, 2000);
    const int cyclesWhilePaused = cycleSpy.count();
    QTest::qWait(150);
    QCOMPARE(cycleSpy.count(), cyclesWhilePaused);
    QVERIFY(scanner.isPaused());
    QVERIFY(scanner.isScanning());

    // Resume and verify cycling continues
    scanner.resumeScan();
    QTRY_COMPARE_WITH_TIMEOUT(resumedSpy.count(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(cycleSpy.count() > cyclesWhilePaused, 8000);

    // Turning off continuous finishes cleanly after current pass
    scanner.setContinuous(false);
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 8000);
    QVERIFY(!scanner.isScanning());
    QVERIFY(!scanner.isContinuous());

    // Explicit stop halts continuous scanning immediately
    scanner.setContinuous(true);
    const int beforeSecondRun = cycleSpy.count();
    scanner.startScan(QStringLiteral("127.0.0.1"), opts);
    QTRY_VERIFY_WITH_TIMEOUT(cycleSpy.count() > beforeSecondRun, 8000);
    scanner.stopScan();
    QCOMPARE(stoppedSpy.count(), 1);
    QVERIFY(!scanner.isScanning());
    const int cyclesAfterStop = cycleSpy.count();
    QTest::qWait(120);
    QCOMPARE(cycleSpy.count(), cyclesAfterStop);
}

void TestOpenIPScanner::testRemoteClientPreferencesSaveLoad()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString iniPath = dir.filePath(QStringLiteral("remote_prefs.ini"));
    QSettings settings(iniPath, QSettings::IniFormat);

    RemoteClientPreferences defaults;
    QCOMPARE(defaults.rdp.clientId, QStringLiteral("auto"));
    QCOMPARE(defaults.ssh.clientId, QStringLiteral("auto"));
    QCOMPARE(defaults.telnet.clientId, QStringLiteral("auto"));
    QCOMPARE(defaults.vnc.clientId, QStringLiteral("auto"));

    RemoteClientPreferences saved;
    saved.rdp.clientId = QStringLiteral("  mstsc  ");
    saved.ssh.clientId = QStringLiteral("custom");
    saved.ssh.customPath = QStringLiteral("  C:\\Tools\\ssh-wrapper.exe  ");
    saved.ssh.customArgs = QStringLiteral("  -i key.pem {target}  ");
    saved.telnet.clientId = QStringLiteral("teraterm");
    saved.telnet.customPath = QStringLiteral("ttermpro.exe");
    saved.telnet.customArgs = QStringLiteral("{host}:{port} /T=1");
    saved.vnc.clientId = QStringLiteral("tigervnc");
    saved.save(settings);
    settings.sync();

    RemoteClientPreferences loaded;
    loaded.load(settings);
    QCOMPARE(loaded.rdp.clientId, QStringLiteral("mstsc"));
    QCOMPARE(loaded.ssh.clientId, QStringLiteral("custom"));
    QCOMPARE(loaded.ssh.customPath, QStringLiteral("C:\\Tools\\ssh-wrapper.exe"));
    QCOMPARE(loaded.ssh.customArgs, QStringLiteral("-i key.pem {target}"));
    QCOMPARE(loaded.telnet.clientId, QStringLiteral("teraterm"));
    QCOMPARE(loaded.telnet.customPath, QStringLiteral("ttermpro.exe"));
    QCOMPARE(loaded.telnet.customArgs, QStringLiteral("{host}:{port} /T=1"));
    QCOMPARE(loaded.vnc.clientId, QStringLiteral("tigervnc"));

    // Empty client IDs fall back to "auto"
    settings.beginGroup(QStringLiteral("ExternalTools"));
    settings.setValue(QStringLiteral("rdpClient"), QStringLiteral("   "));
    settings.setValue(QStringLiteral("telnetClient"), QStringLiteral(""));
    settings.endGroup();
    settings.sync();

    RemoteClientPreferences fallbackLoaded;
    fallbackLoaded.load(settings);
    QCOMPARE(fallbackLoaded.rdp.clientId, QStringLiteral("auto"));
    QCOMPARE(fallbackLoaded.telnet.clientId, QStringLiteral("auto"));
}

void TestOpenIPScanner::testRemoteClientDiscoveryAndArgs()
{
    const quint32 ip = ipFromString(QStringLiteral("10.20.30.40"));

    // Available client presets should be populated and unique per protocol
    for (RemoteProtocol proto : {RemoteProtocol::Rdp, RemoteProtocol::Ssh, RemoteProtocol::Telnet, RemoteProtocol::Vnc}) {
        const QVector<RemoteClientOption> opts = Launcher::availableClients(proto);
        QVERIFY(!opts.isEmpty());
        QSet<QString> seenIds;
        for (const RemoteClientOption &opt : opts) {
            QVERIFY(!opt.id.isEmpty());
            QVERIFY(!opt.displayName.isEmpty());
            QVERIFY(!seenIds.contains(opt.id));
            seenIds.insert(opt.id);
        }
    }

    const QVector<RemoteClientOption> telnetOpts = Launcher::availableClients(RemoteProtocol::Telnet);
    const bool hasTelnetTerminal = std::any_of(telnetOpts.cbegin(), telnetOpts.cend(), [](const RemoteClientOption &opt) {
        return opt.id == QLatin1String("telnet-terminal");
    });
    QVERIFY(hasTelnetTerminal);

#ifdef Q_OS_WIN
    const QVector<RemoteClientOption> winRdp = Launcher::availableClients(RemoteProtocol::Rdp);
    const bool hasMstsc = std::any_of(winRdp.cbegin(), winRdp.cend(), [](const RemoteClientOption &opt) {
        return opt.id == QLatin1String("mstsc") && opt.installed;
    });
    QVERIFY(hasMstsc);
#endif

    // Smart per-binary default argument generation
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Rdp, QStringLiteral("C:\\Windows\\System32\\mstsc.exe"), QString(), ip, 3389),
             QStringList({QStringLiteral("/v:10.20.30.40")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Rdp, QStringLiteral("/usr/bin/remmina"), QString(), ip, 3390),
             QStringList({QStringLiteral("-c"), QStringLiteral("rdp://10.20.30.40:3390")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Ssh, QStringLiteral("putty.exe"), QString(), ip, 2222, QStringLiteral("admin")),
             QStringList({QStringLiteral("-ssh"), QStringLiteral("-P"), QStringLiteral("2222"), QStringLiteral("admin@10.20.30.40")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("putty.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("-telnet"), QStringLiteral("-P"), QStringLiteral("2323"), QStringLiteral("10.20.30.40")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("C:\\Program Files\\teraterm5\\ttermpro.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("10.20.30.40"), QStringLiteral("/P=2323"), QStringLiteral("/T=1")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("MobaXterm.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("-newtab"), QStringLiteral("telnet -r 10.20.30.40 2323")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("SecureCRT.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("/T"), QStringLiteral("/TELNET"), QStringLiteral("10.20.30.40"), QStringLiteral("2323")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("telnet.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("10.20.30.40"), QStringLiteral("2323")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("/usr/bin/telnet"), QString(), ip, 2323),
             QStringList({QStringLiteral("10.20.30.40"), QStringLiteral("2323")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Vnc, QStringLiteral("vncviewer.exe"), QString(), ip, 5901),
             QStringList({QStringLiteral("10.20.30.40::5901")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Vnc, QStringLiteral("gvncviewer"), QString(), ip, 5901),
             QStringList({QStringLiteral("10.20.30.40:5901")}));

    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Ssh, QStringLiteral("wt.exe"), QString(), ip, 2222, QStringLiteral("admin")),
             QStringList({QStringLiteral("--"), QStringLiteral("ssh"), QStringLiteral("-p"), QStringLiteral("2222"), QStringLiteral("admin@10.20.30.40")}));
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Telnet, QStringLiteral("wt.exe"), QString(), ip, 2323),
             QStringList({QStringLiteral("--"), QStringLiteral("telnet"), QStringLiteral("10.20.30.40"), QStringLiteral("2323")}));

    // Bare custom command names must NOT resolve from the current working directory (CWE-426)
    QTemporaryDir cwdDir;
    QVERIFY(cwdDir.isValid());
    const QString decoyName = QStringLiteral("openipscanner_cwd_decoy_test.exe");
    const QString decoyPath = cwdDir.filePath(decoyName);
    QFile decoyFile(decoyPath);
    QVERIFY(decoyFile.open(QIODevice::WriteOnly));
    decoyFile.write("decoy");
    decoyFile.close();
    const QString origCwd = QDir::currentPath();
    QVERIFY(QDir::setCurrent(cwdDir.path()));
    const QString resolvedBare = Launcher::resolveCustomExecutable(decoyName);
    QDir::setCurrent(origCwd);
    QCOMPARE(resolvedBare, QString());

    // Custom argument template substitution & empty {user}@ omission
    QCOMPARE(Launcher::buildCustomArguments(RemoteProtocol::Ssh,
                                            QStringLiteral("custom-ssh"),
                                            QStringLiteral("-p {port} \"{user}@{host}\" {uri}"),
                                            ip,
                                            2200,
                                            QString()),
             QStringList({QStringLiteral("-p"), QStringLiteral("2200"), QStringLiteral("10.20.30.40"), QStringLiteral("ssh://10.20.30.40:2200")}));
}

void TestOpenIPScanner::testLinuxLauncherHelpers()
{
    // 1. sanitizeLinuxChildEnvironment: OIS_ENV_SAVED=1 restoration mode
    {
        QProcessEnvironment env;
        env.insert(QStringLiteral("OIS_ENV_SAVED"), QStringLiteral("1"));
        env.insert(QStringLiteral("OIS_BUNDLE_DIR"), QStringLiteral("/tmp/.mount_OpenIP"));
        env.insert(QStringLiteral("APPDIR"), QStringLiteral("/tmp/.mount_OpenIP"));
        env.insert(QStringLiteral("APPIMAGE"), QStringLiteral("/home/user/OpenIPScanner.AppImage"));
        env.insert(QStringLiteral("OWD"), QStringLiteral("/home/user"));
        env.insert(QStringLiteral("OIS_ORIG_PATH"), QStringLiteral("/usr/local/bin:/usr/bin:/bin"));
        env.insert(QStringLiteral("PATH"), QStringLiteral("/tmp/.mount_OpenIP/usr/bin:/usr/local/bin:/usr/bin:/bin"));
        env.insert(QStringLiteral("OIS_ORIG_LD_LIBRARY_PATH"), QStringLiteral("/opt/custom/lib"));
        env.insert(QStringLiteral("LD_LIBRARY_PATH"), QStringLiteral("/tmp/.mount_OpenIP/usr/lib:/opt/custom/lib"));
        env.insert(QStringLiteral("OIS_ORIG_XDG_DATA_DIRS"), QStringLiteral("/usr/local/share:/usr/share"));
        env.insert(QStringLiteral("XDG_DATA_DIRS"), QStringLiteral("/tmp/.mount_OpenIP/usr/share:/usr/local/share:/usr/share"));
        env.insert(QStringLiteral("QT_PLUGIN_PATH"), QStringLiteral("/tmp/.mount_OpenIP/usr/plugins"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH"), QStringLiteral("/tmp/.mount_OpenIP/usr/plugins/platforms"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("xcb"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":0"));

        const QProcessEnvironment clean = Launcher::sanitizeLinuxChildEnvironment(env);
        QCOMPARE(clean.value(QStringLiteral("PATH")), QStringLiteral("/usr/local/bin:/usr/bin:/bin"));
        QCOMPARE(clean.value(QStringLiteral("LD_LIBRARY_PATH")), QStringLiteral("/opt/custom/lib"));
        QCOMPARE(clean.value(QStringLiteral("XDG_DATA_DIRS")), QStringLiteral("/usr/local/share:/usr/share"));
        QCOMPARE(clean.value(QStringLiteral("DISPLAY")), QStringLiteral(":0"));
        QVERIFY(!clean.contains(QStringLiteral("QT_PLUGIN_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("QT_QPA_PLATFORM")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_ENV_SAVED")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_BUNDLE_DIR")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_ORIG_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_ORIG_LD_LIBRARY_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_ORIG_XDG_DATA_DIRS")));
        QVERIFY(!clean.contains(QStringLiteral("APPIMAGE")));
        QVERIFY(!clean.contains(QStringLiteral("APPDIR")));
        QVERIFY(!clean.contains(QStringLiteral("OWD")));
    }

    // 2. sanitizeLinuxChildEnvironment: Flatpak scenario (OIS_ENV_SAVED=1 without OIS_ORIG_PATH / OIS_ORIG_XDG_DATA_DIRS)
    {
        QProcessEnvironment env;
        env.insert(QStringLiteral("OIS_ENV_SAVED"), QStringLiteral("1"));
        env.insert(QStringLiteral("OIS_BUNDLE_DIR"), QStringLiteral("/app"));
        env.insert(QStringLiteral("PATH"), QStringLiteral("/app/bin:/usr/bin:/bin"));
        env.insert(QStringLiteral("XDG_DATA_DIRS"), QStringLiteral("/app/share:/usr/local/share:/usr/share"));
        env.insert(QStringLiteral("LD_LIBRARY_PATH"), QStringLiteral("/app/lib:/usr/lib"));
        env.insert(QStringLiteral("QT_PLUGIN_PATH"), QStringLiteral("/app/plugins"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH"), QStringLiteral("/app/plugins/platforms"));

        const QProcessEnvironment clean = Launcher::sanitizeLinuxChildEnvironment(env);
        QCOMPARE(clean.value(QStringLiteral("PATH")), QStringLiteral("/usr/bin:/bin"));
        QCOMPARE(clean.value(QStringLiteral("XDG_DATA_DIRS")), QStringLiteral("/usr/local/share:/usr/share"));
        QVERIFY(!clean.contains(QStringLiteral("LD_LIBRARY_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("QT_PLUGIN_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("OIS_ENV_SAVED")));
    }

    // 3. sanitizeLinuxChildEnvironment: defensive mode without OIS_ENV_SAVED
    {
        QProcessEnvironment env;
        env.insert(QStringLiteral("LD_LIBRARY_PATH"),
                   QStringLiteral("/tmp/.mount_OpenIP/usr/lib:/app/lib:/tmp/openipscanner-appimage.xyz/usr/lib:/usr/local/lib"));
        env.insert(QStringLiteral("QT_PLUGIN_PATH"), QStringLiteral("/app/plugins:/tmp/.mount_OpenIP/usr/plugins"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH"), QStringLiteral("/app/plugins/platforms"));
        env.insert(QStringLiteral("PATH"), QStringLiteral("/tmp/.mount_OpenIP/usr/bin:/usr/bin:/bin"));

        const QProcessEnvironment clean = Launcher::sanitizeLinuxChildEnvironment(env);
        QCOMPARE(clean.value(QStringLiteral("LD_LIBRARY_PATH")), QStringLiteral("/usr/local/lib"));
        QCOMPARE(clean.value(QStringLiteral("PATH")), QStringLiteral("/usr/bin:/bin"));
        QVERIFY(!clean.contains(QStringLiteral("QT_PLUGIN_PATH")));
        QVERIFY(!clean.contains(QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH")));

        // Never drop PATH entirely if all entries matched bundle prefixes
        QProcessEnvironment pathOnlyBundle;
        pathOnlyBundle.insert(QStringLiteral("PATH"), QStringLiteral("/app/bin"));
        const QProcessEnvironment kept = Launcher::sanitizeLinuxChildEnvironment(pathOnlyBundle);
        QCOMPARE(kept.value(QStringLiteral("PATH")), QStringLiteral("/app/bin"));
    }

    // 4. buildLinuxTerminalArguments (including AppImage and Flatpak app IDs)
    const QStringList cmd = {QStringLiteral("sh"), QStringLiteral("-c"), QStringLiteral("ping 10.0.0.1; echo 'done'")};
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("xdg-terminal-exec"), {}, {}, cmd), cmd);
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("kitty"), {}, {}, cmd), cmd);
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("kitty-0.35.AppImage"), {}, {}, cmd), cmd);
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("foot"), {}, {}, cmd), cmd);

    for (const QString &t : {QStringLiteral("gnome-terminal"), QStringLiteral("kgx"),
                             QStringLiteral("gnome-console"), QStringLiteral("ptyxis"),
                             QStringLiteral("app.devsuite.Ptyxis"), QStringLiteral("org.gnome.Console")}) {
        QStringList expected = {QStringLiteral("--")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(t, {}, {}, cmd), expected);
    }

    for (const QString &t : {QStringLiteral("wezterm"), QStringLiteral("WezTerm-2024-x86_64.AppImage"),
                             QStringLiteral("org.wezfurlong.wezterm")}) {
        QStringList expected = {QStringLiteral("start"), QStringLiteral("--")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(t, {}, {}, cmd), expected);
    }

    for (const QString &t : {QStringLiteral("xfce4-terminal"), QStringLiteral("mate-terminal"),
                             QStringLiteral("terminator"), QStringLiteral("gnome-terminal.wrapper"),
                             QStringLiteral("xfce4-terminal.wrapper"), QStringLiteral("mate-terminal.wrapper")}) {
        QStringList expected = {QStringLiteral("-x")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(t, {}, {}, cmd), expected);
    }

    const QString expectedJoined = QStringLiteral("'sh' '-c' 'ping 10.0.0.1; echo '\\''done'\\'''");
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("tilix"), {}, {}, cmd),
             QStringList({QStringLiteral("-e"), expectedJoined}));
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("tilix.wrapper"), {}, {}, cmd),
             QStringList({QStringLiteral("-e"), expectedJoined}));
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("Tilix-1.9.AppImage"), {}, {}, cmd),
             QStringList({QStringLiteral("-e"), expectedJoined}));
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("blackbox"), {}, {}, cmd),
             QStringList({QStringLiteral("-c"), expectedJoined}));
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("blackbox-terminal"), {}, {}, cmd),
             QStringList({QStringLiteral("-c"), expectedJoined}));
    QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("com.raggesilver.BlackBox"), {}, {}, cmd),
             QStringList({QStringLiteral("-c"), expectedJoined}));

    for (const QString &t : {QStringLiteral("konsole"), QStringLiteral("org.kde.konsole"),
                             QStringLiteral("alacritty"), QStringLiteral("ghostty"),
                             QStringLiteral("xterm")}) {
        QStringList expected = {QStringLiteral("-e")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(t, {}, {}, cmd), expected);
    }

    {
        QStringList expected = {QStringLiteral("--tab"), QStringLiteral("--run")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("my-term"), {QStringLiteral("--tab")}, QStringLiteral("--run"), cmd),
                 expected);
    }
    {
        QStringList expected = {QStringLiteral("-e")};
        expected.append(cmd);
        QCOMPARE(Launcher::buildLinuxTerminalArguments(QStringLiteral("unknown-term"), {}, QString(), cmd), expected);
    }

    // 5. parseDesktopExecLine (including Snap, Flatpak --file-forwarding, and AppImage entries)
    QCOMPARE(Launcher::parseDesktopExecLine(QStringLiteral("env FOO=1 BAR=baz /usr/bin/konsole --separate %u")),
             QStringList({QStringLiteral("/usr/bin/konsole"), QStringLiteral("--separate")}));
    QCOMPARE(Launcher::parseDesktopExecLine(QStringLiteral("env BAMF_DESKTOP_FILE_HINT=/var/lib/snapd/desktop/applications/remmina_remmina.desktop /snap/bin/remmina %U")),
             QStringList({QStringLiteral("/snap/bin/remmina")}));
    QCOMPARE(Launcher::parseDesktopExecLine(QStringLiteral("\"/opt/My Terminal/myterm\" --flag %F @@u @@")),
             QStringList({QStringLiteral("/opt/My Terminal/myterm"), QStringLiteral("--flag")}));
    QCOMPARE(Launcher::parseDesktopExecLine(QStringLiteral("\"/home/user/Applications/RealVNC-Viewer.AppImage\" %u")),
             QStringList({QStringLiteral("/home/user/Applications/RealVNC-Viewer.AppImage")}));
    QCOMPARE(Launcher::parseDesktopExecLine(QStringLiteral("/usr/bin/flatpak run --branch=stable --arch=x86_64 --file-forwarding org.remmina.Remmina @@u %U @@")),
             QStringList({QStringLiteral("/usr/bin/flatpak"), QStringLiteral("run"),
                          QStringLiteral("--branch=stable"), QStringLiteral("--arch=x86_64"),
                          QStringLiteral("org.remmina.Remmina")}));
    QCOMPARE(Launcher::parseDesktopExecLine(QString()), QStringList());
}

void TestOpenIPScanner::testAppIconLoadedFromResource()
{
    const QIcon icon = AppIcons::appIcon();
    QVERIFY(!icon.isNull());
    // Must stay pixmap-backed so Qt 6.9 Wayland xdg-toplevel-icon-v1 transmits pixel buffers directly
    QVERIFY(icon.name().isEmpty());

    for (int sz : {16, 24, 32, 48, 64, 128, 256}) {
        const QPixmap px = icon.pixmap(sz, sz);
        QVERIFY2(!px.isNull(), qPrintable(QStringLiteral("Null pixmap at size %1").arg(sz)));
        QVERIFY2(px.width() > 0 && px.height() > 0,
                 qPrintable(QStringLiteral("Empty pixmap at size %1").arg(sz)));
    }
}

void TestOpenIPScanner::testLinuxDesktopIconIntegration()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    const QString userData = tempDir.filePath(QStringLiteral("user-data"));
    const QString hostData = tempDir.filePath(QStringLiteral("host-data"));
    const QString bundleDir = tempDir.filePath(QStringLiteral("bundle-appdir"));
    const QString appImageExec = QStringLiteral("/tmp/My Apps/OpenIPScanner.AppImage");
    const QString canonicalId = QStringLiteral("org.openipscanner.OpenIPScanner");
    const QString fallbackId = QStringLiteral("org.openipscanner.OpenIPScanner.appimage");
    const QString helperDesktop = userData + QStringLiteral("/applications/") + fallbackId + QStringLiteral(".desktop");
    const QString pngIcon = userData + QStringLiteral("/icons/hicolor/256x256/apps/org.openipscanner.OpenIPScanner.png");
    const QString svgIcon = userData + QStringLiteral("/icons/hicolor/scalable/apps/org.openipscanner.OpenIPScanner.svg");

    // 1. Flatpak must return canonical app id without writing anything
    {
        AppIcons::LinuxDesktopIconConfig cfg;
        cfg.isFlatpak = true;
        cfg.userDataDir = userData;
        cfg.hostDataDirs = {hostData};
        cfg.executablePath = appImageExec;
        QCOMPARE(AppIcons::ensureLinuxDesktopIconIntegration(cfg), canonicalId);
        QVERIFY(!QFileInfo::exists(helperDesktop));
        QVERIFY(!QFileInfo::exists(pngIcon));
    }

    // 2. Uninstalled AppImage writes icons + NoDisplay=true helper desktop file with escaped Exec and absolute Icon
    {
        AppIcons::LinuxDesktopIconConfig cfg;
        cfg.isFlatpak = false;
        cfg.userDataDir = userData;
        cfg.hostDataDirs = {hostData};
        cfg.executablePath = appImageExec;
        QCOMPARE(AppIcons::ensureLinuxDesktopIconIntegration(cfg), fallbackId);
        QVERIFY(QFileInfo::exists(pngIcon));
        QVERIFY(QFileInfo(pngIcon).size() > 0);
        QVERIFY(QFileInfo::exists(svgIcon));
        QVERIFY(QFileInfo(svgIcon).size() > 0);
        QVERIFY(QFileInfo::exists(helperDesktop));

        QFile f(helperDesktop);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(f.readAll());
        QVERIFY(text.contains(QStringLiteral("NoDisplay=true")));
        QVERIFY(text.contains(QStringLiteral("Exec=\"/tmp/My Apps/OpenIPScanner.AppImage\" %U")));
        const QString expectedIconLine = QStringLiteral("Icon=%1\n")
                                             .arg(QDir::cleanPath(QDir::fromNativeSeparators(pngIcon)));
        QVERIFY2(text.contains(expectedIconLine), qPrintable(text));
    }

    // 3. A .desktop file inside bundleDir must be ignored
    {
        const QString bundleShare = bundleDir + QStringLiteral("/usr/share");
        QVERIFY(QDir().mkpath(bundleShare + QStringLiteral("/applications")));
        QFile bf(bundleShare + QStringLiteral("/applications/") + canonicalId + QStringLiteral(".desktop"));
        QVERIFY(bf.open(QIODevice::WriteOnly));
        bf.write("[Desktop Entry]\nName=Bundled\n");
        bf.close();

        AppIcons::LinuxDesktopIconConfig cfg;
        cfg.isFlatpak = false;
        cfg.userDataDir = userData;
        cfg.hostDataDirs = {bundleShare, hostData};
        cfg.bundleDir = bundleDir;
        cfg.executablePath = appImageExec;
        QCOMPARE(AppIcons::ensureLinuxDesktopIconIntegration(cfg), fallbackId);
        QVERIFY(QFileInfo::exists(helperDesktop));
    }

    // 4. Real host .desktop file supersedes helper and removes the generated helper file
    {
        QVERIFY(QDir().mkpath(hostData + QStringLiteral("/applications")));
        QFile hf(hostData + QStringLiteral("/applications/") + canonicalId + QStringLiteral(".desktop"));
        QVERIFY(hf.open(QIODevice::WriteOnly));
        hf.write("[Desktop Entry]\nName=Installed\n");
        hf.close();

        AppIcons::LinuxDesktopIconConfig cfg;
        cfg.isFlatpak = false;
        cfg.userDataDir = userData;
        cfg.hostDataDirs = {hostData};
        cfg.executablePath = appImageExec;
        QCOMPARE(AppIcons::ensureLinuxDesktopIconIntegration(cfg), canonicalId);
        QVERIFY(!QFileInfo::exists(helperDesktop));
    }
}

void TestOpenIPScanner::testDesktopNotifierLogic()
{
    auto makeHost = [](const QString &ip, HostStatus status, const QString &name = QString(), const QString &vendor = QString()) {
        HostInfo h;
        h.ip = ipFromString(ip);
        h.status = status;
        h.hostName = name;
        h.vendor = vendor;
        return h;
    };

    // 1. Label formatting
    QCOMPARE(DesktopNotifier::formatDeviceLabel(makeHost(QStringLiteral("192.168.1.10"), HostStatus::Alive, QStringLiteral("nas.local"))),
             QStringLiteral("nas.local (192.168.1.10)"));
    QCOMPARE(DesktopNotifier::formatDeviceLabel(makeHost(QStringLiteral("192.168.1.11"), HostStatus::Alive, QStringLiteral("192.168.1.11"), QStringLiteral("Apple"))),
             QStringLiteral("192.168.1.11 (Apple)"));
    QCOMPARE(DesktopNotifier::formatDeviceLabel(makeHost(QStringLiteral("192.168.1.12"), HostStatus::Alive)),
             QStringLiteral("192.168.1.12"));

    DesktopNotifier notifier;
    notifier.setSystemDeliveryEnabled(false);
    notifier.setCoalesceDelayMs(0);

    QSignalSpy spy(&notifier, &DesktopNotifier::notificationDispatched);
    QVERIFY(spy.isValid());

    const QString rangeA = QStringLiteral("192.168.1.1-254");
    const HostInfo host1 = makeHost(QStringLiteral("192.168.1.10"), HostStatus::Alive, QStringLiteral("router.local"));
    const HostInfo host2 = makeHost(QStringLiteral("192.168.1.20"), HostStatus::Alive, QStringLiteral("phone.local"));
    const HostInfo host3 = makeHost(QStringLiteral("192.168.1.30"), HostStatus::Alive, QStringLiteral("laptop.local"));
    const HostInfo hostDead = makeHost(QStringLiteral("192.168.1.99"), HostStatus::Dead, QStringLiteral("dead.local"));

    // 2. Initial pass must never notify even when minimized
    notifier.onScanRangeStarted(rangeA);
    notifier.onHostDiscovered(host1, true);
    notifier.onHostDiscovered(hostDead, true);
    QCOMPARE(spy.count(), 0);

    // 3. Complete initial pass; already-known hosts must not notify
    notifier.onInitialPassCompleted({host1, hostDead});
    notifier.onHostDiscovered(host1, true);
    notifier.onHostDiscovered(hostDead, true);
    QCOMPARE(spy.count(), 0);

    // 4. New host while NOT minimized must not notify (and becomes known)
    notifier.onHostDiscovered(host2, false);
    QCOMPARE(spy.count(), 0);
    notifier.onHostDiscovered(host2, true);
    QCOMPARE(spy.count(), 0);

    // 5. New host while minimized notifies once with channel title and device name
    notifier.onHostDiscovered(host3, true);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("Device Found"));
    QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("New device: laptop.local (192.168.1.30)"));

    // Duplicate discovery must not notify again
    notifier.onHostDiscovered(host3, true);
    QCOMPARE(spy.count(), 1);

    // 6. Burst coalescing for 2 devices and 4 devices
    {
        const QPair<QString, QString> p2 = DesktopNotifier::formatNotification({
            makeHost(QStringLiteral("10.0.0.1"), HostStatus::Alive, QStringLiteral("a.local")),
            makeHost(QStringLiteral("10.0.0.2"), HostStatus::Alive, QStringLiteral("b.local"))
        });
        QCOMPARE(p2.first, QStringLiteral("Device Found (2)"));
        QCOMPARE(p2.second, QStringLiteral("2 new devices: a.local (10.0.0.1), b.local (10.0.0.2)"));

        const QPair<QString, QString> p4 = DesktopNotifier::formatNotification({
            makeHost(QStringLiteral("10.0.0.1"), HostStatus::Alive, QStringLiteral("a.local")),
            makeHost(QStringLiteral("10.0.0.2"), HostStatus::Alive, QStringLiteral("b.local")),
            makeHost(QStringLiteral("10.0.0.3"), HostStatus::Alive, QStringLiteral("c.local")),
            makeHost(QStringLiteral("10.0.0.4"), HostStatus::Alive, QStringLiteral("d.local"))
        });
        QCOMPARE(p4.first, QStringLiteral("Device Found (4)"));
        QCOMPARE(p4.second, QStringLiteral("4 new devices: a.local (10.0.0.1), b.local (10.0.0.2) and 2 more"));
    }

    // 7. Restoring window cancels pending coalesced notifications
    notifier.setCoalesceDelayMs(500);
    notifier.onHostDiscovered(makeHost(QStringLiteral("192.168.1.40"), HostStatus::Alive, QStringLiteral("tv.local")), true);
    notifier.onWindowRestored();
    QTest::qWait(600);
    QCOMPARE(spy.count(), 1);

    // 8. Changing range resets baseline
    notifier.setCoalesceDelayMs(0);
    notifier.onScanRangeStarted(QStringLiteral("10.0.0.1-254"));
    notifier.onHostDiscovered(makeHost(QStringLiteral("10.0.0.5"), HostStatus::Alive, QStringLiteral("srv.local")), true);
    QCOMPARE(spy.count(), 1);
    notifier.onInitialPassCompleted({makeHost(QStringLiteral("10.0.0.5"), HostStatus::Alive, QStringLiteral("srv.local"))});
    notifier.onHostDiscovered(makeHost(QStringLiteral("10.0.0.6"), HostStatus::Alive, QStringLiteral("pc.local")), true);
    QCOMPARE(spy.count(), 2);

    // 9. Clearing results resets baseline
    notifier.onResultsCleared();
    notifier.onHostDiscovered(makeHost(QStringLiteral("10.0.0.7"), HostStatus::Alive, QStringLiteral("cam.local")), true);
    QCOMPARE(spy.count(), 2);

    // 10. Disabling notifications suppresses dispatch
    notifier.onInitialPassCompleted({});
    notifier.setEnabled(false);
    QVERIFY(!notifier.isEnabled());
    notifier.onHostDiscovered(makeHost(QStringLiteral("10.0.0.8"), HostStatus::Alive, QStringLiteral("muted.local")), true);
    QCOMPARE(spy.count(), 2);
}

void TestOpenIPScanner::testIpv6ResolverAndUi()
{
    // Normalization & filtering
    QCOMPARE(Ipv6Resolver::normalizeIpv6(QStringLiteral("2001:0db8:0000:0000::0001")),
             QStringLiteral("2001:db8::1"));
    QCOMPARE(Ipv6Resolver::normalizeIpv6(QStringLiteral("fe80::1234%eth0")),
             QStringLiteral("fe80::1234"));
    QCOMPARE(Ipv6Resolver::normalizeIpv6(QStringLiteral("fe80::abcd%12")),
             QStringLiteral("fe80::abcd"));
    QCOMPARE(Ipv6Resolver::normalizeIpv6(QStringLiteral("[2001:db8::9]")),
             QStringLiteral("2001:db8::9"));
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("::1")).isEmpty());
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("::")).isEmpty());
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("ff02::1")).isEmpty());
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("::ffff:192.168.1.1")).isEmpty());
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("192.168.1.1")).isEmpty());
    QVERIFY(Ipv6Resolver::normalizeIpv6(QStringLiteral("not-an-ip")).isEmpty());

    // Ranking & deduplication: GUA > ULA > Link-Local
    const QStringList candidates = {
        QStringLiteral("fe80::1%eth0"),
        QStringLiteral("fd12:3456:789a::2"),
        QStringLiteral("2001:0DB8::1"),
        QStringLiteral("2001:db8::1"),
        QStringLiteral("::1"),
        QStringLiteral("ff02::1")
    };
    const QStringList ranked = Ipv6Resolver::rankAndDeduplicate(candidates);
    QCOMPARE(ranked, QStringList({QStringLiteral("2001:db8::1"),
                                  QStringLiteral("fd12:3456:789a::2"),
                                  QStringLiteral("fe80::1")}));
    QCOMPARE(Ipv6Resolver::selectBestIpv6(candidates), QStringLiteral("2001:db8::1"));

    // Linux `ip -6 neigh show` parser
    const QByteArray sampleNeigh =
        "2001:db8::10 dev eth0 lladdr aa:bb:cc:dd:ee:01 REACHABLE\n"
        "fe80::10 dev eth0 lladdr AA:BB:CC:DD:EE:01 STALE\n"
        "fe80::bad dev eth0 lladdr 11:22:33:44:55:66 FAILED\n"
        "fe80::inc dev eth0 INCOMPLETE\n"
        "ff02::1 dev eth0 lladdr 33:33:00:00:00:01 NOARP\n"
        "fd00::5 dev wlan0 lladdr 00:11:22:33:44:55 DELAY\n";
    const QHash<QString, QStringList> parsed = Ipv6Resolver::parseLinuxIpNeighOutput(sampleNeigh);
    QVERIFY(!parsed.contains(QStringLiteral("11:22:33:44:55:66")));
    QVERIFY(!parsed.contains(QStringLiteral("33:33:00:00:00:01")));
    QCOMPARE(parsed.value(QStringLiteral("AA:BB:CC:DD:EE:01")),
             QStringList({QStringLiteral("2001:db8::10"), QStringLiteral("fe80::10")}));
    QCOMPARE(parsed.value(QStringLiteral("00:11:22:33:44:55")),
             QStringList({QStringLiteral("fd00::5")}));

    // HostInfo JSON round-trip
    HostInfo h;
    h.ip = ipFromString(QStringLiteral("192.168.1.50"));
    h.status = HostStatus::Alive;
    h.hostName = QStringLiteral("nas.local");
    h.mac = QStringLiteral("AA:BB:CC:DD:EE:01");
    h.ipv6Addresses = {QStringLiteral("2001:db8::50"), QStringLiteral("fe80::50")};
    h.ipv6 = QStringLiteral("2001:db8::50");
    const HostInfo roundTripped = HostInfo::fromJson(h.toJson());
    QCOMPARE(roundTripped.ipv6, QStringLiteral("2001:db8::50"));
    QCOMPARE(roundTripped.ipv6Addresses, h.ipv6Addresses);

    // ResultsModel column ordering & tooltip
    QCOMPARE(static_cast<int>(ResultsModel::ColIpv6), static_cast<int>(ResultsModel::ColMac) + 1);
    ResultsModel model;
    model.addOrUpdateHost(h);
    const QModelIndex v6Idx = model.index(0, ResultsModel::ColIpv6);
    QCOMPARE(model.data(v6Idx, Qt::DisplayRole).toString(), QStringLiteral("2001:db8::50"));
    QCOMPARE(model.data(v6Idx, Qt::ToolTipRole).toString(), QStringLiteral("2001:db8::50\nfe80::50"));
    QCOMPARE(model.headerData(ResultsModel::ColIpv6, Qt::Horizontal, Qt::DisplayRole).toString(),
             QStringLiteral("IPv6 Address"));

    // HostFilterProxy searches primary & secondary IPv6 addresses
    HostFilterProxy proxy;
    proxy.setSourceModel(&model);
    proxy.setSearchText(QStringLiteral("2001:db8::50"));
    QCOMPARE(proxy.rowCount(), 1);
    proxy.setSearchText(QStringLiteral("fe80::50"));
    QCOMPARE(proxy.rowCount(), 1);
    proxy.setSearchText(QStringLiteral("fe80::ffff"));
    QCOMPARE(proxy.rowCount(), 0);
}

void TestOpenIPScanner::testMultiProtocolSharesAndTreeGrouping()
{
    auto appendU32 = [](QByteArray &b, quint32 v) {
        b.append(static_cast<char>((v >> 24) & 0xFF));
        b.append(static_cast<char>((v >> 16) & 0xFF));
        b.append(static_cast<char>((v >> 8) & 0xFF));
        b.append(static_cast<char>(v & 0xFF));
    };
    auto appendXdrStr = [&appendU32](QByteArray &b, const QByteArray &s) {
        appendU32(b, static_cast<quint32>(s.size()));
        b.append(s);
        while (b.size() % 4 != 0)
            b.append('\0');
    };

    // Valid ONC-RPC MOUNT EXPORT reply with 2 exports
    QByteArray xdr;
    appendU32(xdr, 0x12345678); // xid
    appendU32(xdr, 1);          // REPLY
    appendU32(xdr, 0);          // MSG_ACCEPTED
    appendU32(xdr, 0);          // verf flavor AUTH_NONE
    appendU32(xdr, 0);          // verf len 0
    appendU32(xdr, 0);          // SUCCESS

    // Export 1: /volume1/media -> 192.168.1.0/24, *
    appendU32(xdr, 1);
    appendXdrStr(xdr, "/volume1/media");
    appendU32(xdr, 1);
    appendXdrStr(xdr, "192.168.1.0/24");
    appendU32(xdr, 1);
    appendXdrStr(xdr, "*");
    appendU32(xdr, 0);

    // Export 2: /srv/backup -> (no groups)
    appendU32(xdr, 1);
    appendXdrStr(xdr, "/srv/backup");
    appendU32(xdr, 0);

    // End of exports
    appendU32(xdr, 0);

    const QVector<ShareInfo> nfs = Shares::parseNfsExportReply(xdr);
    QCOMPARE(nfs.size(), 2);
    QCOMPARE(nfs.at(0).name, QStringLiteral("/volume1/media"));
    QCOMPARE(nfs.at(0).remark, QStringLiteral("192.168.1.0/24, *"));
    QCOMPARE(nfs.at(0).protocol, QStringLiteral("NFS"));
    QCOMPARE(nfs.at(1).name, QStringLiteral("/srv/backup"));
    QCOMPARE(nfs.at(1).remark, QString());
    QCOMPARE(nfs.at(1).protocol, QStringLiteral("NFS"));

    // Truncated / malformed payloads must safely return empty
    QVERIFY(Shares::parseNfsExportReply(QByteArray()).isEmpty());
    QVERIFY(Shares::parseNfsExportReply(xdr.left(xdr.size() - 5)).isEmpty());

    // FTP MLSD parser (keeps only type=dir, skips cdir/pdir/file)
    const QByteArray mlsd =
        "type=cdir;modify=20260101000000; .\r\n"
        "type=pdir;modify=20260101000000; ..\r\n"
        "type=dir;modify=20260101000000; pub\r\n"
        "type=file;size=42; readme.txt\r\n"
        "type=dir;perm=el; images\r\n";
    const QVector<ShareInfo> ftpMlsd = Shares::parseFtpDirectoryListing(mlsd, true);
    QCOMPARE(ftpMlsd.size(), 2);
    QCOMPARE(ftpMlsd.at(0).name, QStringLiteral("pub"));
    QCOMPARE(ftpMlsd.at(0).protocol, QStringLiteral("FTP"));
    QCOMPARE(ftpMlsd.at(1).name, QStringLiteral("images"));

    // FTP NLST parser (skips . and ..)
    const QByteArray nlst = ".\r\n..\r\ndocs\r\nbackups\r\ndocs\r\n";
    const QVector<ShareInfo> ftpNlst = Shares::parseFtpDirectoryListing(nlst, false);
    QCOMPARE(ftpNlst.size(), 2);
    QCOMPARE(ftpNlst.at(0).name, QStringLiteral("docs"));
    QCOMPARE(ftpNlst.at(1).name, QStringLiteral("backups"));

    // HostInfo JSON round-trip preserves ShareInfo::protocol and defaults missing to SMB
    HostInfo hJson;
    hJson.ip = ipFromString(QStringLiteral("10.0.0.20"));
    hJson.status = HostStatus::Alive;
    hJson.shares = {
        {QStringLiteral("Media"), QStringLiteral("SMB share"), false, QStringLiteral("SMB")},
        {QStringLiteral("/export/data"), QStringLiteral("*"), false, QStringLiteral("NFS")},
        {QStringLiteral("pub"), QStringLiteral("Anonymous FTP"), false, QStringLiteral("FTP")}
    };
    const HostInfo rt = HostInfo::fromJson(hJson.toJson());
    QCOMPARE(rt.shares.size(), 3);
    QCOMPARE(rt.shares.at(0).protocol, QStringLiteral("SMB"));
    QCOMPARE(rt.shares.at(1).protocol, QStringLiteral("NFS"));
    QCOMPARE(rt.shares.at(2).protocol, QStringLiteral("FTP"));

    // ResultsModel child grouping: every detected protocol shown; ShareGroup only beneath owning protocol
    HostInfo h;
    h.ip = ipFromString(QStringLiteral("192.168.10.5"));
    h.status = HostStatus::Alive;
    h.services = {
        {80, QStringLiteral("HTTP"), QStringLiteral("nginx")},
        {445, QStringLiteral("SMB"), QString()},
        {2049, QStringLiteral("NFS"), QString()},
        {21, QStringLiteral("FTP"), QString()}
    };
    h.shares = {
        {QStringLiteral("Public"), QStringLiteral("Public folder"), false, QStringLiteral("SMB")},
        {QStringLiteral("HP"), QStringLiteral("Laser"), true, QStringLiteral("SMB")},
        {QStringLiteral("/volume1/nas"), QStringLiteral("*"), false, QStringLiteral("NFS")}
    };

    ResultsModel model;
    model.addOrUpdateHost(h);
    const QModelIndex root = model.index(0, 0);
    // Expected order: HTTP(80), SMB(445), ShareGroup(SMB), NFS(2049), ShareGroup(NFS), FTP(21)
    QCOMPARE(model.rowCount(root), 6);

    auto childType = [&](const QAbstractItemModel &m, const QModelIndex &p, int r) {
        return m.index(r, 0, p).data(ResultsModel::ItemTypeRole).toInt();
    };
    auto childPort = [&](const QAbstractItemModel &m, const QModelIndex &p, int r) {
        return m.index(r, 0, p).data(ResultsModel::ServicePortRole).toInt();
    };
    auto childProto = [&](const QAbstractItemModel &m, const QModelIndex &p, int r) {
        return m.index(r, 0, p).data(ResultsModel::ShareProtocolRole).toString();
    };

    QCOMPARE(childType(model, root, 0), static_cast<int>(ModelItemType::Service));
    QCOMPARE(childPort(model, root, 0), 80);
    QCOMPARE(childType(model, root, 1), static_cast<int>(ModelItemType::Service));
    QCOMPARE(childPort(model, root, 1), 445);
    QCOMPARE(childType(model, root, 2), static_cast<int>(ModelItemType::ShareGroup));
    QCOMPARE(childProto(model, root, 2), QStringLiteral("SMB"));
    QCOMPARE(model.index(2, 0, root).data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>().size(), 2);
    QCOMPARE(childType(model, root, 3), static_cast<int>(ModelItemType::Service));
    QCOMPARE(childPort(model, root, 3), 2049);
    QCOMPARE(childType(model, root, 4), static_cast<int>(ModelItemType::ShareGroup));
    QCOMPARE(childProto(model, root, 4), QStringLiteral("NFS"));
    QCOMPARE(model.index(4, 0, root).data(ResultsModel::ShareListRole).value<QVector<ShareInfo>>().size(), 1);
    QCOMPARE(childType(model, root, 5), static_cast<int>(ModelItemType::Service));
    QCOMPARE(childPort(model, root, 5), 21);

    // HostFilterProxy preserves exact child order in both Ascending and Descending sort
    HostFilterProxy proxy;
    proxy.setSourceModel(&model);
    for (const Qt::SortOrder order : {Qt::AscendingOrder, Qt::DescendingOrder}) {
        proxy.sort(ResultsModel::ColName, order);
        const QModelIndex pRoot = proxy.index(0, 0);
        QCOMPARE(proxy.rowCount(pRoot), 6);
        QCOMPARE(childPort(proxy, pRoot, 0), 80);
        QCOMPARE(childPort(proxy, pRoot, 1), 445);
        QCOMPARE(childType(proxy, pRoot, 2), static_cast<int>(ModelItemType::ShareGroup));
        QCOMPARE(childProto(proxy, pRoot, 2), QStringLiteral("SMB"));
        QCOMPARE(childPort(proxy, pRoot, 3), 2049);
        QCOMPARE(childType(proxy, pRoot, 4), static_cast<int>(ModelItemType::ShareGroup));
        QCOMPARE(childProto(proxy, pRoot, 4), QStringLiteral("NFS"));
        QCOMPARE(childPort(proxy, pRoot, 5), 21);
    }

    // Protocol search matches shares by protocol name
    proxy.setSearchText(QStringLiteral("NFS"));
    QCOMPARE(proxy.rowCount(), 1);
}

void TestOpenIPScanner::testIppAndPrinterDetection()
{
    auto appendU16 = [](QByteArray &b, quint16 v) {
        b.append(static_cast<char>((v >> 8) & 0xFF));
        b.append(static_cast<char>(v & 0xFF));
    };
    auto appendU32 = [](QByteArray &b, quint32 v) {
        b.append(static_cast<char>((v >> 24) & 0xFF));
        b.append(static_cast<char>((v >> 16) & 0xFF));
        b.append(static_cast<char>((v >> 8) & 0xFF));
        b.append(static_cast<char>(v & 0xFF));
    };
    auto appendAttr = [&appendU16](QByteArray &b, char tag, const QByteArray &name, const QByteArray &val) {
        b.append(tag);
        appendU16(b, static_cast<quint16>(name.size()));
        b.append(name);
        appendU16(b, static_cast<quint16>(val.size()));
        b.append(val);
    };

    // Valid binary IPP 1.1 response containing 2 printer-attributes groups
    QByteArray ipp;
    ipp.append(char(0x01)); ipp.append(char(0x01)); // version 1.1
    appendU16(ipp, 0x0000);                         // successful-ok
    appendU32(ipp, 1);                              // request-id
    ipp.append(char(0x01));                         // operation-attributes-tag
    appendAttr(ipp, char(0x47), "attributes-charset", "utf-8");
    appendAttr(ipp, char(0x48), "attributes-natural-language", "en");

    // Printer 1
    ipp.append(char(0x04)); // printer-attributes-tag
    appendAttr(ipp, char(0x42), "printer-name", "Office_LaserJet");
    appendAttr(ipp, char(0x41), "printer-make-and-model", "HP LaserJet Pro M404");
    appendAttr(ipp, char(0x41), "printer-info", "Room 201");

    // Printer 2
    ipp.append(char(0x04));
    appendAttr(ipp, char(0x42), "printer-name", "Color_Inkjet");
    appendAttr(ipp, char(0x41), "printer-make-and-model", "Canon MAXIFY");

    ipp.append(char(0x03)); // end-of-attributes-tag

    const QVector<ShareInfo> printers = Shares::parseIppPrintersResponse(ipp);
    QCOMPARE(printers.size(), 2);
    QCOMPARE(printers.at(0).name, QStringLiteral("Office_LaserJet"));
    QCOMPARE(printers.at(0).remark, QStringLiteral("HP LaserJet Pro M404 — Room 201"));
    QCOMPARE(printers.at(0).printer, true);
    QCOMPARE(printers.at(0).protocol, QStringLiteral("IPP"));
    QCOMPARE(printers.at(1).name, QStringLiteral("Color_Inkjet"));
    QCOMPARE(printers.at(1).remark, QStringLiteral("Canon MAXIFY"));
    QCOMPARE(printers.at(1).printer, true);
    QCOMPARE(printers.at(1).protocol, QStringLiteral("IPP"));

    // Truncated & error-status IPP payloads must safely return empty
    QVERIFY(Shares::parseIppPrintersResponse(QByteArray()).isEmpty());
    QVERIFY(Shares::parseIppPrintersResponse(ipp.left(ipp.size() - 6)).isEmpty());
    QByteArray ippErr = ipp;
    ippErr[2] = char(0x04);
    ippErr[3] = char(0x06); // client-error-not-found
    QVERIFY(Shares::parseIppPrintersResponse(ippErr).isEmpty());

    // HostInfo::isPrinter() across all supported printer signals
    HostInfo regular;
    regular.ip = ipFromString(QStringLiteral("10.0.0.1"));
    regular.status = HostStatus::Alive;
    regular.services = {{80, QStringLiteral("HTTP"), QString()}, {445, QStringLiteral("SMB"), QString()}};
    regular.shares = {{QStringLiteral("Data"), QString(), false, QStringLiteral("SMB")}};
    QVERIFY(!regular.isPrinter());

    for (const quint16 port : {quint16(515), quint16(631), quint16(9100)}) {
        HostInfo p;
        p.ip = ipFromString(QStringLiteral("10.0.0.2"));
        p.status = HostStatus::Alive;
        p.services = {{port, PortProbe::serviceNameForPort(port), QString()}};
        QVERIFY(p.isPrinter());
    }

    HostInfo smbPrinter;
    smbPrinter.ip = ipFromString(QStringLiteral("10.0.0.3"));
    smbPrinter.status = HostStatus::Alive;
    smbPrinter.services = {{445, QStringLiteral("SMB"), QString()}};
    smbPrinter.shares = {{QStringLiteral("HP_Shared"), QStringLiteral("Laser"), true, QStringLiteral("SMB")}};
    QVERIFY(smbPrinter.isPrinter());

    // ResultsModel groups IPP printers under Service(631) and keeps empty Service(631) plain
    HostInfo cupsHost;
    cupsHost.ip = ipFromString(QStringLiteral("10.0.0.4"));
    cupsHost.status = HostStatus::Alive;
    cupsHost.services = {{631, QStringLiteral("IPP (Printer)"), QStringLiteral("CUPS")}};
    cupsHost.shares = printers;

    HostInfo rawPrinter;
    rawPrinter.ip = ipFromString(QStringLiteral("10.0.0.5"));
    rawPrinter.status = HostStatus::Alive;
    rawPrinter.services = {{631, QStringLiteral("IPP (Printer)"), QString()},
                           {9100, QStringLiteral("RAW (Printer)"), QString()}};

    ResultsModel model;
    model.setHosts({cupsHost, rawPrinter});

    const QModelIndex cupsRoot = model.index(0, 0);
    QCOMPARE(model.rowCount(cupsRoot), 2);
    QCOMPARE(model.index(0, 0, cupsRoot).data(ResultsModel::ServicePortRole).toInt(), 631);
    QCOMPARE(model.index(1, 0, cupsRoot).data(ResultsModel::ItemTypeRole).toInt(),
             static_cast<int>(ModelItemType::ShareGroup));
    QCOMPARE(model.index(1, 0, cupsRoot).data(ResultsModel::ShareProtocolRole).toString(),
             QStringLiteral("IPP"));
    QVERIFY(!model.index(0, ResultsModel::ColStatus).data(Qt::DecorationRole).value<QIcon>().isNull());
    QVERIFY(model.index(0, ResultsModel::ColStatus).data(Qt::ToolTipRole).toString().contains(QStringLiteral("Printer")));

    const QModelIndex rawRoot = model.index(1, 0);
    QCOMPARE(model.rowCount(rawRoot), 2);
    QCOMPARE(model.index(0, 0, rawRoot).data(ResultsModel::ItemTypeRole).toInt(),
             static_cast<int>(ModelItemType::Service));
    QCOMPARE(model.index(1, 0, rawRoot).data(ResultsModel::ItemTypeRole).toInt(),
             static_cast<int>(ModelItemType::Service));
}

QTEST_MAIN(TestOpenIPScanner)
#include "TestOpenIPScanner.moc"
