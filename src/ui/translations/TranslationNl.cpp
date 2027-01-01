// SPDX-License-Identifier: GPL-3.0-or-later
#include "TranslationCatalog.h"

namespace Translations {

const TranslationMap &dutchCatalog()
{
    static const TranslationMap dict = {
        // Window & General
        {"OpenIPScanner", QStringLiteral("OpenIPScanner")},
        {"Ready", QStringLiteral("Gereed")},
        {"Results", QStringLiteral("Resultaten")},
        {"Results (%1)", QStringLiteral("Resultaten (%1)")},
        {"Favorites", QStringLiteral("Favorieten")},
        {"Favorites (%1)", QStringLiteral("Favorieten (%1)")},

        // Menu Bar
        {"&File", QStringLiteral("&Bestand")},
        {"&Scan", QStringLiteral("&Scannen")},
        {"Scan", QStringLiteral("Scannen")},
        {"&Pause", QStringLiteral("&Pauzeren")},
        {"&Resume", QStringLiteral("&Hervatten")},
        {"&Continuous", QStringLiteral("&Continu")},
        {"Continuous", QStringLiteral("Continu")},
        {"&Continuous Scan", QStringLiteral("&Continu scannen")},
        {"Stop", QStringLiteral("Stoppen")},
        {"&Load IP Ranges...", QStringLiteral("IP-bereiken &laden...")},
        {"&Export Results", QStringLiteral("Resultaten &exporteren")},
        {"Export as &CSV...", QStringLiteral("Exporteren als &CSV...")},
        {"Export as &HTML Report...", QStringLiteral("Exporteren als &HTML-rapport...")},
        {"Export as &XML...", QStringLiteral("Exporteren als &XML...")},
        {"Export as &JSON...", QStringLiteral("Exporteren als &JSON...")},
        {"E&xit", QStringLiteral("&Afsluiten")},

        {"Explore Shared &Folders", QStringLiteral("Gedeelde &mappen verkennen")},
        {"Open &HTTP", QStringLiteral("&HTTP openen")},
        {"Open &HTTPS", QStringLiteral("&HTTPS openen")},
        {"Open &FTP", QStringLiteral("&FTP openen")},
        {"Remote &Desktop (RDP)", QStringLiteral("Extern &bureaublad (RDP)")},
        {"&SSH (Terminal)", QStringLiteral("&SSH (Terminal)")},
        {"&Telnet", QStringLiteral("&Telnet")},
        {"&VNC", QStringLiteral("&VNC")},
        {"SSH", QStringLiteral("SSH")},
        {"VNC", QStringLiteral("VNC")},
        {"&Tools", QStringLiteral("H&ulpmiddelen")},
        {"&Live Ping...", QStringLiteral("&Live-ping...")},
        {"Ping &Log...", QStringLiteral("Ping-&log...")},
        {"Live &Traceroute...", QStringLiteral("Live-&traceroute...")},
        {"&Wake-on-LAN", QStringLiteral("&Wake-on-LAN")},
        {"Remote &Shutdown / Restart...", QStringLiteral("Op afstand &afsluiten / herstarten...")},

        {"&View", QStringLiteral("&Beeld")},
        {"&Expand All", QStringLiteral("Alles &uitklappen")},
        {"&Collapse All", QStringLiteral("Alles &inklappen")},
        {"Clear &Results", QStringLiteral("&Resultaten wissen")},

        {"&Extras", QStringLiteral("&Extra")},
        {"&Options...", QStringLiteral("&Opties...")},
        {"&Help and About...", QStringLiteral("&Help en over...")},
        {"About &Qt...", QStringLiteral("Over &Qt...")},

        // Toolbar & Overflow
        {"Main Toolbar", QStringLiteral("Hoofdwerkbalk")},
        {"Automatic IP Range", QStringLiteral("Automatisch IP-bereik")},
        {"Automatically detect active local subnet IP ranges", QStringLiteral("Actieve lokale subnet-IP-bereiken automatisch detecteren")},
        {"IP Address Range", QStringLiteral("IP-adresbereik")},
        {"IP Range (e.g. 192.168.1.1-254)", QStringLiteral("IP-bereik (bijv. 192.168.1.1-254)")},
        {"IP address range to scan (e.g. 192.168.1.1-254 or 192.168.1.0/24)", QStringLiteral("Te scannen IP-adresbereik (bijv. 192.168.1.1-254 of 192.168.1.0/24)")},
        {"Enter one or more IPv4 ranges or CIDR subnets to scan", QStringLiteral("Voer een of meer IPv4-bereiken of CIDR-subnetten in om te scannen")},
        {"Start or stop scanning the specified IP range (Ctrl+Enter)", QStringLiteral("Scannen van het opgegeven IP-bereik starten of stoppen (Ctrl+Enter)")},
        {"Pause or resume the active network scan", QStringLiteral("Actieve netwerkscan pauzeren of hervatten")},
        {"Continuously repeat the scan until paused or stopped", QStringLiteral("Scan continu herhalen totdat er op pauzeren of stoppen wordt gedrukt")},
        {"Pause", QStringLiteral("Pauzeren")},
        {"Resume", QStringLiteral("Hervatten")},
        {"Scan Speed", QStringLiteral("Scansnelheid")},
        {"Scan Speed: 1 (Slow / Careful) to 5 (Fast)", QStringLiteral("Scansnelheid: 1 (Langzaam / Nauwkeurig) tot 5 (Snel)")},
        {"Search Hosts", QStringLiteral("Hosts zoeken")},
        {"Search (IP, IPv6, Name, MAC, Vendor)...", QStringLiteral("Zoeken (IP, IPv6, naam, MAC, fabrikant)...")},
        {"Filter results by IP, IPv6, name, MAC, vendor, or comment", QStringLiteral("Resultaten filteren op IP, IPv6, naam, MAC, fabrikant of opmerking")},
        {"Filter results by IP, IPv6, name, MAC, vendor, or comment (Ctrl+F)", QStringLiteral("Resultaten filteren op IP, IPv6, naam, MAC, fabrikant of opmerking (Ctrl+F)")},
        {"Host Status Filter", QStringLiteral("Statusfilter")},
        {"Filter displayed hosts by status", QStringLiteral("Weergegeven hosts filteren op status")},
        {"Show All", QStringLiteral("Alles tonen")},
        {"Alive Only", QStringLiteral("Alleen actief")},
        {"Dead Only", QStringLiteral("Alleen inactief")},
        {"More", QStringLiteral("Meer")},
        {"Additional toolbar controls and actions", QStringLiteral("Extra werkbalkopties en acties")},
        {"Scanned network hosts, open ports, and shared folders", QStringLiteral("Gescande netwerkhosts, open poorten en gedeelde mappen")},
        {"Saved favorite network hosts", QStringLiteral("Opgeslagen favoriete netwerkhosts")},
        {"Scan Status", QStringLiteral("Scanstatus")},
        {"Host Statistics", QStringLiteral("Hoststatistieken")},
        {"Scan Progress", QStringLiteral("Scanvoortgang")},

        // Context Menu & Copy Details
        {"Remove from Favorites", QStringLiteral("Verwijderen uit favorieten")},
        {"Add to Favorites", QStringLiteral("Toevoegen aan favorieten")},
        {"Edit Comment...", QStringLiteral("Opmerking bewerken...")},
        {"&Copy", QStringLiteral("&Kopiëren")},
        {"Copy &Status", QStringLiteral("&Status kopiëren")},
        {"Copy &Name", QStringLiteral("&Naam kopiëren")},
        {"Copy &IP", QStringLiteral("&IP kopiëren")},
        {"Copy &Manufacturer", QStringLiteral("&Fabrikant kopiëren")},
        {"Copy &MAC Address", QStringLiteral("&MAC-adres kopiëren")},
        {"Copy IPv&6 Address", QStringLiteral("IPv&6-adres kopiëren")},
        {"Click to open", QStringLiteral("Klik om te openen")},
        {"Copied NFS export path to clipboard: %1", QStringLiteral("NFS-exportpad gekopieerd naar klembord: %1")},
        {"Device Type: Printer / Print Server<br>", QStringLiteral("Apparaattype: printer / printserver<br>")},
        {"Printer", QStringLiteral("Printer")},
        {"Copy &Comments", QStringLiteral("&Opmerkingen kopiëren")},
        {"Copy &All Details", QStringLiteral("&Alle details kopiëren")},
        {"IP: %1\nName: %2\nStatus: %3\nMAC: %4\nVendor: %5\nUser: %6\nWorkgroup: %7\n",
         QStringLiteral("IP: %1\nNaam: %2\nStatus: %3\nMAC: %4\nFabrikant: %5\nGebruiker: %6\nWerkgroep: %7\n")},
        {"Comment: %1\n", QStringLiteral("Opmerking: %1\n")},
        {"Services:\n", QStringLiteral("Services:\n")},
        {"Shares:\n", QStringLiteral("Gedeelde bronnen:\n")},
        {" (Printer)", QStringLiteral(" (Printer)")},

        // Status Bar & Notifications
        {"Total: %1 | Alive: %2 | Dead: %3", QStringLiteral("Totaal: %1 | Actief: %2 | Inactief: %3")},
        {"Detected %1 active subnets: %2", QStringLiteral("%1 actieve subnetten gedetecteerd: %2")},
        {"Subnet detected: %1", QStringLiteral("Subnet gedetecteerd: %1")},
        {"Invalid IP Range", QStringLiteral("Ongeldig IP-bereik")},
        {"Please enter a valid IP address range (e.g. 192.168.1.1-254 or 192.168.1.0/24).",
         QStringLiteral("Voer een geldig IP-adresbereik in (bijv. 192.168.1.1-254 of 192.168.1.0/24).")},
        {"Scanning %1 hosts...", QStringLiteral("%1 hosts scannen...")},
        {"Continuous scan (Pass %1): scanning %2 hosts...", QStringLiteral("Continue scan (Ronde %1): %2 hosts scannen...")},
        {"Scanning: %1 of %2 (%3%)", QStringLiteral("Scannen: %1 van %2 (%3%)")},
        {"Continuous scan (Pass %1): %2 of %3 (%4%)", QStringLiteral("Continue scan (Ronde %1): %2 van %3 (%4%)")},
        {"Continuous scan: Pass %1 complete (%2 alive). Next pass starting...",
         QStringLiteral("Continue scan: Ronde %1 voltooid (%2 actief). Volgende ronde wordt gestart...")},
        {"Scan complete. %1 hosts alive.", QStringLiteral("Scan voltooid. %1 hosts actief.")},
        {"Scan paused", QStringLiteral("Scan gepauzeerd")},
        {"Scan resumed", QStringLiteral("Scan hervat")},
        {"Scan stopped", QStringLiteral("Scan gestopt")},
        {"Results cleared", QStringLiteral("Resultaten gewist")},
        {"Export CSV", QStringLiteral("CSV exporteren")},
        {"CSV Files (*.csv)", QStringLiteral("CSV-bestanden (*.csv)")},
        {"Export HTML Report", QStringLiteral("HTML-rapport exporteren")},
        {"HTML Files (*.html *.htm)", QStringLiteral("HTML-bestanden (*.html *.htm)")},
        {"Export XML", QStringLiteral("XML exporteren")},
        {"XML Files (*.xml)", QStringLiteral("XML-bestanden (*.xml)")},
        {"Export JSON", QStringLiteral("JSON exporteren")},
        {"JSON Files (*.json)", QStringLiteral("JSON-bestanden (*.json)")},
        {"Exported to %1", QStringLiteral("Geëxporteerd naar %1")},
        {"Export Error", QStringLiteral("Exportfout")},
        {"Failed to write export file:\n%1", QStringLiteral("Kan exportbestand niet schrijven:\n%1")},
        {"Load IP Ranges from file", QStringLiteral("IP-bereiken laden uit bestand")},
        {"Text files (*.txt *.csv)", QStringLiteral("Tekstbestanden (*.txt *.csv)")},
        {"File Too Large", QStringLiteral("Bestand te groot")},
        {"Selected file exceeds the 4 MB maximum size limit.", QStringLiteral("Het geselecteerde bestand overschrijdt de maximale grootte van 4 MB.")},
        {"Failed to open IP ranges file:\n%1", QStringLiteral("Kan bestand met IP-bereiken niet openen:\n%1")},
        {"No valid IP ranges were found in the selected file.", QStringLiteral("Er zijn geen geldige IP-bereiken gevonden in het geselecteerde bestand.")},
        {"Loaded %1 ranges from file", QStringLiteral("%1 bereiken geladen uit bestand")},
        {"Edit Comment", QStringLiteral("Opmerking bewerken")},
        {"Comment for %1 (%2):", QStringLiteral("Opmerking voor %1 (%2):")},
        {"Wake-on-LAN", QStringLiteral("Wake-on-LAN")},
        {"Cannot send Wake-on-LAN packet: MAC address for %1 is unknown.",
         QStringLiteral("Kan Wake-on-LAN-pakket niet verzenden: MAC-adres voor %1 is onbekend.")},
        {"Wake-on-LAN magic packet sent to %1 (%2)", QStringLiteral("Wake-on-LAN Magic Packet verzonden naar %1 (%2)")},
        {"Failed to send magic packet.", QStringLiteral("Verzenden van Magic Packet is mislukt.")},

        // ResultsModel
        {"Status", QStringLiteral("Status")},
        {"Name", QStringLiteral("Naam")},
        {"Manufacturer", QStringLiteral("Fabrikant")},
        {"MAC Address", QStringLiteral("MAC-adres")},
        {"IPv6 Address", QStringLiteral("IPv6-adres")},
        {"User", QStringLiteral("Gebruiker")},
        {"Comments", QStringLiteral("Opmerkingen")},
        {"Local", QStringLiteral("Lokaal")},
        {"Alive", QStringLiteral("Actief")},
        {"Dead", QStringLiteral("Inactief")},
        {"Dead (%1)", QStringLiteral("Inactief (%1)")},
        {"Open", QStringLiteral("Open")},
        {"%1 (port %2)", QStringLiteral("%1 (poort %2)")},
        {"Shared Printer: %1", QStringLiteral("Gedeelde printer: %1")},
        {"Shared Folder: %1", QStringLiteral("Gedeelde map: %1")},
        {"Vendor: %1<br>", QStringLiteral("Fabrikant: %1<br>")},
        {"Workgroup: %1<br>", QStringLiteral("Werkgroep: %1<br>")},
        {"Last Online: %1<br>", QStringLiteral("Laatst online: %1<br>")},
        {"Detected By: %1", QStringLiteral("Gedetecteerd via: %1")},
        {"Private / Randomized MAC", QStringLiteral("Privé / Willekeurig MAC-adres")},

        // SettingsDialog (Options)
        {"Options", QStringLiteral("Opties")},
        {"General", QStringLiteral("Algemeen")},
        {"Appearance && Theme", QStringLiteral("Weergave && taal")},
        {"Appearance & Theme", QStringLiteral("Weergave && taal")},
        {"Language:", QStringLiteral("Taal:")},
        {"System (Follow OS Language)", QStringLiteral("Systeem (Taal van besturingssysteem)")},
        {"English", QStringLiteral("English (Engels)")},
        {"Deutsch (German)", QStringLiteral("Deutsch (Duits)")},
        {"Nederlands (Dutch)", QStringLiteral("Nederlands")},
        {"Color Theme:", QStringLiteral("Kleurthema:")},
        {"System (Follow OS Theme)", QStringLiteral("Systeem (Thema van besturingssysteem)")},
        {"Light", QStringLiteral("Licht")},
        {"Dark", QStringLiteral("Donker")},
        {"Widget Style:", QStringLiteral("Interfacestijl:")},
        {"Native OS Style", QStringLiteral("Standaardstijl van besturingssysteem")},
        {"Fusion (Cross-Platform Qt Style)", QStringLiteral("Fusion (Platformonafhankelijke Qt-stijl)")},
        {"Scanning Speed / Accuracy", QStringLiteral("Scansnelheid / Nauwkeurigheid")},
        {"Slow (High Accuracy)", QStringLiteral("Langzaam (Hoge nauwkeurigheid)")},
        {"Fast", QStringLiteral("Snel")},
        {"Advanced Performance", QStringLiteral("Geavanceerde prestaties")},
        {"Maximum Threads:", QStringLiteral("Maximaal aantal threads:")},
        {"Ping Timeout:", QStringLiteral("Ping-time-out:")},
        {"Port Probe Timeout:", QStringLiteral("Poortscan-time-out:")},
        {"Notifications", QStringLiteral("Meldingen")},
        {"Notify when a new device is found (while minimized)", QStringLiteral("Melding geven wanneer een nieuw apparaat wordt gevonden (indien geminimaliseerd)")},
        {"History && Privacy", QStringLiteral("Geschiedenis && privacy")},
        {"Remember scan results between sessions", QStringLiteral("Scanresultaten tussen sessies onthouden")},
        {"Discovery", QStringLiteral("Detectie")},
        {"Detection Features", QStringLiteral("Detectiefuncties")},
        {"Enable ARP Resolution (LAN MAC && Host discovery)", QStringLiteral("ARP-resolutie inschakelen (LAN-MAC- && hostdetectie)")},
        {"Enable ARP Resolution (LAN MAC & Host discovery)", QStringLiteral("ARP-resolutie inschakelen (LAN-MAC- && hostdetectie)")},
        {"Enable ICMP Echo Ping", QStringLiteral("ICMP-echo-ping inschakelen")},
        {"Enable TCP Ping Fallback (For hosts blocking ICMP)", QStringLiteral("TCP-ping-terugvaloptie inschakelen (voor hosts die ICMP blokkeren)")},
        {"Resolve Hostnames via Reverse DNS", QStringLiteral("Hostnamen omzetten via Reverse DNS")},
        {"Query NetBIOS (Workstation name, User, Workgroup)", QStringLiteral("NetBIOS opvragen (computernaam, gebruiker, werkgroep)")},
        {"Query Multicast DNS (mDNS / RFC 6762 hostnames)", QStringLiteral("Multicast DNS opvragen (mDNS / RFC 6762-hostnamen)")},
        {"Resolve IPv6 Addresses (NDP, DNS AAAA && mDNS)", QStringLiteral("IPv6-adressen opzoeken (NDP, DNS AAAA && mDNS)")},
        {"Query SNMP sysName (UDP 161, community 'public')", QStringLiteral("SNMP sysName opvragen (UDP 161, community 'public')")},
        {"Scan Open TCP Ports && Grab Banners", QStringLiteral("Open TCP-poorten scannen && servicebanners ophalen")},
        {"Scan Open TCP Ports & Grab Banners", QStringLiteral("Open TCP-poorten scannen && servicebanners ophalen")},
        {"Enumerate Network Shares && Printers (SMB, NFS, IPP && Anonymous FTP)", QStringLiteral("Netwerkshares && printers opzoeken (SMB, NFS, IPP && anonieme FTP)")},
        {"On Windows, SMB share enumeration uses your Windows user context. Only enable this on trusted networks.",
         QStringLiteral("Op Windows gebruikt de inventarisatie van gedeelde SMB-mappen uw Windows-gebruikerscontext. Schakel dit alleen in op vertrouwde netwerken.")},
        {"Resolve Hardware Manufacturer (MAC OUI Database)", QStringLiteral("Hardwarefabrikant bepalen (MAC OUI-database)")},
        {"Ports to Scan", QStringLiteral("Te scannen poorten")},
        {"Reset to Default Ports", QStringLiteral("Standaardpoorten herstellen")},
        {"Invalid Ports", QStringLiteral("Ongeldige poorten")},
        {"No valid port numbers (1-65535) were entered. Default ports will be used.",
         QStringLiteral("Er zijn geen geldige poortnummers (1-65535) ingevoerd. De standaardpoorten worden gebruikt.")},
        {"Browse...", QStringLiteral("Bladeren...")},
        {"Remote Tools", QStringLiteral("Externe clients")},
        {"Choose which client applications to launch for VNC, RDP, SSH, and Telnet connections. \"System Default\" honours your OS protocol handlers and automatically detects installed programs.",
         QStringLiteral("Kies welke clientprogramma's worden gestart voor VNC-, RDP-, SSH- en Telnet-verbindingen. \"Systeemstandaard\" respecteert de protocolkoppelingen van het besturingssysteem en detecteert geïnstalleerde programma's automatisch.")},
        {"Program:", QStringLiteral("Programma:")},
        {"System Default (Auto-Detect)", QStringLiteral("Systeemstandaard (automatisch)")},
        {"%1 (not detected)", QStringLiteral("%1 (niet gevonden)")},
        {"Custom Program...", QStringLiteral("Aangepast programma...")},
        {"OpenSSH (System Terminal)", QStringLiteral("OpenSSH (systeemterminal)")},
        {"Telnet (System Terminal)", QStringLiteral("Telnet (systeemterminal)")},
        {"Telnet", QStringLiteral("Telnet")},
        {"Executable:", QStringLiteral("Uitvoerbaar bestand:")},
        {"Path or command name", QStringLiteral("Pad of opdrachtnaam")},
        {"Arguments:", QStringLiteral("Argumenten:")},
        {"Auto-detected, or e.g. /v:{host_port}", QStringLiteral("Automatisch, of bijv. /v:{host_port}")},
        {"Auto-detected, or e.g. -ssh -P {port} {target}", QStringLiteral("Automatisch, of bijv. -ssh -P {port} {target}")},
        {"Auto-detected, or e.g. -telnet -P {port} {host}", QStringLiteral("Automatisch, of bijv. -telnet -P {port} {host}")},
        {"Auto-detected, or e.g. {host_vnc}", QStringLiteral("Automatisch, of bijv. {host_vnc}")},
        {"Optional custom arguments. Supported placeholders: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Leave empty to detect sensible defaults automatically.",
         QStringLiteral("Optionele aangepaste startargumenten. Ondersteunde tijdelijke aanduidingen: {host}, {port}, {host_port}, {host_vnc}, {user}, {target}, {uri}. Laat leeg om automatisch geschikte standaardwaarden te kiezen.")},
        {"SSH Terminal", QStringLiteral("SSH-terminal")},
        {"VNC Viewer", QStringLiteral("VNC-viewer")},
        {"Select RDP Client Executable", QStringLiteral("RDP-clientprogramma selecteren")},
        {"Select SSH Client Executable", QStringLiteral("SSH-clientprogramma selecteren")},
        {"Select Telnet Client Executable", QStringLiteral("Telnet-clientprogramma selecteren")},
        {"Select VNC Viewer Executable", QStringLiteral("VNC-viewerprogramma selecteren")},
        {"Programs (*.exe *.bat *.cmd);;All Files (*)", QStringLiteral("Programma's (*.exe *.bat *.cmd);;Alle bestanden (*)")},
        {"All Files (*)", QStringLiteral("Alle bestanden (*)")},
        {"Reset Remote Tools to System Default", QStringLiteral("Externe clients herstellen naar systeemstandaard")},
        {"Detected: %1", QStringLiteral("Gevonden: %1")},
        {"Not detected on this system (OS protocol handlers will still be checked on launch)",
         QStringLiteral("Niet gevonden op dit systeem (protocolhandlers van het besturingssysteem worden bij het starten nog wel gecontroleerd)")},
        {"Not detected — install this client or select another option",
         QStringLiteral("Niet gevonden — installeer deze client of kies een andere optie")},
        {"Enter an executable path or command name above",
         QStringLiteral("Voer hierboven een pad of opdrachtnaam in")},
        {"Executable: %1", QStringLiteral("Uitvoerbaar bestand: %1")},
        {"Executable not found: %1", QStringLiteral("Uitvoerbaar bestand niet gevonden: %1")},
        {"Custom Program Required", QStringLiteral("Aangepast programma vereist")},
        {"Please specify an executable path or command for %1, or choose System Default.",
         QStringLiteral("Geef een uitvoerbaar pad of opdracht op voor %1, of kies Systeemstandaard.")},
        {"Unable to load embedded license resource: %1", QStringLiteral("Kan ingesloten licentiebestand niet laden: %1")},

        // Desktop Notifications
        {"Device Found", QStringLiteral("Apparaat gevonden")},
        {"Device Found (%1)", QStringLiteral("Apparaat gevonden (%1)")},
        {"New device: %1", QStringLiteral("Nieuw apparaat: %1")},
        {"%1 new devices: %2", QStringLiteral("%1 nieuwe apparaten: %2")},
        {"%1, %2 and %3 more", QStringLiteral("%1, %2 en %3 meer")},
        {"Show OpenIPScanner", QStringLiteral("OpenIPScanner tonen")},

        // Help & About Dialog
        {"Help & About OpenIPScanner", QStringLiteral("Hulp & over OpenIPScanner")},
        {"<p>Network scanner for Windows &amp; Linux.<br>Copyright &copy; 2026 Open IP Scanner Contributors &mdash; <a href=\"%1\">github.com/dnszellner/IP-Scanner</a></p>",
         QStringLiteral("<p>Netwerkscanner voor Windows &amp; Linux.<br>Copyright &copy; 2026 Open IP Scanner Contributors &mdash; <a href=\"%1\">github.com/dnszellner/IP-Scanner</a></p>")},
        {"Quick Guide && Features", QStringLiteral("Snelstartgids && functies")},
        {"Quick Guide & Features", QStringLiteral("Snelstartgids && functies")},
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
             "<b>Ondersteunde IP-bereiknotaties:</b>"
             "<ul>"
             "  <li><b>Octetbereik:</b> <code>192.168.1.1-254</code></li>"
             "  <li><b>Volledig bereik:</b> <code>192.168.1.1-192.168.2.254</code></li>"
             "  <li><b>CIDR-subnet:</b> <code>192.168.1.0/24</code></li>"
             "  <li><b>Meerdere bereiken:</b> <code>192.168.1.1-50, 10.0.0.1-20</code></li>"
             "</ul>"
             "<b>Mogelijkheden &amp; sneltoetsen:</b>"
             "<ul>"
             "  <li><b>Ctrl+Enter:</b> Scan starten / stoppen</li>"
             "  <li><b>F1:</b> Hulp &amp; over openen</li>"
             "  <li><b>Dubbelklik op service / host:</b> HTTP, HTTPS, FTP, gedeelde mappen, RDP, SSH, Telnet of VNC starten (of hostdetails uitklappen)</li>"
             "  <li><b>Rechtsklik op host:</b> Contextmenu voor Extern bureaublad, SSH, Telnet, VNC, Wake-on-LAN, Op afstand afsluiten, Live-ping/traceroute, favorieten &amp; opmerkingen</li>"
             "</ul>")},
        {"License, Disclaimer && Notices", QStringLiteral("Licentie, disclaimer && kennisgevingen")},
        {"License, Disclaimer & Notices", QStringLiteral("Licentie, disclaimer && kennisgevingen")},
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
             "<p>Gelicentieerd onder de <b>GNU General Public License v3.0 of nieuwer (GPLv3+)</b>.</p>"
             "<p><b>Disclaimer (geen garantie &amp; geen aansprakelijkheid):</b> Deze software, de documentatie en alle scanresultaten of weergegeven gegevens worden geleverd &quot;zoals ze zijn&quot; (<i>as is</i>), zonder enige vorm van garantie op juistheid, volledigheid of geschiktheid. De auteur en bijdragers aanvaarden geen enkele aansprakelijkheid voor directe of indirecte schade, gegevensverlies, netwerkverstoringen of juridische gevolgen voortvloeiend uit het gebruik of misbruik van deze software. Gebruik is volledig op eigen risico.</p>"
             "<p><b>Alleen geautoriseerd &amp; rechtmatig gebruik:</b> OpenIPScanner is uitsluitend bedoeld voor legitiem netwerkbeheer en -diagnose op netwerken die u bezit of waarvoor u uitdrukkelijke toestemming hebt om te scannen. Het gebruik van deze software voor hacking, ongeautoriseerd scannen of toegang, of enige andere illegale activiteit is ten strengste verboden.</p>"
             "<p><b>Componenten van derden:</b></p>"
             "<ul>"
             "  <li><b>Qt Toolkit</b> &mdash; Copyright &copy; The Qt Company Ltd. en bijdragers (LGPLv3 / GPLv3).</li>"
             "  <li><b>IEEE OUI Registry &amp; Wireshark <code>manuf</code></b> &mdash; Copyright &copy; Gerald Combs en bijdragers (GPLv2+).</li>"
             "  <li><b>AppImageKit</b> &mdash; Copyright &copy; Simon Peter en bijdragers (MIT-licentie).</li>"
             "</ul>")},
        {"Disclaimer: All scan results and information are provided without warranty or guarantee of accuracy. For authorized network administration and diagnostic use only.",
         QStringLiteral("Disclaimer: Alle scanresultaten en gegevens worden verstrekt zonder garantie op juistheid. Uitsluitend bedoeld voor geautoriseerd netwerkbeheer en -diagnose.")},
        {"View License...", QStringLiteral("Licentie bekijken...")},
        {"Third-Party Notices...", QStringLiteral("Kennisgevingen van derden...")},
        {"About Qt...", QStringLiteral("Over Qt...")},
        {"GNU General Public License v3.0 (LICENSE)", QStringLiteral("GNU General Public License v3.0 (LICENSE)")},
        {"Third-Party Notices & Licenses", QStringLiteral("Kennisgevingen & licenties van derden")},

        // Standard Dialog Buttons & Launcher Messages
        {"OK", QStringLiteral("OK")},
        {"&OK", QStringLiteral("&OK")},
        {"Cancel", QStringLiteral("Annuleren")},
        {"&Cancel", QStringLiteral("&Annuleren")},
        {"Close", QStringLiteral("Sluiten")},
        {"&Close", QStringLiteral("&Sluiten")},
        {"Yes", QStringLiteral("Ja")},
        {"&Yes", QStringLiteral("&Ja")},
        {"No", QStringLiteral("Nee")},
        {"&No", QStringLiteral("&Nee")},
        {"Apply", QStringLiteral("Toepassen")},
        {"Reset", QStringLiteral("Standaardwaarden")},
        {"Ping", QStringLiteral("Ping")},
        {"Ping monitoring running...", QStringLiteral("Ping-monitoring actief...")},
        {"Runtime:", QStringLiteral("Looptijd:")},
        {"Target IP:", QStringLiteral("Doel-IP:")},
        {"Log Folder:", QStringLiteral("Logmap:")},
        {"Log File:", QStringLiteral("Logbestand:")},
        {"Press Ctrl+C to stop.", QStringLiteral("Druk op Ctrl+C om te stoppen.")},
        {"Traceroute", QStringLiteral("Traceroute")},
        {"Could not open a terminal window.", QStringLiteral("Kan geen terminalvenster openen.")},
        {"Remote Desktop (RDP)", QStringLiteral("Extern bureaublad (RDP)")},
        {"No compatible RDP client was found on this system.", QStringLiteral("Er is geen compatibele RDP-client gevonden op dit systeem.")},
        {"No compatible SSH client or terminal was found on this system.", QStringLiteral("Er is geen compatibele SSH-client of terminal gevonden op dit systeem.")},
        {"No compatible Telnet client or terminal was found on this system.", QStringLiteral("Er is geen compatibele Telnet-client of terminal gevonden op dit systeem.")},
        {"No compatible VNC viewer was found on this system.", QStringLiteral("Er is geen compatibele VNC-viewer gevonden op dit systeem.")},
        {"Restart", QStringLiteral("Herstarten")},

        // ShutdownDialog
        {"Remote Shutdown / Restart", QStringLiteral("Op afstand afsluiten / herstarten")},
        {"Target Host:", QStringLiteral("Doelhost:")},
        {"Shutdown", QStringLiteral("Afsluiten")},
        {"Abort previous shutdown", QStringLiteral("Vorige afsluitopdracht afbreken")},
        {"Action:", QStringLiteral("Actie:")},
        {" seconds", QStringLiteral(" seconden")},
        {"Delay:", QStringLiteral("Vertraging:")},
        {"Force running applications to close", QStringLiteral("Actieve toepassingen geforceerd sluiten")},
        {"System maintenance scheduled", QStringLiteral("Systeemonderhoud gepland")},
        {"Message:", QStringLiteral("Bericht:")},
        {"Execute", QStringLiteral("Uitvoeren")},
        {"Confirm Remote Action", QStringLiteral("Actie op afstand bevestigen")},
        {"Execute \"%1\" on %2?", QStringLiteral("\"%1\" uitvoeren op %2?")},
        {"Success", QStringLiteral("Geslaagd")},
        {"Remote action command sent successfully.", QStringLiteral("Opdracht op afstand is succesvol verzonden.")},
        {"Error", QStringLiteral("Fout")},
        {"Failed to start shutdown.exe.", QStringLiteral("Kan shutdown.exe niet starten.")},
        {"Command timed out after 5 seconds.", QStringLiteral("Time-out van opdracht na 5 seconden.")},
        {"Failed to execute shutdown command:\n%1", QStringLiteral("Uitvoeren van afsluitopdracht is mislukt:\n%1")},
        {"Remote Shutdown", QStringLiteral("Op afstand afsluiten")},
        {"On Linux, remote shutdown requires RPC/SSH access.\n\nTarget: %1\nAction: %2",
         QStringLiteral("Op Linux vereist afsluiten op afstand RPC-/SSH-toegang.\n\nDoel: %1\nActie: %2")},

        // HTML Exporter
        {"OpenIPScanner Report", QStringLiteral("OpenIPScanner-rapport")},
        {"Generated on %1 | Total Hosts: %2 | Alive: %3", QStringLiteral("Gegenereerd op %1 | Totaal aantal hosts: %2 | Actief: %3")},
        {"Services & Shares", QStringLiteral("Services & gedeelde bronnen")},
        {"Alive (%1 ms)", QStringLiteral("Actief (%1 ms)")}
    };
    return dict;
}

} // namespace Translations
