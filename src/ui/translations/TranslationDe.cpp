// SPDX-License-Identifier: GPL-3.0-or-later
#include "TranslationCatalog.h"

namespace Translations {

const TranslationMap &germanCatalog()
{
    static const TranslationMap dict = {
        // Window & General
        {"OpenIPScanner", QStringLiteral("OpenIPScanner")},
        {"Ready", QStringLiteral("Bereit")},
        {"Results", QStringLiteral("Ergebnisse")},
        {"Results (%1)", QStringLiteral("Ergebnisse (%1)")},
        {"Favorites", QStringLiteral("Favoriten")},
        {"Favorites (%1)", QStringLiteral("Favoriten (%1)")},

        // Menu Bar
        {"&File", QStringLiteral("&Datei")},
        {"&Scan", QStringLiteral("&Scannen")},
        {"Scan", QStringLiteral("Scannen")},
        {"&Pause", QStringLiteral("&Pause")},
        {"&Resume", QStringLiteral("&Fortsetzen")},
        {"&Continuous", QStringLiteral("&Dauerhaft")},
        {"Continuous", QStringLiteral("Dauerhaft")},
        {"&Continuous Scan", QStringLiteral("&Dauerhafter Scan")},
        {"Stop", QStringLiteral("Stopp")},
        {"&Load IP Ranges...", QStringLiteral("IP-Bereiche &laden...")},
        {"&Export Results", QStringLiteral("Ergebnisse &exportieren")},
        {"Export as &CSV...", QStringLiteral("Als &CSV exportieren...")},
        {"Export as &HTML Report...", QStringLiteral("Als &HTML-Bericht exportieren...")},
        {"Export as &XML...", QStringLiteral("Als &XML exportieren...")},
        {"Export as &JSON...", QStringLiteral("Als &JSON exportieren...")},
        {"E&xit", QStringLiteral("&Beenden")},

        {"Explore Shared &Folders", QStringLiteral("Freigegebene &Ordner öffnen")},
        {"Open &HTTP", QStringLiteral("&HTTP öffnen")},
        {"Open &HTTPS", QStringLiteral("&HTTPS öffnen")},
        {"Open &FTP", QStringLiteral("&FTP öffnen")},
        {"Remote &Desktop (RDP)", QStringLiteral("Remote&desktop (RDP)")},
        {"&SSH (Terminal)", QStringLiteral("&SSH (Terminal)")},
        {"&Telnet", QStringLiteral("&Telnet")},
        {"&VNC", QStringLiteral("&VNC")},
        {"SSH", QStringLiteral("SSH")},
        {"VNC", QStringLiteral("VNC")},
        {"&Tools", QStringLiteral("&Werkzeuge")},
        {"&Live Ping...", QStringLiteral("&Live-Ping...")},
        {"Ping &Log...", QStringLiteral("Ping-&Log...")},
        {"Live &Traceroute...", QStringLiteral("Live-&Traceroute...")},
        {"&Wake-on-LAN", QStringLiteral("&Wake-on-LAN")},
        {"Remote &Shutdown / Restart...", QStringLiteral("Remote-&Herunterfahren / Neustart...")},

        {"&View", QStringLiteral("&Ansicht")},
        {"&Expand All", QStringLiteral("Alle &aufklappen")},
        {"&Collapse All", QStringLiteral("Alle &zuklappen")},
        {"Clear &Results", QStringLiteral("Ergebnisse &löschen")},

        {"&Extras", QStringLiteral("&Extras")},
        {"&Options...", QStringLiteral("&Optionen...")},
        {"&Help and About...", QStringLiteral("&Hilfe und Über...")},
        {"About &Qt...", QStringLiteral("Über &Qt...")},

        // Toolbar & Overflow
        {"Main Toolbar", QStringLiteral("Hauptwerkzeugleiste")},
        {"Automatic IP Range", QStringLiteral("Automatischer IP-Bereich")},
        {"Automatically detect active local subnet IP ranges", QStringLiteral("Aktive lokale Subnetz-IP-Bereiche automatisch erkennen")},
        {"IP Address Range", QStringLiteral("IP-Adressbereich")},
        {"IP Range (e.g. 192.168.1.1-254)", QStringLiteral("IP-Bereich (z. B. 192.168.1.1-254)")},
        {"IP address range to scan (e.g. 192.168.1.1-254 or 192.168.1.0/24)", QStringLiteral("Zu scannender IP-Adressbereich (z. B. 192.168.1.1-254 oder 192.168.1.0/24)")},
        {"Enter one or more IPv4 ranges or CIDR subnets to scan", QStringLiteral("Einen oder mehrere IPv4-Bereiche oder CIDR-Subnetze zum Scannen eingeben")},
        {"Start or stop scanning the specified IP range (Ctrl+Enter)", QStringLiteral("Scan des angegebenen IP-Bereichs starten oder stoppen (Strg+Eingabe)")},
        {"Pause or resume the active network scan", QStringLiteral("Aktiven Netzwerk-Scan pausieren oder fortsetzen")},
        {"Continuously repeat the scan until paused or stopped", QStringLiteral("Scan fortlaufend wiederholen, bis Pause oder Stopp gedrückt wird")},
        {"Pause", QStringLiteral("Pause")},
        {"Resume", QStringLiteral("Fortsetzen")},
        {"Scan Speed", QStringLiteral("Scan-Geschwindigkeit")},
        {"Scan Speed: 1 (Slow / Careful) to 5 (Fast)", QStringLiteral("Scan-Geschwindigkeit: 1 (Langsam / Gründlich) bis 5 (Schnell)")},
        {"Search Hosts", QStringLiteral("Hosts durchsuchen")},
        {"Search (IP, IPv6, Name, MAC, Vendor)...", QStringLiteral("Suchen (IP, IPv6, Name, MAC, Hersteller)...")},
        {"Filter results by IP, IPv6, name, MAC, vendor, or comment", QStringLiteral("Ergebnisse nach IP, IPv6, Name, MAC, Hersteller oder Kommentar filtern")},
        {"Filter results by IP, IPv6, name, MAC, vendor, or comment (Ctrl+F)", QStringLiteral("Ergebnisse nach IP, IPv6, Name, MAC, Hersteller oder Kommentar filtern (Strg+F)")},
        {"Host Status Filter", QStringLiteral("Statusfilter")},
        {"Filter displayed hosts by status", QStringLiteral("Angezeigte Hosts nach Status filtern")},
        {"Show All", QStringLiteral("Alle anzeigen")},
        {"Alive Only", QStringLiteral("Nur Aktive")},
        {"Dead Only", QStringLiteral("Nur Inaktive")},
        {"More", QStringLiteral("Mehr")},
        {"Additional toolbar controls and actions", QStringLiteral("Weitere Werkzeugleisten-Optionen und Aktionen")},
        {"Scanned network hosts, open ports, and shared folders", QStringLiteral("Gescannte Netzwerk-Hosts, offene Ports und freigegebene Ordner")},
        {"Saved favorite network hosts", QStringLiteral("Gespeicherte bevorzugte Netzwerk-Hosts")},
        {"Scan Status", QStringLiteral("Scan-Status")},
        {"Host Statistics", QStringLiteral("Host-Statistiken")},
        {"Scan Progress", QStringLiteral("Scan-Fortschritt")},

        // Context Menu & Copy Details
        {"Remove from Favorites", QStringLiteral("Aus Favoriten entfernen")},
        {"Add to Favorites", QStringLiteral("Zu Favoriten hinzufügen")},
        {"Edit Comment...", QStringLiteral("Kommentar bearbeiten...")},
        {"&Copy", QStringLiteral("&Kopieren")},
        {"Copy &Status", QStringLiteral("&Status kopieren")},
        {"Copy &Name", QStringLiteral("&Name kopieren")},
        {"Copy &IP", QStringLiteral("&IP kopieren")},
        {"Copy &Manufacturer", QStringLiteral("&Hersteller kopieren")},
        {"Copy &MAC Address", QStringLiteral("&MAC-Adresse kopieren")},
        {"Copy IPv&6 Address", QStringLiteral("IPv&6-Adresse kopieren")},
        {"Click to open", QStringLiteral("Zum Öffnen klicken")},
        {"Copied NFS export path to clipboard: %1", QStringLiteral("NFS-Exportpfad in Zwischenablage kopiert: %1")},
        {"Device Type: Printer / Print Server<br>", QStringLiteral("Gerätetyp: Drucker / Printserver<br>")},
        {"Printer", QStringLiteral("Drucker")},
        {"Copy &Comments", QStringLiteral("&Kommentare kopieren")},
        {"Copy &All Details", QStringLiteral("&Alle Details kopieren")},
        {"IP: %1\nName: %2\nStatus: %3\nMAC: %4\nVendor: %5\nUser: %6\nWorkgroup: %7\n",
         QStringLiteral("IP: %1\nName: %2\nStatus: %3\nMAC: %4\nHersteller: %5\nBenutzer: %6\nArbeitsgruppe: %7\n")},
        {"Comment: %1\n", QStringLiteral("Kommentar: %1\n")},
        {"Services:\n", QStringLiteral("Dienste:\n")},
        {"Shares:\n", QStringLiteral("Freigaben:\n")},
        {" (Printer)", QStringLiteral(" (Drucker)")},

        // Status Bar & Notifications
        {"Total: %1 | Alive: %2 | Dead: %3", QStringLiteral("Gesamt: %1 | Aktiv: %2 | Inaktiv: %3")},
        {"Detected %1 active subnets: %2", QStringLiteral("%1 aktive Subnetze erkannt: %2")},
        {"Subnet detected: %1", QStringLiteral("Subnetz erkannt: %1")},
        {"Invalid IP Range", QStringLiteral("Ungültiger IP-Bereich")},
        {"Please enter a valid IP address range (e.g. 192.168.1.1-254 or 192.168.1.0/24).",
         QStringLiteral("Bitte geben Sie einen gültigen IP-Adressbereich ein (z. B. 192.168.1.1-254 oder 192.168.1.0/24).")},
        {"Scanning %1 hosts...", QStringLiteral("Scanne %1 Hosts...")},
        {"Continuous scan (Pass %1): scanning %2 hosts...", QStringLiteral("Dauerhafter Scan (Durchlauf %1): Scanne %2 Hosts...")},
        {"Scanning: %1 of %2 (%3%)", QStringLiteral("Scanne: %1 von %2 (%3%)")},
        {"Continuous scan (Pass %1): %2 of %3 (%4%)", QStringLiteral("Dauerhafter Scan (Durchlauf %1): %2 von %3 (%4%)")},
        {"Continuous scan: Pass %1 complete (%2 alive). Next pass starting...",
         QStringLiteral("Dauerhafter Scan: Durchlauf %1 abgeschlossen (%2 aktiv). Nächster Durchlauf startet...")},
        {"Scan complete. %1 hosts alive.", QStringLiteral("Scan abgeschlossen. %1 Hosts aktiv.")},
        {"Scan paused", QStringLiteral("Scan pausiert")},
        {"Scan resumed", QStringLiteral("Scan fortgesetzt")},
        {"Scan stopped", QStringLiteral("Scan gestoppt")},
        {"Results cleared", QStringLiteral("Ergebnisse gelöscht")},
        {"Export CSV", QStringLiteral("CSV exportieren")},
        {"CSV Files (*.csv)", QStringLiteral("CSV-Dateien (*.csv)")},
        {"Export HTML Report", QStringLiteral("HTML-Bericht exportieren")},
        {"HTML Files (*.html *.htm)", QStringLiteral("HTML-Dateien (*.html *.htm)")},
        {"Export XML", QStringLiteral("XML exportieren")},
        {"XML Files (*.xml)", QStringLiteral("XML-Dateien (*.xml)")},
        {"Export JSON", QStringLiteral("JSON exportieren")},
        {"JSON Files (*.json)", QStringLiteral("JSON-Dateien (*.json)")},
        {"Exported to %1", QStringLiteral("Exportiert nach %1")},
        {"Export Error", QStringLiteral("Exportfehler")},
        {"Failed to write export file:\n%1", QStringLiteral("Exportdatei konnte nicht geschrieben werden:\n%1")},
        {"Load IP Ranges from file", QStringLiteral("IP-Bereiche aus Datei laden")},
        {"Text files (*.txt *.csv)", QStringLiteral("Textdateien (*.txt *.csv)")},
        {"File Too Large", QStringLiteral("Datei zu groß")},
        {"Selected file exceeds the 4 MB maximum size limit.", QStringLiteral("Die ausgewählte Datei überschreitet das Limit von 4 MB.")},
        {"Failed to open IP ranges file:\n%1", QStringLiteral("IP-Bereichsdatei konnte nicht geöffnet werden:\n%1")},
        {"No valid IP ranges were found in the selected file.", QStringLiteral("In der ausgewählten Datei wurden keine gültigen IP-Bereiche gefunden.")},
        {"Loaded %1 ranges from file", QStringLiteral("%1 Bereiche aus Datei geladen")},
        {"Edit Comment", QStringLiteral("Kommentar bearbeiten")},
        {"Comment for %1 (%2):", QStringLiteral("Kommentar für %1 (%2):")},
        {"Wake-on-LAN", QStringLiteral("Wake-on-LAN")},
        {"Cannot send Wake-on-LAN packet: MAC address for %1 is unknown.",
         QStringLiteral("Wake-on-LAN-Paket kann nicht gesendet werden: MAC-Adresse für %1 ist unbekannt.")},
        {"Wake-on-LAN magic packet sent to %1 (%2)", QStringLiteral("Wake-on-LAN Magic-Packet an %1 (%2) gesendet")},
        {"Failed to send magic packet.", QStringLiteral("Senden des Magic-Packets fehlgeschlagen.")},

        // ResultsModel
        {"Status", QStringLiteral("Status")},
        {"Name", QStringLiteral("Name")},
        {"Manufacturer", QStringLiteral("Hersteller")},
        {"MAC Address", QStringLiteral("MAC-Adresse")},
        {"IPv6 Address", QStringLiteral("IPv6-Adresse")},
        {"User", QStringLiteral("Benutzer")},
        {"Comments", QStringLiteral("Kommentare")},
        {"Local", QStringLiteral("Lokal")},
        {"Alive", QStringLiteral("Aktiv")},
        {"Dead", QStringLiteral("Inaktiv")},
        {"Dead (%1)", QStringLiteral("Inaktiv (%1)")},
        {"Open", QStringLiteral("Offen")},
        {"%1 (port %2)", QStringLiteral("%1 (Port %2)")},
        {"Shared Printer: %1", QStringLiteral("Freigegebener Drucker: %1")},
        {"Shared Folder: %1", QStringLiteral("Freigegebener Ordner: %1")},
        {"Vendor: %1<br>", QStringLiteral("Hersteller: %1<br>")},
        {"Workgroup: %1<br>", QStringLiteral("Arbeitsgruppe: %1<br>")},
        {"Last Online: %1<br>", QStringLiteral("Zuletzt online: %1<br>")},
        {"Detected By: %1", QStringLiteral("Erkannt durch: %1")},
        {"Private / Randomized MAC", QStringLiteral("Private / Zufällige MAC-Adresse")},

        // SettingsDialog (Options)
        {"Options", QStringLiteral("Optionen")},
        {"General", QStringLiteral("Allgemein")},
        {"Appearance && Theme", QStringLiteral("Darstellung && Sprache")},
        {"Appearance & Theme", QStringLiteral("Darstellung && Sprache")},
        {"Language:", QStringLiteral("Sprache:")},
        {"System (Follow OS Language)", QStringLiteral("System (Sprache des Betriebssystems)")},
        {"English", QStringLiteral("English (Englisch)")},
        {"Deutsch (German)", QStringLiteral("Deutsch")},
        {"Nederlands (Dutch)", QStringLiteral("Nederlands (Niederländisch)")},
        {"Color Theme:", QStringLiteral("Farbschema:")},
        {"System (Follow OS Theme)", QStringLiteral("System (Betriebssystem-Design)")},
        {"Light", QStringLiteral("Hell")},
        {"Dark", QStringLiteral("Dunkel")},
        {"Widget Style:", QStringLiteral("Oberflächenstil:")},
        {"Native OS Style", QStringLiteral("Nativer Betriebssystem-Stil")},
        {"Fusion (Cross-Platform Qt Style)", QStringLiteral("Fusion (Plattformübergreifender Qt-Stil)")},
        {"Scanning Speed / Accuracy", QStringLiteral("Scan-Geschwindigkeit / Genauigkeit")},
        {"Slow (High Accuracy)", QStringLiteral("Langsam (Hohe Genauigkeit)")},
        {"Fast", QStringLiteral("Schnell")},
        {"Advanced Performance", QStringLiteral("Erweiterte Leistungseinstellungen")},
        {"Maximum Threads:", QStringLiteral("Maximale Threads:")},
        {"Ping Timeout:", QStringLiteral("Ping-Zeitüberschreitung:")},
        {"Port Probe Timeout:", QStringLiteral("Port-Scan-Zeitüberschreitung:")},
        {"Notifications", QStringLiteral("Benachrichtigungen")},
        {"Notify when a new device is found (while minimized)", QStringLiteral("Benachrichtigen, wenn ein neues Gerät gefunden wird (im minimierten Zustand)")},
        {"History && Privacy", QStringLiteral("Verlauf && Datenschutz")},
        {"Remember scan results between sessions", QStringLiteral("Scan-Ergebnisse sitzungsübergreifend speichern")},
        {"Discovery", QStringLiteral("Erkennung")},
        {"Detection Features", QStringLiteral("Erkennungsfunktionen")},
        {"Enable ARP Resolution (LAN MAC && Host discovery)", QStringLiteral("ARP-Auflösung aktivieren (LAN-MAC- && Host-Erkennung)")},
        {"Enable ARP Resolution (LAN MAC & Host discovery)", QStringLiteral("ARP-Auflösung aktivieren (LAN-MAC- && Host-Erkennung)")},
        {"Enable ICMP Echo Ping", QStringLiteral("ICMP-Echo-Ping aktivieren")},
        {"Enable TCP Ping Fallback (For hosts blocking ICMP)", QStringLiteral("TCP-Ping-Fallback aktivieren (Für Hosts, die ICMP blockieren)")},
        {"Resolve Hostnames via Reverse DNS", QStringLiteral("Hostnamen per Reverse-DNS auflösen")},
        {"Query NetBIOS (Workstation name, User, Workgroup)", QStringLiteral("NetBIOS abfragen (Computername, Benutzer, Arbeitsgruppe)")},
        {"Query Multicast DNS (mDNS / RFC 6762 hostnames)", QStringLiteral("Multicast-DNS abfragen (mDNS / RFC 6762 Hostnamen)")},
        {"Resolve IPv6 Addresses (NDP, DNS AAAA && mDNS)", QStringLiteral("IPv6-Adressen auflösen (NDP, DNS AAAA && mDNS)")},
        {"Query SNMP sysName (UDP 161, community 'public')", QStringLiteral("SNMP-sysName abfragen (UDP 161, Community „public“)")},
        {"Scan Open TCP Ports && Grab Banners", QStringLiteral("Offene TCP-Ports scannen && Dienst-Banner abrufen")},
        {"Scan Open TCP Ports & Grab Banners", QStringLiteral("Offene TCP-Ports scannen && Dienst-Banner abrufen")},
        {"Enumerate Network Shares && Printers (SMB, NFS, IPP && Anonymous FTP)", QStringLiteral("Netzwerkfreigaben && Drucker auflösen (SMB, NFS, IPP && Anonymes FTP)")},
        {"On Windows, SMB share enumeration uses your Windows user context. Only enable this on trusted networks.",
         QStringLiteral("Unter Windows verwendet die SMB-Freigabeabfrage Ihren Windows-Benutzerkontext. Aktivieren Sie diese Option nur in vertrauenswürdigen Netzwerken.")},
        {"Resolve Hardware Manufacturer (MAC OUI Database)", QStringLiteral("Hardware-Hersteller ermitteln (MAC-OUI-Datenbank)")},
        {"Ports to Scan", QStringLiteral("Zu scannende Ports")},
        {"Reset to Default Ports", QStringLiteral("Auf Standard-Ports zurücksetzen")},
        {"Invalid Ports", QStringLiteral("Ungültige Ports")},
        {"No valid port numbers (1-65535) were entered. Default ports will be used.",
         QStringLiteral("Es wurden keine gültigen Portnummern (1-65535) eingegeben. Es werden die Standard-Ports verwendet.")},
        {"Browse...", QStringLiteral("Durchsuchen...")},
        {"Remote Tools", QStringLiteral("Remote-Programme")},
        {"Choose which client applications to launch for VNC, RDP, SSH, and Telnet connections. \"System Default\" honours your OS protocol handlers and automatically detects installed programs.",
         QStringLiteral("Wählen Sie aus, welche Client-Programme für VNC-, RDP-, SSH- und Telnet-Verbindungen gestartet werden. „Systemstandard“ berücksichtigt die OS-Protokollzuordnungen und erkennt installierte Programme automatisch.")},
        {"Program:", QStringLiteral("Programm:")},
        {"System Default (Auto-Detect)", QStringLiteral("Systemstandard (Automatisch)")},
        {"%1 (not detected)", QStringLiteral("%1 (nicht erkannt)")},
        {"Custom Program...", QStringLiteral("Benutzerdefiniertes Programm...")},
        {"OpenSSH (System Terminal)", QStringLiteral("OpenSSH (Systemterminal)")},
        {"Telnet (System Terminal)", QStringLiteral("Telnet (Systemterminal)")},
        {"Telnet", QStringLiteral("Telnet")},
        {"Executable:", QStringLiteral("Programmdatei:")},
        {"Path or command name", QStringLiteral("Pfad oder Befehlsname")},
        {"Arguments:", QStringLiteral("Argumente:")},
        {"Auto-detected, or e.g. /v:{host_port}", QStringLiteral("Automatisch, oder z. B. /v:{host_port}")},
        {"Auto-detected, or e.g. -ssh -P {port} {target}", QStringLiteral("Automatisch, oder z. B. -ssh -P {port} {target}")},
        {"Auto-detected, or e.g. -telnet -P {port} {host}", QStringLiteral("Automatisch, oder z. B. -telnet -P {port} {host}")},
        {"Auto-detected, or e.g. {host_vnc}", QStringLiteral("Automatisch, oder z. B. {host_vnc}")},
        {"Optional custom arguments. Supported placeholders: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Leave empty to detect sensible defaults automatically.",
         QStringLiteral("Optionale benutzerdefinierte Startargumente. Unterstützte Platzhalter: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Leer lassen für automatische Standardargumente.")},
        {"SSH Terminal", QStringLiteral("SSH-Terminal")},
        {"VNC Viewer", QStringLiteral("VNC-Viewer")},
        {"Select RDP Client Executable", QStringLiteral("RDP-Client-Programm auswählen")},
        {"Select SSH Client Executable", QStringLiteral("SSH-Client-Programm auswählen")},
        {"Select Telnet Client Executable", QStringLiteral("Telnet-Client-Programm auswählen")},
        {"Select VNC Viewer Executable", QStringLiteral("VNC-Viewer-Programm auswählen")},
        {"Programs (*.exe *.bat *.cmd);;All Files (*)", QStringLiteral("Programme (*.exe *.bat *.cmd);;Alle Dateien (*)")},
        {"All Files (*)", QStringLiteral("Alle Dateien (*)")},
        {"Reset Remote Tools to System Default", QStringLiteral("Remote-Programme auf Systemstandard zurücksetzen")},
        {"Detected: %1", QStringLiteral("Erkannt: %1")},
        {"Not detected on this system (OS protocol handlers will still be checked on launch)",
         QStringLiteral("Auf diesem System nicht erkannt (OS-Protokollhandler werden beim Start trotzdem geprüft)")},
        {"Not detected — install this client or select another option",
         QStringLiteral("Nicht erkannt — installieren Sie diesen Client oder wählen Sie eine andere Option")},
        {"Enter an executable path or command name above",
         QStringLiteral("Geben Sie oben einen Programmpfad oder Befehlsnamen ein")},
        {"Executable: %1", QStringLiteral("Programmdatei: %1")},
        {"Executable not found: %1", QStringLiteral("Programmdatei nicht gefunden: %1")},
        {"Custom Program Required", QStringLiteral("Benutzerdefiniertes Programm erforderlich")},
        {"Please specify an executable path or command for %1, or choose System Default.",
         QStringLiteral("Bitte geben Sie für „%1“ einen Programmpfad oder Befehl an, oder wählen Sie „Systemstandard“.")},
        {"Unable to load embedded license resource: %1", QStringLiteral("Eingebettete Lizenzdatei konnte nicht geladen werden: %1")},

        // Desktop Notifications
        {"Device Found", QStringLiteral("Gerät gefunden")},
        {"Device Found (%1)", QStringLiteral("Gerät gefunden (%1)")},
        {"New device: %1", QStringLiteral("Neues Gerät: %1")},
        {"%1 new devices: %2", QStringLiteral("%1 neue Geräte: %2")},
        {"%1, %2 and %3 more", QStringLiteral("%1, %2 und %3 weitere")},
        {"Show OpenIPScanner", QStringLiteral("OpenIPScanner anzeigen")},

        // Help & About Dialog
        {"Help & About OpenIPScanner", QStringLiteral("Hilfe & Über OpenIPScanner")},
        {"<p>Network scanner for Windows &amp; Linux.<br>Copyright &copy; 2026 Open IP Scanner Contributors &mdash; <a href=\"%1\">github.com/dnszellner/IP-Scanner</a></p>",
         QStringLiteral("<p>Netzwerk-Scanner für Windows &amp; Linux.<br>Copyright &copy; 2026 Open IP Scanner Contributors &mdash; <a href=\"%1\">github.com/dnszellner/IP-Scanner</a></p>")},
        {"Quick Guide && Features", QStringLiteral("Kurzanleitung && Funktionen")},
        {"Quick Guide & Features", QStringLiteral("Kurzanleitung && Funktionen")},
        {"<b>Supported IP Range Formats:</b>"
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
         "</ul>",
         QStringLiteral(
             "<b>Unterstützte IP-Bereichsformate:</b>"
             "<ul>"
             "  <li><b>Oktett-Bereich:</b> <code>192.168.1.1-254</code></li>"
             "  <li><b>Vollständiger Bereich:</b> <code>192.168.1.1-192.168.2.254</code></li>"
             "  <li><b>CIDR-Subnetz:</b> <code>192.168.1.0/24</code></li>"
             "  <li><b>Mehrere Bereiche:</b> <code>192.168.1.1-50, 10.0.0.1-20</code></li>"
             "</ul>"
             "<b>Funktionen &amp; Tastenkürzel:</b>"
             "<ul>"
             "  <li><b>Strg+Eingabe:</b> Scan starten / stoppen</li>"
             "  <li><b>F1:</b> Hilfe &amp; Über öffnen</li>"
             "  <li><b>Doppelklick auf Dienst / Host:</b> HTTP, HTTPS, FTP, Freigaben, RDP, SSH, Telnet oder VNC starten (oder Host-Details aufklappen)</li>"
             "  <li><b>Rechtsklick auf Host:</b> Kontextmenü für Remotedesktop, SSH, Telnet, VNC, Wake-on-LAN, Remote-Herunterfahren, Live-Ping/Traceroute, Favoriten &amp; Kommentare</li>"
             "</ul>")},
        {"License, Disclaimer && Notices", QStringLiteral("Lizenz, Haftungsausschluss && Hinweise")},
        {"License, Disclaimer & Notices", QStringLiteral("Lizenz, Haftungsausschluss && Hinweise")},
        {"<p>Licensed under the <b>GNU General Public License v3.0 or later (GPLv3+)</b>.</p>"
         "<p><b>Disclaimer (No Warranty &amp; No Liability):</b> This software, its documentation, and all scan results or displayed information are provided &quot;as is&quot;, without warranty of any kind and without guarantee of accuracy or completeness. The author and contributors assume no liability whatsoever for any damages, data loss, network disruptions, or legal consequences arising from the use or misuse of this software. Use is entirely at your own risk.</p>"
         "<p><b>Authorized &amp; Lawful Use Only:</b> OpenIPScanner is intended strictly for legitimate network administration and diagnostics on networks you own or are explicitly authorized to scan. Using this software for hacking, unauthorized scanning or access, or any illegal activity is strictly prohibited.</p>"
         "<p><b>Third-Party Components:</b></p>"
         "<ul>"
         "  <li><b>Qt Toolkit</b> &mdash; Copyright &copy; The Qt Company Ltd. and contributors (LGPLv3 / GPLv3).</li>"
         "  <li><b>IEEE OUI Registry &amp; Wireshark <code>manuf</code></b> &mdash; Copyright &copy; Gerald Combs and contributors (GPLv2+).</li>"
         "  <li><b>AppImageKit</b> &mdash; Copyright &copy; Simon Peter and contributors (MIT License).</li>"
         "</ul>",
         QStringLiteral(
             "<p>Lizenziert unter der <b>GNU General Public License v3.0 oder neuer (GPLv3+)</b>.</p>"
             "<p><b>Haftungs- &amp; Gewährleistungsausschluss:</b> Diese Software, ihre Dokumentation sowie sämtliche Scan-Ergebnisse und Angaben werden „wie besehen“ (<i>as is</i>) und <b>ohne jegliche Gewährleistung oder Garantie</b> auf Richtigkeit, Vollständigkeit oder Eignung bereitgestellt. Alle Angaben sind ohne Gewähr. Der Autor und die Mitwirkenden übernehmen keinerlei Haftung für direkte oder indirekte Schäden, Datenverlust, Netzwerkstörungen oder rechtliche Folgen aus der Nutzung oder dem Missbrauch dieser Software. Die Nutzung erfolgt ausschließlich auf eigene Gefahr.</p>"
             "<p><b>Nur autorisierte &amp; rechtmäßige Nutzung:</b> OpenIPScanner ist ausschließlich für die legitime Netzwerkadministration und -diagnose in Netzwerken bestimmt, die Ihnen gehören oder für deren Überprüfung eine ausdrückliche Genehmigung vorliegt. Die Verwendung für Hacking, unbefugtes Scannen oder Eindringen sowie sonstige illegale Zwecke ist strengstens untersagt.</p>"
             "<p><b>Drittanbieter-Komponenten:</b></p>"
             "<ul>"
             "  <li><b>Qt Toolkit</b> &mdash; Copyright &copy; The Qt Company Ltd. und Mitwirkende (LGPLv3 / GPLv3).</li>"
             "  <li><b>IEEE OUI Registry &amp; Wireshark <code>manuf</code></b> &mdash; Copyright &copy; Gerald Combs und Mitwirkende (GPLv2+).</li>"
             "  <li><b>AppImageKit</b> &mdash; Copyright &copy; Simon Peter und Mitwirkende (MIT-Lizenz).</li>"
             "</ul>")},
        {"Disclaimer: All scan results and information are provided without warranty or guarantee of accuracy. For authorized network administration and diagnostic use only.",
         QStringLiteral("Hinweis: Alle Scan-Ergebnisse und Angaben erfolgen ohne Gewähr oder Garantie auf Richtigkeit. Ausschließlich für die autorisierte Netzwerkadministration und -diagnose bestimmt.")},
        {"View License...", QStringLiteral("Lizenz anzeigen...")},
        {"Third-Party Notices...", QStringLiteral("Drittanbieter-Hinweise...")},
        {"About Qt...", QStringLiteral("Über Qt...")},
        {"GNU General Public License v3.0 (LICENSE)", QStringLiteral("GNU General Public License v3.0 (LICENSE)")},
        {"Third-Party Notices & Licenses", QStringLiteral("Drittanbieter-Hinweise & Lizenzen")},

        // Standard Dialog Buttons & Launcher Messages
        {"OK", QStringLiteral("OK")},
        {"&OK", QStringLiteral("&OK")},
        {"Cancel", QStringLiteral("Abbrechen")},
        {"&Cancel", QStringLiteral("&Abbrechen")},
        {"Close", QStringLiteral("Schließen")},
        {"&Close", QStringLiteral("&Schließen")},
        {"Yes", QStringLiteral("Ja")},
        {"&Yes", QStringLiteral("&Ja")},
        {"No", QStringLiteral("Nein")},
        {"&No", QStringLiteral("&Nein")},
        {"Apply", QStringLiteral("Anwenden")},
        {"Reset", QStringLiteral("Zurücksetzen")},
        {"Ping", QStringLiteral("Ping")},
        {"Ping monitoring running...", QStringLiteral("Ping-Monitoring läuft...")},
        {"Runtime:", QStringLiteral("Laufzeit:")},
        {"Target IP:", QStringLiteral("Ziel-IP:")},
        {"Log Folder:", QStringLiteral("Log-Ordner:")},
        {"Log File:", QStringLiteral("Speicherort:")},
        {"Press Ctrl+C to stop.", QStringLiteral("Drücken Sie Strg+C zum Beenden.")},
        {"Traceroute", QStringLiteral("Traceroute")},
        {"Could not open a terminal window.", QStringLiteral("Es konnte kein Terminalfenster geöffnet werden.")},
        {"Remote Desktop (RDP)", QStringLiteral("Remotedesktop (RDP)")},
        {"No compatible RDP client was found on this system.", QStringLiteral("Auf diesem System wurde kein kompatibler RDP-Client gefunden.")},
        {"No compatible SSH client or terminal was found on this system.", QStringLiteral("Auf diesem System wurde kein kompatibler SSH-Client oder Terminal gefunden.")},
        {"No compatible Telnet client or terminal was found on this system.", QStringLiteral("Auf diesem System wurde kein kompatibler Telnet-Client oder Terminal gefunden.")},
        {"No compatible VNC viewer was found on this system.", QStringLiteral("Auf diesem System wurde kein kompatibler VNC-Viewer gefunden.")},
        {"Restart", QStringLiteral("Neu starten")},

        // ShutdownDialog
        {"Remote Shutdown / Restart", QStringLiteral("Remote-Herunterfahren / Neustart")},
        {"Target Host:", QStringLiteral("Ziel-Host:")},
        {"Shutdown", QStringLiteral("Herunterfahren")},
        {"Abort previous shutdown", QStringLiteral("Vorheriges Herunterfahren abbrechen")},
        {"Action:", QStringLiteral("Aktion:")},
        {" seconds", QStringLiteral(" Sekunden")},
        {"Delay:", QStringLiteral("Verzögerung:")},
        {"Force running applications to close", QStringLiteral("Schließen laufender Anwendungen erzwingen")},
        {"System maintenance scheduled", QStringLiteral("Geplante Systemwartung")},
        {"Message:", QStringLiteral("Nachricht:")},
        {"Execute", QStringLiteral("Ausführen")},
        {"Confirm Remote Action", QStringLiteral("Remote-Aktion bestätigen")},
        {"Execute \"%1\" on %2?", QStringLiteral("„%1“ auf %2 ausführen?")},
        {"Success", QStringLiteral("Erfolg")},
        {"Remote action command sent successfully.", QStringLiteral("Remote-Befehl wurde erfolgreich gesendet.")},
        {"Error", QStringLiteral("Fehler")},
        {"Failed to start shutdown.exe.", QStringLiteral("shutdown.exe konnte nicht gestartet werden.")},
        {"Command timed out after 5 seconds.", QStringLiteral("Zeitüberschreitung nach 5 Sekunden beim Ausführen des Befehls.")},
        {"Failed to execute shutdown command:\n%1", QStringLiteral("Fehler beim Ausführen des Befehls:\n%1")},
        {"Remote Shutdown", QStringLiteral("Remote-Herunterfahren")},
        {"On Linux, remote shutdown requires RPC/SSH access.\n\nTarget: %1\nAction: %2",
         QStringLiteral("Unter Linux erfordert das Remote-Herunterfahren RPC-/SSH-Zugriff.\n\nZiel: %1\nAktion: %2")},

        // HTML Exporter
        {"OpenIPScanner Report", QStringLiteral("OpenIPScanner-Bericht")},
        {"Generated on %1 | Total Hosts: %2 | Alive: %3", QStringLiteral("Erstellt am %1 | Hosts gesamt: %2 | Aktiv: %3")},
        {"Services & Shares", QStringLiteral("Dienste & Freigaben")},
        {"Alive (%1 ms)", QStringLiteral("Aktiv (%1 ms)")}
    };
    return dict;
}

} // namespace Translations
