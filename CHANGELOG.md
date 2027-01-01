# Changelog

All notable changes to OpenIPScanner are documented in this file.

## [0.8.6] - 2027-01-01

### Added
- Added multi-protocol network share discovery alongside SMB: **NFS exports** via native ONC-RPC (portmapper `GETPORT` + `MOUNT EXPORT` v3/v1 over UDP/TCP) and **anonymous FTP** top-level directories (`MLSD`, fallback `NLST`, with PASV IP-mismatch protection), plus port `2049` (NFS) in default scanned ports and service names for `111` (RPC) and `2049` (NFS).
- Added horizontal, wrapping rows of native clickable share buttons (`ShareButtonsDelegate`) directly beneath each protocol that has discovered shares/folders (SMB, NFS, FTP, IPP), with indented alignment under the protocol name
- Added printer and print-server discovery: default scanning of ports `515` (LPD), `631` (IPP, including HTTP banner), and `9100` (RAW/JetDirect); binary IPP queue enumeration (`CUPS-Get-Printers` / `Get-Printer-Attributes`, RFC 8010/8011) shown as clickable printer buttons beneath `IPP (port 631)`; SNMP `sysDescr.0` model lookup for printer ports; and dedicated online/offline printer host icons (`hostPrinterAlive` / `hostPrinterDead`) for hosts exposing `515`, `631`, `9100`, or SMB shared printers (`HostInfo::isPrinter()`).

### Changed
- Renamed the third menu bar entry to **Extras** and removed literal `&&` from menu labels (`Help and About...`) to fix `&&&` escaping artifacts in Linux Global Menus (KDE Plasma DBusMenu).
- Ignored `WinSCP` (`winscp.exe` / `winscp.com`) when auto-detecting the Windows `ssh://` protocol handler so **System Default** for SSH Terminal uses Windows' built-in OpenSSH terminal instead of delegating through WinSCP to PuTTY.
- Preserved exact protocol/share child ordering in `HostFilterProxy` for both ascending and descending sort directions, and extended live search to match share protocol names (`SMB`, `NFS`, `FTP`).
- Updated the Options checkbox label to **Enumerate Network Shares & Printers (SMB, NFS, IPP & Anonymous FTP)** (EN/DE/NL).
- Made checked states (such as **Continuous** scan and the active status filter) clearly visible in the toolbar overflow/hamburger menu via accent-colored borders/tints, trailing checkmarks, and an active indicator badge on the collapsed hamburger button.

### Fixed
- Fixed dark/low-contrast `QTreeView` expand/collapse branch chevrons (`>` / `v`) in Dark Mode (Windows 11/10 and Fusion) by rendering theme-aware chevrons in `AltMnemonicProxyStyle::drawPrimitive(PE_IndicatorBranch)`.
- Fixed a CMake `CMP0057` (`IN_LIST`) script-mode failure in `packaging/windows/generate_nsis_file_lists.cmake` by adding `cmake_minimum_required(VERSION 3.16)`.
- Fixed a Qt 6 deprecation warning in `ShareButtonsDelegate` by using `QMouseEvent::position().toPoint()`.

## [0.8.5] - 2026-12-26

### Added
- Added an **IPv6 Address** column right next to **MAC Address** (`ResultsModel::ColIpv6`), with multi-layered IPv6 discovery (`Ipv6Resolver`: local network interfaces, Windows `GetIpNetTable2` / Linux `ip -6 neigh` NDP cache with rate-limited `ff02::1` warm-up, forward DNS `AAAA`, and direct mDNS `AAAA` RFC 6762).
- Added RFC 5952 IPv6 canonicalization, filtering of loopback/unspecified/multicast/IPv4-mapped addresses, GUA > ULA > Link-Local ranking, multi-address tooltips, live search filtering by IPv6 address, CSV/HTML/XML/JSON export, and a **Copy IPv6 Address** context menu action (plus IPv6 in **Copy All Details**).
- Added native cross-platform desktop notifications (`DesktopNotifier`) for newly discovered devices after the initial scan pass while the window is minimized (channel `"Device Found"` / `"Gerät gefunden"`), using async D-Bus (`org.freedesktop.portal.Notification` in Flatpak, `org.freedesktop.Notifications` with `transient=false` + `openipscanner.notifyrc` on native/AppImage Linux) and native Windows WinRT Toast Notifications with registered `OpenIPScanner` AppUserModelId metadata (display name + icon, persisted in Notification Center history, with `QSystemTrayIcon` fallback), with 1.5 s burst coalescing.
- Added Options checkboxes to toggle IPv6 address resolution (**Discovery** tab) and desktop notifications (**General** tab).

### Changed
- Enabled all discovery and notification settings by default on first run (`enableShares`, `enableSnmp`, `enableIpv6`, `enableNotifications`, and all existing boolean options default to `true`).
- Hid undetected remote client presets from the **Options → Remote Tools** dropdowns (keeping **System Default**, installed clients, **Custom**, and any previously saved selection).
- Restored balanced Windows 10/11 UI padding and aligned Linux/Windows visual spacing.
- Bumped saved column-header state keys (`resultsHeaderStateV2` / `favoritesHeaderStateV2`) so existing installations immediately display the new **IPv6 Address** column.

## [0.8.4] - 2026-12-26

### Fixed
- Fixed red/orange alpha fringe artifacts in Linux Wayland window and dialog titlebar icons (`QTBUG-152458`) by using named XDG theme icons (`AppIcons::appWindowIcon()` and `AppIcons::dialogWindowIcon()`) via `xdg_toplevel_icon_v1::set_name` instead of raw pixel-buffer transfers, and upgrading Linux CI builds to Qt `6.9.3`.
- Fixed unwanted `< >` tab scroll arrows in the Options dialog on Linux (both KDE Breeze Flatpak and AppImage) by leaving native KDE Breeze metrics untouched in `AltMnemonicProxyStyle` and translating rather than shrinking non-Breeze `documentMode` tab bars.
- Fixed the Options dialog overflowing vertically on smaller screens by wrapping the General and Discovery tabs in frameless scroll areas and clamping the initial window size (`640×600`) to the available screen geometry.

### Changed
- Upgraded the Flatpak runtime and CI build from end-of-life `org.kde.Platform//6.9` (Freedesktop `24.08`) to active stable `org.kde.Platform//6.10` (`org.kde.Sdk//6.10`, Freedesktop `25.08`), removing runtime EOL warnings during installation.
- Updated `THIRD_PARTY_NOTICES.md` with the Qt `6.9.3` source archive reference for Linux builds.

## [0.8.3] - 2026-12-26

### Fixed
- Fixed CI Flatpak builds failing with `bwrap: execvp appstream-compose: No such file or directory` by moving the Flatpak build to a dedicated parallel `build-flatpak` job on `ubuntu-24.04` (`flatpak-builder 1.4.2` with `appstreamcli compose`), while keeping `build-linux` on `ubuntu-22.04` for glibc 2.35 AppImage compatibility.
- Removed permanent mnemonic underlines on Linux so shortcut underlines only appear while holding `Alt` (matching Windows), while keeping native system styles and palettes untouched.
- Removed stacked horizontal dividers and redundant frames across Linux and Windows (`QTreeView` `QFrame::NoFrame`, `QTabWidget::setDocumentMode(true)`, flattened non-Breeze menu/toolbar panels on Linux, and removed the redundant `QMenuBar` bottom border on Windows).

### Changed
- Increased native Linux UI padding and spacing (menu bar, toolbar, inputs, tabs, column headers, tree rows, and status bar) via native margins and proxy style metrics without injecting stylesheets.
- Slightly reduced Windows 11 and Windows 10 UI padding (controls, menus, toolbar, tabs, table headers, tree rows, and status bar) for a more balanced layout.

## [0.8.2] - 2026-12-26

### Fixed
- Fixed Linux native Qt theming by removing intrusive stylesheet overrides and accent-color masks that broke native desktop styles (e.g., KDE Breeze), preserving the system platform theme/palette in System mode and limiting Windows-style selection tweaks to Windows and explicit Fusion mode.
- Fixed the generic Wayland fallback ("W") app icon in Linux AppImage and standalone binary builds by upgrading Linux CI builds to Qt `6.9.0` (`xdg-toplevel-icon-v1`), loading the real embedded OpenIPScanner icon (`:/icons/openipscanner.png`) at multi-size resolutions (`16–256px`), adding non-shadowing `NoDisplay=true` desktop/icon integration for uninstalled Linux runs, and matching X11/XWayland `WM_CLASS` (`exec -a openipscanner`) in `build-flatpak.sh`.

### Changed
- Switched CI Flatpak builds to `flatpak-builder` on `org.kde.Platform//6.9` (`org.kde.Sdk//6.9`) with read-only `xdg-config/kdeglobals` access for native KDE Breeze theming and Wayland icon support.
- Updated `THIRD_PARTY_NOTICES.md` with the Qt `6.9.0` source archive reference for Linux builds and added unit tests for embedded app icon loading and Linux desktop icon integration.

## [0.8.1] - 2026-12-26

### Fixed
- Fixed Linux default terminal, VNC, RDP, SSH, Telnet, and URL launching across native, AppImage, Flatpak, and Snap installations (environment sanitization for AppImage/Flatpak, improved desktop terminal discovery and per-terminal CLI flags, case-preserving XDG default handler lookup, and `.desktop`/`xdg-open` fallback).
- Fixed UTF-8 umlaut encoding and switched to the standard license agreement page in the Windows NSIS installer.

## [0.8 Beta] - 2026-12-17

### Added
- Native Windows installer (`OpenIPScanner-Setup.exe` / `OpenIPScanner-Windows-Setup.exe`) built with NSIS 3 (Modern UI 2, English/German/Dutch localization, per-user or all-users installation, Start Menu & Desktop shortcuts, clean uninstaller with optional user-data removal, and silent install flags).

### Changed
- Updated project version to `0.8 Beta` across CMake, Windows resources/installer metadata, and Linux AppStream metainfo.
- Replaced the regular Windows `.exe` / binary archive release artifact with the Windows installer while keeping `OpenIPScanner-Windows-Standalone.exe`.
- Updated build, packaging, and third-party license documentation (`readme.md` and `THIRD_PARTY_NOTICES.md`) to cover the Windows installer and NSIS licensing.
