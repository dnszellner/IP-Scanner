# Changelog

All notable changes to OpenIPScanner are documented in this file.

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
