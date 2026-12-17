# OpenIPScanner

**Version:** 0.8 Beta

Fast, multi-threaded IPv4 network scanner for Windows and Linux built with C++17 and Qt.

## Features

- Multi-threaded scanning (1–256 threads) for ranges (`192.168.1.1-254`), CIDR (`10.0.0.0/24`), comma/semicolon-separated lists, and auto-detected local subnets.
- Host and MAC discovery via ICMP/TCP ping, ARP (`SendARP` / `/proc/net/arp` / `ip neigh`), and a built-in IEEE OUI vendor database (40,000+ prefixes).
- Name and service probing: DNS, NetBIOS, mDNS, SMB shares and printers, and TCP port scanning with HTTP, SSH, and FTP banner grabbing.
- Direct actions: open web interfaces, SMB shares, RDP, SSH, Telnet, VNC, Wake-on-LAN, Windows remote shutdown, live ping, ping logging, and traceroute.
- Favorites, host comments, Light/Dark themes, English/German/Dutch UI, and export to CSV, HTML, XML, and JSON.

## Release Notes

### 0.8 Beta

- **Windows Installer:** Added a native Windows installer (`OpenIPScanner-Setup.exe` / `OpenIPScanner-Windows-Setup.exe`) built with NSIS 3 (Modern UI 2, English/German/Dutch localization, per-user or all-users installation, Start Menu & Desktop shortcuts, clean uninstaller with optional user-data removal, and silent install flags), replacing the regular Windows `.exe` / binary archive release while keeping `OpenIPScanner-Standalone.exe`.
- **Documentation:** Updated build, packaging, and third-party license documentation (`readme.md` and `THIRD_PARTY_NOTICES.md`) to cover the Windows installer and version `0.8 Beta`.

## Dependencies

### Build (Windows & Linux)

- C++17 compiler (MSVC 2022, MinGW-w64, GCC, or Clang)
- CMake 3.16+
- Qt 6 (recommended) or Qt 5.15 — components: `Widgets`, `Network` (`Test` optional for unit tests)
- On Windows (optional): NSIS 3 (`makensis`) to build `OpenIPScanner-Setup.exe` (disable with `-DBUILD_WINDOWS_INSTALLER=OFF`)

On Windows, the required system libraries (`iphlpapi`, `ws2_32`, `netapi32`, `dwmapi`, `cabinet`, `shell32`, `user32`) are included with the Windows SDK and MinGW-w64.

### Linux Optional Build Packaging

By default, the Linux build also packages a standalone `.AppImage` and `.flatpak` bundle into `release/`:

- `curl` (or `wget`) is used to download `appimagetool` if it is not already installed.
- `flatpak` is required to build the `.flatpak` bundle (skipped automatically if absent).
- Disable either step with `-DBUILD_STANDALONE_APPIMAGE=OFF` or `-DBUILD_STANDALONE_FLATPAK=OFF`.

### Linux Optional Runtime Tools

- `smbclient` (`samba-client` on Fedora/openSUSE) for listing SMB shares
- `traceroute` for live traceroute
- `iputils` (`ping`) and `iproute2` (`ip`) as fallbacks for ICMP ping and ARP lookup
- Preferred remote clients (`remmina`, `freerdp`, `openssh-client`, `tigervnc`, etc.)

## Building

### Windows

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.8.0/msvc2022_64"
cmake --build build --config Release
```

Outputs in `release/`: `OpenIPScanner-Setup.exe` (Windows installer built via `windeployqt` + NSIS 3; supports silent installation via `/S`, `/AllUsers`, `/CurrentUser`, and `/D=<path>`) and the self-contained single-file `OpenIPScanner-Standalone.exe` (packed automatically via `windeployqt`).

### Linux

**Debian / Ubuntu:**
```bash
sudo apt install build-essential cmake qt6-base-dev libgl1-mesa-dev
# Optional (packaging & runtime tools):
sudo apt install curl flatpak smbclient traceroute freerdp3-x11
```
*(On Ubuntu 22.04 / Debian 12, use `freerdp2-x11` or `remmina` instead of `freerdp3-x11`.)*

**Fedora:**
```bash
sudo dnf install gcc-c++ cmake qt6-qtbase-devel mesa-libGL-devel
# Optional:
sudo dnf install curl flatpak samba-client traceroute freerdp
```

**Arch Linux:**
```bash
sudo pacman -S --needed base-devel cmake qt6-base
# Optional:
sudo pacman -S --needed curl flatpak smbclient traceroute freerdp
```

**openSUSE:**
```bash
sudo zypper install gcc-c++ cmake qt6-base-devel Mesa-libGL-devel
# Optional:
sudo zypper install curl flatpak samba-client traceroute freerdp
```

**Build:**
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

Outputs in `release/`: `openipscanner`, `OpenIPScanner-x86_64.AppImage`, and (if `flatpak` is installed) `OpenIPScanner-x86_64.flatpak`.

### Running Tests

```bash
ctest --test-dir build --output-on-failure
```

## License

Licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

### Extracting Standalone Packages (Qt LGPLv3 / GPLv3)

OpenIPScanner dynamically links against unmodified Qt libraries. To inspect, modify, or replace the bundled Qt shared libraries in the single-file standalone packages:

- **Windows Installer (`OpenIPScanner-Setup.exe` / `OpenIPScanner-Windows-Setup.exe`):**
  Installs `openipscanner.exe`, all Qt `.dll` libraries, plugins, and license files directly unpacked into the chosen installation directory so any Qt library can be inspected or replaced in place.
- **Windows Single-File Standalone (`OpenIPScanner-Standalone.exe` / `OpenIPScanner-Windows-Standalone.exe`):**
  ```powershell
  OpenIPScanner-Standalone.exe --extract <target_folder>
  ```
  Extracts `openipscanner.exe`, all Qt `.dll` libraries, plugins, and license files to `<target_folder>` (defaults to `OpenIPScanner-Extracted`; add `--quiet` or `-q` to suppress the confirmation dialog).
- **Linux (`OpenIPScanner-x86_64.AppImage`):**
  ```bash
  ./OpenIPScanner-x86_64.AppImage --appimage-extract
  ```
  Extracts the application and all bundled Qt `.so` libraries into `squashfs-root/`.

## Disclaimer

- **No Warranty:** This software, its documentation, and all scan results or displayed information are provided "as is", without warranty of any kind (express or implied) and without guarantee of accuracy, completeness, or fitness for any purpose.
- **No Liability:** The author and contributors assume no liability or responsibility whatsoever for any direct or indirect damages, data loss, network disruptions, or legal consequences resulting from the use or misuse of this software. Use is entirely at your own risk.
- **Authorized & Lawful Use Only:** OpenIPScanner is intended strictly for legitimate network administration and diagnostics on networks you own or have explicit authorization to scan. Using this software for hacking, unauthorized scanning or access, or any other illegal activity is strictly prohibited.
- **AI-Assisted Development & Contributions:** Parts of this project (including code, documentation, and translations) were created with the assistance of AI tools, and current as well as future contributions may also be created with AI assistance. Despite review and testing, AI-assisted output may still contain errors or unexpected behavior.
