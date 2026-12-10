// SPDX-License-Identifier: GPL-3.0-or-later
#include "OuiDatabase.h"
#include "HostInfo.h"

#include <QCoreApplication>
#include <QFile>
#include <QReadLocker>
#include <QWriteLocker>
#include <cstring>

OuiDatabase &OuiDatabase::instance()
{
    static OuiDatabase s_instance;
    return s_instance;
}

static inline int hexDigitValByte(unsigned char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

static inline int hexDigitVal(QChar ch)
{
    const ushort u = ch.unicode();
    return (u <= 0x7F) ? hexDigitValByte(static_cast<unsigned char>(u)) : -1;
}

static bool parseOuiKeyBytes(const char *data, int len, quint32 *outKey)
{
    quint32 val = 0;
    int digits = 0;
    for (int i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(data[i]);
        if (c == ':' || c == '-' || c == '.') {
            if (digits == 0 || digits >= 6)
                return false;
            continue;
        }
        const int d = hexDigitValByte(c);
        if (d < 0 || digits >= 6)
            return false;
        val = (val << 4) | quint32(d);
        ++digits;
    }
    if (digits != 6)
        return false;
    *outKey = val;
    return true;
}

static bool parseOuiKeyForLookup(const QStringView mac, quint32 *outKey, bool *outAllZero)
{
    quint32 val = 0;
    int digits = 0;
    bool nonZeroAfterPrefix = false;

    for (int i = 0; i < mac.size(); ++i) {
        const QChar c = mac.at(i);
        if (c == QLatin1Char(':') || c == QLatin1Char('-') || c == QLatin1Char('.') || c.isSpace())
            continue;
        const int d = hexDigitVal(c);
        if (d < 0) {
            if (digits < 6)
                return false;
            break;
        }
        if (digits < 6) {
            val = (val << 4) | quint32(d);
            ++digits;
        } else if (d != 0) {
            nonZeroAfterPrefix = true;
        }
    }

    if (digits != 6)
        return false;
    *outKey = val;
    if (outAllZero)
        *outAllZero = (val == 0 && !nonZeroAfterPrefix);
    return true;
}

static quint32 parseOuiKey(const char *prefix)
{
    quint32 key = 0;
    int len = 0;
    while (prefix[len] != '\0')
        ++len;
    return parseOuiKeyBytes(prefix, len, &key) ? key : 0;
}

OuiDatabase::OuiDatabase()
{
    m_prefixes.reserve(42000);
    loadEmbeddedDefaults();

    // Load complete baked-in IEEE OUI database (40,000+ prefixes)
    loadExternalFile(QStringLiteral(":/oui.txt"));

    // Check fixed system paths for optional system OUI overrides
    const QStringList candidates = {
        QStringLiteral("/usr/share/wireshark/manuf"),
        QStringLiteral("/usr/share/ieee-data/oui.txt")
    };

    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            loadExternalFile(path);
            break;
        }
    }
}

QString OuiDatabase::lookup(const QString &mac) const
{
    quint32 key = 0;
    bool allZero = false;
    if (!parseOuiKeyForLookup(QStringView(mac), &key, &allZero) || allZero)
        return QString();

    {
        QReadLocker locker(&m_lock);
        const auto it = m_prefixes.constFind(key);
        if (it != m_prefixes.constEnd())
            return it.value();
    }

    // Check if the Locally Administered bit (bit 1 of first octet, 0x02) is set
    const quint8 firstOctet = quint8((key >> 16) & 0xFFu);
    if ((firstOctet & 0x02u) != 0 && (firstOctet & 0x01u) == 0) {
        return QStringLiteral("Private / Randomized MAC");
    }

    return QString();
}

int OuiDatabase::count() const
{
    QReadLocker locker(&m_lock);
    return m_prefixes.size();
}

bool OuiDatabase::loadExternalFile(const QString &filePath)
{
    QFile f(filePath);
    if (!f.exists() || f.size() > 16 * 1024 * 1024)
        return false;
    if (!f.open(QIODevice::ReadOnly))
        return false;

    const QByteArray raw = f.read(16 * 1024 * 1024);
    const char *buf = raw.constData();
    const int n = raw.size();

    QHash<quint32, QString> parsed;
    parsed.reserve(qMin(42000, n / 24 + 64));

    auto isAsciiSpace = [](char ch) {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\v' || ch == '\f';
    };

    int pos = 0;
    while (pos < n) {
        int lineEnd = raw.indexOf('\n', pos);
        if (lineEnd < 0)
            lineEnd = n;

        const int lineStart = pos;
        pos = lineEnd + 1;

        // Indented lines (e.g. IEEE oui.txt postal addresses) are never OUI key lines
        if (lineStart >= lineEnd || isAsciiSpace(buf[lineStart]) || buf[lineStart] == '#')
            continue;

        int end = lineEnd;
        while (end > lineStart && isAsciiSpace(buf[end - 1]))
            --end;

        int splitPos = lineStart;
        while (splitPos < end && !isAsciiSpace(buf[splitPos]))
            ++splitPos;

        if (splitPos - lineStart < 6)
            continue;

        quint32 key = 0;
        if (!parseOuiKeyBytes(buf + lineStart, splitPos - lineStart, &key))
            continue;

        int vStart = splitPos + 1;
        while (vStart < end && isAsciiSpace(buf[vStart]))
            ++vStart;
        if (vStart >= end)
            continue;

        // Skip IEEE oui.txt format markers "(hex)" or "(base 16)"
        if (end - vStart >= 5 && std::strncmp(buf + vStart, "(hex)", 5) == 0 &&
            (vStart + 5 == end || isAsciiSpace(buf[vStart + 5]))) {
            vStart += 5;
            while (vStart < end && isAsciiSpace(buf[vStart]))
                ++vStart;
        } else if (end - vStart >= 9 && std::strncmp(buf + vStart, "(base 16)", 9) == 0 &&
                   (vStart + 9 == end || isAsciiSpace(buf[vStart + 9]))) {
            vStart += 9;
            while (vStart < end && isAsciiSpace(buf[vStart]))
                ++vStart;
        }
        if (vStart >= end)
            continue;

        int vEnd = end;
        // Wireshark manuf lines may have: ShortName \t # Full Vendor Name
        int hashIdx = -1;
        for (int i = vStart; i < vEnd; ++i) {
            if (buf[i] == '#') {
                hashIdx = i;
                break;
            }
        }
        if (hashIdx != -1) {
            int fullStart = hashIdx + 1;
            while (fullStart < vEnd && isAsciiSpace(buf[fullStart]))
                ++fullStart;
            if (fullStart < vEnd) {
                vStart = fullStart;
            } else {
                vEnd = hashIdx;
                while (vEnd > vStart && isAsciiSpace(buf[vEnd - 1]))
                    --vEnd;
            }
        } else {
            int tabIdx = -1;
            for (int i = vStart; i < vEnd; ++i) {
                if (buf[i] == '\t') {
                    tabIdx = i;
                    break;
                }
            }
            if (tabIdx != -1) {
                int afterTab = tabIdx + 1;
                while (afterTab < vEnd && isAsciiSpace(buf[afterTab]))
                    ++afterTab;
                if (afterTab < vEnd)
                    vStart = afterTab;
            }
        }

        if (vStart < vEnd) {
            const QString vendor = sanitizeNetworkText(QString::fromUtf8(buf + vStart, vEnd - vStart), 128);
            if (!vendor.isEmpty())
                parsed.insert(key, vendor);
        }
    }

    QWriteLocker locker(&m_lock);
    for (auto it = parsed.constBegin(); it != parsed.constEnd(); ++it) {
        m_prefixes.insert(it.key(), it.value());
    }

    return true;
}

void OuiDatabase::loadEmbeddedDefaults()
{
    struct Entry { const char *prefix; const char *vendor; };
    static const Entry defaults[] = {
        // Virtualization
        { "00:05:69", "VMware, Inc." },
        { "00:0C:29", "VMware, Inc." },
        { "00:50:56", "VMware, Inc." },
        { "00:1C:42", "Parallels, Inc." },
        { "08:00:27", "Oracle VirtualBox" },
        { "00:15:5D", "Microsoft Hyper-V" },
        { "52:54:00", "QEMU / KVM" },

        // Apple
        { "00:03:93", "Apple, Inc." },
        { "00:05:02", "Apple, Inc." },
        { "00:0A:27", "Apple, Inc." },
        { "00:0A:95", "Apple, Inc." },
        { "00:11:24", "Apple, Inc." },
        { "00:14:51", "Apple, Inc." },
        { "00:17:F2", "Apple, Inc." },
        { "00:1B:63", "Apple, Inc." },
        { "00:1E:52", "Apple, Inc." },
        { "00:23:12", "Apple, Inc." },
        { "00:25:00", "Apple, Inc." },
        { "00:26:08", "Apple, Inc." },
        { "3C:07:54", "Apple, Inc." },
        { "3C:15:C2", "Apple, Inc." },
        { "40:6C:8F", "Apple, Inc." },
        { "70:81:EB", "Apple, Inc." },
        { "88:66:5A", "Apple, Inc." },
        { "A4:83:E7", "Apple, Inc." },
        { "AC:BC:32", "Apple, Inc." },
        { "BC:D1:77", "Apple, Inc." },
        { "C8:2A:14", "Apple, Inc." },
        { "F0:18:98", "Apple, Inc." },

        // Cisco
        { "00:00:0C", "Cisco Systems" },
        { "00:01:42", "Cisco Systems" },
        { "00:01:64", "Cisco Systems" },
        { "00:01:96", "Cisco Systems" },
        { "00:02:4A", "Cisco Systems" },
        { "00:02:7D", "Cisco Systems" },
        { "00:04:4D", "Cisco Systems" },
        { "00:05:32", "Cisco Systems" },
        { "00:0C:85", "Cisco Systems" },
        { "00:1D:71", "Cisco Systems" },
        { "00:24:97", "Cisco Systems" },

        // Intel
        { "00:02:B3", "Intel Corporation" },
        { "00:03:47", "Intel Corporation" },
        { "00:04:23", "Intel Corporation" },
        { "00:0E:0C", "Intel Corporation" },
        { "00:13:20", "Intel Corporation" },
        { "00:19:D1", "Intel Corporation" },
        { "00:1B:21", "Intel Corporation" },
        { "00:21:5C", "Intel Corporation" },
        { "00:21:6A", "Intel Corporation" },
        { "34:13:E8", "Intel Corporation" },
        { "48:51:B7", "Intel Corporation" },
        { "68:05:CA", "Intel Corporation" },
        { "8C:85:90", "Intel Corporation" },
        { "A4:4C:C8", "Intel Corporation" },

        // Dell
        { "00:06:5B", "Dell Inc." },
        { "00:08:74", "Dell Inc." },
        { "00:0B:DB", "Dell Inc." },
        { "00:14:22", "Dell Inc." },
        { "00:18:8B", "Dell Inc." },
        { "00:1A:A0", "Dell Inc." },
        { "18:03:73", "Dell Inc." },
        { "24:B6:FD", "Dell Inc." },
        { "44:A8:42", "Dell Inc." },
        { "B8:AC:6F", "Dell Inc." },
        { "F8:BC:12", "Dell Inc." },

        // HP / Hewlett Packard
        { "00:01:E6", "Hewlett Packard" },
        { "00:08:02", "Hewlett Packard" },
        { "00:0E:7F", "Hewlett Packard" },
        { "00:11:0A", "Hewlett Packard" },
        { "00:14:C2", "Hewlett Packard" },
        { "00:18:FE", "Hewlett Packard" },
        { "00:1E:0B", "Hewlett Packard" },
        { "10:60:4B", "Hewlett Packard" },
        { "3C:D9:2B", "Hewlett Packard" },
        { "70:5A:0F", "Hewlett Packard" },

        // Raspberry Pi
        { "B8:27:EB", "Raspberry Pi Foundation" },
        { "DC:A6:32", "Raspberry Pi Trading Ltd" },
        { "E4:5F:01", "Raspberry Pi Trading Ltd" },
        { "28:CD:C1", "Raspberry Pi Trading Ltd" },

        // Espressif (ESP8266 / ESP32)
        { "18:FE:34", "Espressif Systems" },
        { "24:0A:C4", "Espressif Systems" },
        { "24:62:AB", "Espressif Systems" },
        { "24:6F:28", "Espressif Systems" },
        { "30:AE:A4", "Espressif Systems" },
        { "4C:11:AE", "Espressif Systems" },
        { "5C:CF:7F", "Espressif Systems" },
        { "84:F3:EB", "Espressif Systems" },
        { "A4:CF:12", "Espressif Systems" },
        { "C4:4F:33", "Espressif Systems" },

        // TP-Link
        { "00:1D:0F", "TP-Link Technologies" },
        { "14:CC:20", "TP-Link Technologies" },
        { "18:A6:F7", "TP-Link Technologies" },
        { "30:B5:C2", "TP-Link Technologies" },
        { "50:C7:BF", "TP-Link Technologies" },
        { "60:32:B1", "TP-Link Technologies" },
        { "98:DA:C4", "TP-Link Technologies" },
        { "C0:4A:00", "TP-Link Technologies" },
        { "E8:48:B8", "TP-Link Technologies" },

        // AVM (FRITZ!Box)
        { "00:04:0E", "AVM Audiovisuelles MKTG" },
        { "00:1C:4A", "AVM Audiovisuelles MKTG" },
        { "34:31:C4", "AVM Audiovisuelles MKTG" },
        { "34:81:C4", "AVM Audiovisuelles MKTG" },
        { "44:4E:6D", "AVM Audiovisuelles MKTG" },
        { "9C:C7:D1", "AVM Audiovisuelles MKTG" },
        { "DC:39:6F", "AVM Audiovisuelles MKTG" },

        // Netgear
        { "00:09:5B", "Netgear Inc." },
        { "00:0F:B5", "Netgear Inc." },
        { "00:14:6C", "Netgear Inc." },
        { "00:1E:2A", "Netgear Inc." },
        { "20:4E:7F", "Netgear Inc." },
        { "84:1B:5E", "Netgear Inc." },

        // ASUS
        { "00:0C:6E", "ASUSTek Computer Inc." },
        { "00:1E:8C", "ASUSTek Computer Inc." },
        { "04:D9:F5", "ASUSTek Computer Inc." },
        { "10:7B:44", "ASUSTek Computer Inc." },
        { "2C:4D:54", "ASUSTek Computer Inc." },

        // Ubiquiti Networks
        { "00:15:6D", "Ubiquiti Networks Inc." },
        { "00:27:22", "Ubiquiti Networks Inc." },
        { "24:A4:3C", "Ubiquiti Networks Inc." },
        { "74:83:C2", "Ubiquiti Networks Inc." },
        { "B4:FB:E4", "Ubiquiti Networks Inc." },
        { "F0:9F:C2", "Ubiquiti Networks Inc." },

        // Synology & QNAP NAS
        { "00:11:32", "Synology Incorporated" },
        { "00:08:9B", "QNAP Systems, Inc." },
        { "24:5E:BE", "QNAP Systems, Inc." },

        // Samsung
        { "00:07:AB", "Samsung Electronics" },
        { "00:12:FB", "Samsung Electronics" },
        { "18:67:B0", "Samsung Electronics" },
        { "50:01:D9", "Samsung Electronics" },
        { "88:36:5F", "Samsung Electronics" },
        { "B4:07:F9", "Samsung Electronics" },

        // Google
        { "00:1A:11", "Google, Inc." },
        { "3C:5A:B4", "Google, Inc." },
        { "54:60:09", "Google, Inc." },
        { "94:EB:CD", "Google, Inc." },
        { "D8:6C:63", "Google, Inc." },

        // Amazon
        { "00:FC:8B", "Amazon Technologies Inc." },
        { "44:65:0D", "Amazon Technologies Inc." },
        { "68:54:5A", "Amazon Technologies Inc." },
        { "74:75:48", "Amazon Technologies Inc." },
        { "AC:63:BE", "Amazon Technologies Inc." },

        // Microsoft
        { "00:03:FF", "Microsoft Corporation" },
        { "00:12:5A", "Microsoft Corporation" },
        { "00:17:FA", "Microsoft Corporation" },
        { "28:18:78", "Microsoft Corporation" },
        { "70:6E:6D", "Microsoft Corporation" },

        // Printers: Brother, Canon, Epson, Xerox
        { "00:80:77", "Brother Industries, Ltd." },
        { "00:00:85", "Canon Inc." },
        { "00:00:48", "Seiko Epson Corp." },
        { "00:00:AA", "Xerox Corporation" },

        // Sonos
        { "00:0E:58", "Sonos, Inc." },
        { "48:A6:B8", "Sonos, Inc." },
        { "5C:AA:FD", "Sonos, Inc." },

        // Philips (Hue)
        { "00:17:88", "Philips Lighting BV" },
        { "EC:B5:FA", "Philips Lighting BV" },

        // Tuya Smart IoT
        { "10:2C:6B", "Tuya Smart Inc." },
        { "50:8A:06", "Tuya Smart Inc." },
        { "70:89:76", "Tuya Smart Inc." },

        // Huawei & Xiaomi
        { "00:18:82", "Huawei Technologies" },
        { "00:E0:FC", "Huawei Technologies" },
        { "28:6E:D4", "Xiaomi Communications" },
        { "64:09:80", "Xiaomi Communications" },

        // Lenovo
        { "00:03:0D", "Lenovo Mobile" },
        { "28:D2:44", "Lenovo" },
        { "E0:D5:5E", "Lenovo" }
    };

    const int total = sizeof(defaults) / sizeof(defaults[0]);
    for (int i = 0; i < total; ++i) {
        const quint32 key = parseOuiKey(defaults[i].prefix);
        if (key != 0) {
            m_prefixes.insert(key, QString::fromUtf8(defaults[i].vendor));
        }
    }
}
