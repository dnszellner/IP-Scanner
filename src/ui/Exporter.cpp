// SPDX-License-Identifier: GPL-3.0-or-later
#include "Exporter.h"
#include "CommentStore.h"
#include "ResultsModel.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTextStream>
#include <QXmlStreamWriter>

static QString resolvedComment(const HostInfo &h)
{
    if (!h.comment.isEmpty())
        return h.comment;
    QString c = CommentStore::instance().getComment(h.ipString());
    if (c.isEmpty() && !h.mac.isEmpty())
        c = CommentStore::instance().getComment(h.mac);
    return c;
}

static QString escapeCsv(const QString &field)
{
    QString s = field;
    auto isFormulaChar = [](QChar ch) {
        return ch == QLatin1Char('=') || ch == QLatin1Char('+') ||
               ch == QLatin1Char('-') || ch == QLatin1Char('@') ||
               ch == QLatin1Char('\t') || ch == QLatin1Char('\r') ||
               ch == QLatin1Char('\n');
    };

    // Prevent CSV / spreadsheet formula injection (CWE-1236) when opened in Excel / Calc
    if (!s.isEmpty()) {
        int nonWs = 0;
        while (nonWs < s.size() && s.at(nonWs).isSpace())
            ++nonWs;
        const bool leadingFormula = isFormulaChar(s.at(0)) || (nonWs < s.size() && isFormulaChar(s.at(nonWs)));
        if (leadingFormula) {
            s.prepend(QLatin1Char('\''));
        }
    }
    if (s.contains(QLatin1Char(',')) || s.contains(QLatin1Char(';')) ||
        s.contains(QLatin1Char('"')) || s.contains(QLatin1Char('\n')) ||
        s.contains(QLatin1Char('\r'))) {
        s.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QStringLiteral("\"%1\"").arg(s);
    }
    return s;
}

bool Exporter::exportCsv(const QString &filePath, const QVector<HostInfo> &hosts)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream out(&file);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    out.setEncoding(QStringConverter::Utf8);
#else
    out.setCodec("UTF-8");
#endif
    out.setGenerateByteOrderMark(true);

    // Header
    out << "Status,Name,IP,Manufacturer,MAC,IPv6,User,Workgroup,Ping (ms),Services,Shares,Comment\n";

    for (const HostInfo &h : hosts) {
        QStringList svcs;
        for (const ServiceInfo &s : h.services)
            svcs << QStringLiteral("%1:%2").arg(s.name).arg(s.port);

        QStringList shs;
        for (const ShareInfo &s : h.shares)
            shs << s.name;

        const QString statusStr = h.isLocalMachine
            ? QStringLiteral("Local")
            : (h.status == HostStatus::Alive ? QStringLiteral("Alive") : QStringLiteral("Dead"));

        out << escapeCsv(statusStr) << ","
            << escapeCsv(h.displayName()) << ","
            << escapeCsv(h.ipString()) << ","
            << escapeCsv(h.vendor) << ","
            << escapeCsv(h.mac) << ","
            << escapeCsv(h.ipv6) << ","
            << escapeCsv(h.netbiosUser) << ","
            << escapeCsv(h.workgroup) << ","
            << (h.rttMs >= 0 ? QString::number(h.rttMs) : QString()) << ","
            << escapeCsv(svcs.join(QLatin1String("; "))) << ","
            << escapeCsv(shs.join(QLatin1String("; "))) << ","
            << escapeCsv(resolvedComment(h)) << "\n";
    }
    out.flush();
    if (out.status() != QTextStream::Ok) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

bool Exporter::exportHtml(const QString &filePath, const QVector<HostInfo> &hosts)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream out(&file);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    out.setEncoding(QStringConverter::Utf8);
#else
    out.setCodec("UTF-8");
#endif

    int alive = 0;
    for (const HostInfo &h : hosts) {
        if (h.status == HostStatus::Alive)
            alive++;
    }

    const QString reportTitle = QCoreApplication::translate("Exporter", "OpenIPScanner Report");
    const QString metaLine = QCoreApplication::translate("Exporter", "Generated on %1 | Total Hosts: %2 | Alive: %3")
                                 .arg(QDateTime::currentDateTime().toString(Qt::ISODate))
                                 .arg(hosts.size())
                                 .arg(alive);

    out << "<!DOCTYPE html>\n<html>\n<head>\n"
        << "<meta charset=\"utf-8\">\n"
        << "<title>" << reportTitle.toHtmlEscaped() << "</title>\n"
        << "<style>\n"
        << "  body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif; background: #f4f6f9; color: #333; margin: 20px; }\n"
        << "  h1 { color: #1a365d; margin-bottom: 4px; }\n"
        << "  .meta { color: #666; margin-bottom: 20px; font-size: 14px; }\n"
        << "  table { width: 100%; border-collapse: collapse; background: #fff; box-shadow: 0 1px 3px rgba(0,0,0,0.1); border-radius: 6px; overflow: hidden; }\n"
        << "  th { background: #2b6cb0; color: #fff; text-align: left; padding: 10px 14px; font-size: 14px; }\n"
        << "  td { padding: 9px 14px; border-bottom: 1px solid #edf2f7; font-size: 13px; }\n"
        << "  tr:hover { background: #f7fafc; }\n"
        << "  .status-alive { color: #38a169; font-weight: bold; }\n"
        << "  .status-dead { color: #a0aec0; }\n"
        << "  .badge { background: #edf2f7; color: #4a5568; padding: 2px 6px; border-radius: 4px; font-size: 11px; margin-right: 4px; display: inline-block; margin-bottom: 2px; }\n"
        << "  .share-badge { background: #feebc8; color: #7b341e; padding: 2px 6px; border-radius: 4px; font-size: 11px; margin-right: 4px; display: inline-block; margin-bottom: 2px; }\n"
        << "  .disclaimer { color: #718096; margin-top: 16px; font-size: 12px; }\n"
        << "</style>\n</head>\n<body>\n";

    out << "<h1>" << reportTitle.toHtmlEscaped() << "</h1>\n"
        << "<div class=\"meta\">" << metaLine.toHtmlEscaped() << "</div>\n";

    out << "<table>\n<thead>\n<tr>\n"
        << "  <th>" << QCoreApplication::translate("Exporter", "Status").toHtmlEscaped()
        << "</th><th>" << QCoreApplication::translate("Exporter", "Name").toHtmlEscaped()
        << "</th><th>IP</th><th>" << QCoreApplication::translate("Exporter", "Manufacturer").toHtmlEscaped()
        << "</th><th>MAC</th><th>IPv6</th><th>" << QCoreApplication::translate("Exporter", "User").toHtmlEscaped()
        << "</th><th>" << QCoreApplication::translate("Exporter", "Services & Shares").toHtmlEscaped()
        << "</th><th>" << QCoreApplication::translate("Exporter", "Comments").toHtmlEscaped() << "</th>\n"
        << "</tr>\n</thead>\n<tbody>\n";

    for (const HostInfo &h : hosts) {
        const bool isAlive = (h.status == HostStatus::Alive);
        const QString statusStr = h.isLocalMachine
            ? QCoreApplication::translate("ResultsModel", "Local")
            : (isAlive
                ? (h.rttMs >= 0 ? QCoreApplication::translate("Exporter", "Alive (%1 ms)").arg(h.rttMs)
                                : QCoreApplication::translate("Exporter", "Alive"))
                : ResultsModel::formatDeadStatus(h.lastSeen));
        out << "<tr>\n"
            << "  <td class=\"" << (isAlive ? "status-alive" : "status-dead") << "\">"
            << statusStr.toHtmlEscaped()
            << "</td>\n"
            << "  <td><b>" << h.displayName().toHtmlEscaped() << "</b></td>\n"
            << "  <td>" << h.ipString().toHtmlEscaped() << "</td>\n"
            << "  <td>" << h.vendor.toHtmlEscaped() << "</td>\n"
            << "  <td><code>" << h.mac.toHtmlEscaped() << "</code></td>\n"
            << "  <td><code>" << h.ipv6.toHtmlEscaped() << "</code></td>\n"
            << "  <td>" << h.netbiosUser.toHtmlEscaped() << "</td>\n"
            << "  <td>\n";

        for (const ServiceInfo &s : h.services) {
            out << "    <span class=\"badge\">" << s.name.toHtmlEscaped() << " (" << s.port << ")</span>\n";
        }
        for (const ShareInfo &sh : h.shares) {
            out << "    <span class=\"share-badge\">"
                << (sh.printer ? "&#128424; " : "&#128193; ")
                << sh.name.toHtmlEscaped() << "</span>\n";
        }

        out << "  </td>\n"
            << "  <td>" << resolvedComment(h).toHtmlEscaped() << "</td>\n"
            << "</tr>\n";
    }

    const QString disclaimerLine = QCoreApplication::translate(
        "Exporter",
        "Disclaimer: All scan results and information are provided without warranty or guarantee of accuracy. "
        "For authorized network administration and diagnostic use only.");
    out << "</tbody>\n</table>\n"
        << "<div class=\"disclaimer\">" << disclaimerLine.toHtmlEscaped() << "</div>\n"
        << "</body>\n</html>\n";
    out.flush();
    if (out.status() != QTextStream::Ok) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

bool Exporter::exportXml(const QString &filePath, const QVector<HostInfo> &hosts)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QXmlStreamWriter xml(&file);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement(QStringLiteral("networkScan"));
    xml.writeAttribute(QStringLiteral("timestamp"), QDateTime::currentDateTime().toString(Qt::ISODate));

    for (const HostInfo &h : hosts) {
        xml.writeStartElement(QStringLiteral("host"));
        xml.writeTextElement(QStringLiteral("ip"), h.ipString());
        xml.writeTextElement(QStringLiteral("status"), h.status == HostStatus::Alive ? QStringLiteral("alive") : QStringLiteral("dead"));
        xml.writeTextElement(QStringLiteral("rtt"), QString::number(h.rttMs));
        xml.writeTextElement(QStringLiteral("name"), h.displayName());
        xml.writeTextElement(QStringLiteral("mac"), h.mac);
        xml.writeTextElement(QStringLiteral("ipv6"), h.ipv6);
        xml.writeTextElement(QStringLiteral("manufacturer"), h.vendor);
        xml.writeTextElement(QStringLiteral("user"), h.netbiosUser);
        xml.writeTextElement(QStringLiteral("workgroup"), h.workgroup);
        xml.writeTextElement(QStringLiteral("comment"), resolvedComment(h));

        if (!h.services.isEmpty()) {
            xml.writeStartElement(QStringLiteral("services"));
            for (const ServiceInfo &s : h.services) {
                xml.writeStartElement(QStringLiteral("service"));
                xml.writeAttribute(QStringLiteral("port"), QString::number(s.port));
                xml.writeAttribute(QStringLiteral("name"), s.name);
                xml.writeCharacters(s.detail);
                xml.writeEndElement();
            }
            xml.writeEndElement();
        }

        if (!h.shares.isEmpty()) {
            xml.writeStartElement(QStringLiteral("shares"));
            for (const ShareInfo &sh : h.shares) {
                xml.writeStartElement(QStringLiteral("share"));
                xml.writeAttribute(QStringLiteral("name"), sh.name);
                xml.writeAttribute(QStringLiteral("printer"), sh.printer ? QStringLiteral("true") : QStringLiteral("false"));
                xml.writeCharacters(sh.remark);
                xml.writeEndElement();
            }
            xml.writeEndElement();
        }

        xml.writeEndElement(); // host
    }

    xml.writeEndElement(); // networkScan
    xml.writeEndDocument();
    if (xml.hasError()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

bool Exporter::exportJson(const QString &filePath, const QVector<HostInfo> &hosts)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QJsonArray array;
    for (const HostInfo &h : hosts) {
        HostInfo copy = h;
        copy.comment = resolvedComment(h);
        array.append(copy.toJson());
    }

    const QJsonDocument doc(array);
    const QByteArray payload = doc.toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}
