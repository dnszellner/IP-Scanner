# Third-Party Notices & Licenses

OpenIPScanner is licensed under the **GNU General Public License v3.0 or later (GPL-3.0-or-later)**. See the [LICENSE](LICENSE) file for the full license text.

This document lists the third-party libraries, runtime components, and public hardware address registries used in or distributed with OpenIPScanner.

---

## 1. Qt Toolkit (Qt 6 / Qt 5)

- **Project**: Qt Cross-Platform Application and UI Framework (`QtCore`, `QtGui`, `QtWidgets`, `QtNetwork`, `QtSvg`, and platform plugins)
- **Website / Source**: https://www.qt.io/ | https://code.qt.io/
- **Copyright**: Copyright (C) 2024 The Qt Company Ltd. and other contributors.
- **License**: GNU Lesser General Public License v3.0 (LGPL-3.0-only) / GNU General Public License v3.0 (GPL-3.0-only).

### LGPLv3 / GPLv3 Notice for Qt
OpenIPScanner dynamically links against the unmodified Qt libraries (`Qt6Core`, `Qt6Gui`, `Qt6Widgets`, `Qt6Network`, `Qt6Svg`, and their platform/style plugins). Under the terms of the GNU Lesser General Public License Version 3 (LGPLv3) and the GNU General Public License Version 3 (GPLv3), you are free to relink, replace, or update the dynamically linked Qt shared libraries (`*.dll` on Windows, `*.so` on Linux).

- **Windows Installer (`OpenIPScanner-Setup.exe` / `OpenIPScanner-Windows-Setup.exe`)**: Installs `openipscanner.exe`, all dynamically linked Qt `.dll` libraries and plugins, and license files directly unpacked into your chosen installation directory, allowing you to inspect, modify, or replace any LGPLv3 shared library in place.
- **Windows Single-File Standalone (`OpenIPScanner-Standalone.exe`)**: You can unpack the executable and all dynamically linked Qt `.dll` libraries to any directory by running `OpenIPScanner-Standalone.exe --extract <target_folder>`, allowing you to inspect, modify, or replace any LGPLv3 shared library and run `openipscanner.exe` directly.
- **Linux Single-File Standalone (`OpenIPScanner-x86_64.AppImage`)**: You can unpack the AppImage and all dynamically linked Qt `.so` libraries by running `./OpenIPScanner-x86_64.AppImage --appimage-extract`.

The complete source code for the Qt Toolkit is available from The Qt Company at:
- https://download.qt.io/archive/qt/6.8/6.8.0/single/ (exact source archive for Qt 6.8.0 used in Windows binary builds)
- https://download.qt.io/archive/qt/6.9/6.9.3/single/ (exact source archive for Qt 6.9.3 used in Linux AppImage / binary builds)
- https://download.qt.io/archive/qt/
- https://code.qt.io/cgit/qt/

If you require assistance obtaining the Corresponding Source for the exact Qt libraries distributed with an official OpenIPScanner binary release under GPLv3 Section 6 / LGPLv3 Section 4, please open an issue or inquiry at https://github.com/dnszellner/IP-Scanner.

### Third-Party Components Bundled Inside Qt
The Qt runtime libraries incorporate several open-source components governed by permissive licenses:
- **zlib** — Copyright (C) 1995-2024 Jean-loup Gailly and Mark Adler (Zlib License).
- **PCRE2 (Perl Compatible Regular Expressions)** — Copyright (c) 1997-2024 University of Cambridge, Philip Hazel (BSD 3-Clause License).
- **HarfBuzz** — Copyright (C) 2010-2024 Behdad Esfahbod and contributors (Old MIT License).
- **FreeType** — Portions of this software are copyright (C) 1996-2024 The FreeType Project (www.freetype.org). All rights reserved (FreeType Project License / GPLv2+).
- **libpng** — Copyright (c) 1995-2024 The PNG Reference Library Authors (libpng License).
- **libjpeg-turbo** — Copyright (C) 2009-2024 D. R. Commander; Copyright (C) 1991-2020 Thomas G. Lane, Guido Vollbeding. This software is based in part on the work of the Independent JPEG Group (IJG / BSD-style License).
- **Double-Conversion** — Copyright 2006-2011, the V8 project authors (BSD 3-Clause License).
- **SHA-3 / Keccak** — Creative Commons Zero (CC0 1.0 Universal).

---

## 2. IEEE Registration Authority MAC Address Block Large (MA-L / OUI) Registry

- **Source**: Institute of Electrical and Electronics Engineers (IEEE) Standards Association Registration Authority
- **Website**: https://standards-oui.ieee.org/
- **License**: Publicly available IEEE Registration Authority OUI/MA-L assignment listing used for hardware vendor identification.

---

## 3. Wireshark Manufacturer Database (`manuf`)

- **Project**: Wireshark Network Protocol Analyzer (`manuf` Ethernet vendor codes database)
- **Website / Source**: https://www.wireshark.org/ | https://gitlab.com/wireshark/wireshark
- **Copyright**: Copyright (C) 1998-2026 Gerald Combs `<gerald@wireshark.org>` and contributors.
- **License**: GNU General Public License v2.0 or later (GPL-2.0-or-later), compatible with and redistributed under the GNU General Public License v3.0 (GPL-3.0-or-later).

---

## 4. AppImageKit / `appimagetool` (Linux Standalone `.AppImage` Packaging)

- **Project**: AppImageKit / `appimagetool`
- **Website / Source**: https://appimage.org/ | https://github.com/AppImage/appimagetool
- **Copyright**: Copyright (c) 2004-2026 Simon Peter and contributors.
- **License**: MIT License.

```text
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## 5. Linux Shared Libraries Bundled in Standalone `.AppImage` / `.flatpak` Packages

Standalone Linux packages (`OpenIPScanner-x86_64.AppImage` and `OpenIPScanner-x86_64.flatpak`) bundle the non-core shared libraries required by Qt and OpenIPScanner at runtime. Depending on the Linux build environment, these packages may include the following third-party libraries (upstream Debian/Ubuntu package copyright files are also bundled under `usr/share/licenses/bundled-libs/` or `/app/share/licenses/bundled-libs/`):

- **OpenSSL (`libssl`, `libcrypto`)** — Copyright (c) 1998-2026 The OpenSSL Project Authors; Copyright (C) 1995-1998 Eric Young (Apache License 2.0).
- **ICU (`libicuuc`, `libicui18n`, `libicudata`)** — Copyright (c) 1991-2026 Unicode, Inc. All rights reserved (Unicode / ICU License).
- **GLib (`libglib-2.0`, `libgobject-2.0`, `libgio-2.0`, `libgthread-2.0`)** — Copyright (C) 1995-2026 Peter Mattis, Spencer Kimball, Josh MacDonald, and the GLib Team (GNU Lesser General Public License v2.1 or later / LGPL-2.1-or-later).
- **libxkbcommon (`libxkbcommon`, `libxkbcommon-x11`)** — Copyright (c) 2009-2026 Dan Nicholson, Ran Benita, Daniel Stone, and contributors (MIT / X11 License).
- **XCB / X.Org Libraries (`libxcb-*`, `libXau`, `libXdmcp`)** — Copyright (C) 2001-2026 Bart Massey, Jamey Sharp, Josh Triplett, and X.Org Foundation contributors (MIT / X11 License).
- **Zstandard (`libzstd`)** — Copyright (c) Meta Platforms, Inc. and affiliates (BSD 3-Clause License / GPLv2).
- **MD4C (`libmd4c`)** — Copyright (c) 2016-2024 Martin Mitáš (MIT License).
- **BLAKE2 (`libb2`)** — Copyright (c) 2012-2024 Samuel Neves, Jean-Philippe Aumasson, Daniel J. Bernstein, Zooko Wilcox-O'Hearn (CC0 1.0 Universal).
- **MIT Kerberos (`libkrb5`, `libgssapi_krb5`, `libk5crypto`)** — Copyright (C) 1985-2026 Massachusetts Institute of Technology (MIT Kerberos License).

---

## 6. Microsoft Visual C++ Redistributable Runtime (Windows Builds Only)

- **Component**: Microsoft Visual C++ Runtime Libraries (`vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll`, `concrt140.dll`)
- **Copyright**: Copyright (C) Microsoft Corporation. All rights reserved.
- **License & GPLv3 Clarifications**: Distributed as permitted Redistributable Code under the Microsoft Visual Studio License Terms.
  - **System Libraries Exception (GPLv3 Section 1)**: Standard Microsoft compiler runtime libraries accompany the executable solely to enable execution on the target Windows operating system.
  - **Aggregate Container (GPLv3 Section 5)**: Both the Windows installer (`OpenIPScanner-Setup.exe`) and the self-extracting `OpenIPScanner-Standalone.exe` launcher package OpenIPScanner, the LGPLv3 Qt libraries, and the Microsoft Visual C++ Runtime DLLs side-by-side in an aggregate distribution (`--extract` for Standalone), without creating a combined derivative work with proprietary runtime components.
  - **Additional Permission (GPLv3 Section 7)**: To the extent required, the OpenIPScanner copyright holders grant an additional permission under Section 7 of the GNU General Public License v3.0 to link OpenIPScanner against and bundle it alongside the unmodified Microsoft Visual C++ Redistributable Runtime libraries on Windows.

---

## 7. NSIS (Nullsoft Scriptable Install System) (Windows Installer Packaging)

- **Project**: Nullsoft Scriptable Install System (`makensis`, Modern UI 2, `MultiUser`)
- **Website / Source**: https://nsis.sourceforge.io/ | https://sourceforge.net/projects/nsis/
- **Copyright**: Copyright (C) 1999-2026 Contributors
- **License**: zlib/libpng License. OpenIPScanner's Windows installer uses the `zlib` compression module (`SetCompressor /SOLID zlib`, also under the zlib/libpng license) and does not use the CPL-1.0 LZMA compression module.

```text
This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter it and redistribute it freely, subject to the following restrictions:

      1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not required.

      2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.

      3. This notice may not be removed or altered from any source distribution.
```

---

## 8. Disclaimer of Warranty, Limitation of Liability & Authorized Use

- **No Warranty & No Guarantee**: OpenIPScanner, its documentation, and all scan results or displayed information are provided "as is", without warranty of any kind (express or implied) and without guarantee of accuracy, completeness, or fitness for a particular purpose. All information is provided without guarantee.
- **No Liability**: In no event shall the author or contributors be liable for any direct, indirect, incidental, special, or consequential damages, data loss, service or network disruptions, or legal consequences arising out of the use or misuse of this software. Use of this software is entirely at your own risk.
- **Authorized & Lawful Use Only**: OpenIPScanner is a network administration and diagnostic utility intended strictly for use on networks that you own or are explicitly authorized to scan and administer. Using this software for hacking, unauthorized network scanning, port probing, unauthorized access, or any other illegal activity is strictly prohibited.
- **Trademark & Affiliation Disclaimer**: OpenIPScanner is an independent open-source project (`https://github.com/dnszellner/IP-Scanner`) and is not affiliated with, endorsed by, or sponsored by Microsoft Corporation, Apple Inc., The Qt Company Ltd., or any hardware manufacturer listed in the IEEE OUI database. All product names, logos, brands, and registered trademarks mentioned in documentation or hardware vendor lookup tables are the property of their respective owners and are used strictly for technical identification and interoperability purposes.

---

## 9. GNU Lesser General Public License v3.0 (LGPL-3.0) Additional Permissions

```text
                   GNU LESSER GENERAL PUBLIC LICENSE
                       Version 3, 29 June 2007

 Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

  This version of the GNU Lesser General Public License incorporates
the terms and conditions of version 3 of the GNU General Public
License, supplemented by the additional permissions listed below.

  0. Additional Definitions.

  As used herein, "this License" refers to version 3 of the GNU Lesser
General Public License, and the "GNU GPL" refers to version 3 of the GNU
General Public License.

  "The Library" refers to a covered work governed by this License,
other than an Application or a Combined Work as defined below.

  An "Application" is any work that makes use of an interface provided
by the Library, but which is not otherwise based on the Library.
Defining a subclass of a class defined by the Library is deemed a mode
of using an interface provided by the Library.

  A "Combined Work" is a work produced by combining or linking an
Application with the Library.  The particular version of the Library
with which the Combined Work was made is also called the "Linked
Version".

  The "Minimal Corresponding Source" for a Combined Work means the
Corresponding Source for the Combined Work, excluding any source code
for portions of the Combined Work that, considered in isolation, are
based on the Application, and not on the Linked Version.

  The "Corresponding Application Code" for a Combined Work means the
object code and/or source code for the Application, including any data
and utility programs needed for reproducing the Combined Work from the
Application, but excluding the System Libraries of the Combined Work.

  1. Exception to Section 3 of the GNU GPL.

  You may convey a covered work under sections 3 and 4 of this License
without being bound by section 3 of the GNU GPL.

  2. Conveying Modified Versions.

  If you modify a copy of the Library, and, in your modifications, a
facility refers to a function or data to be supplied by an Application
that uses the facility (other than as an argument passed when the
facility is invoked), then you may convey a copy of the modified
version:

   a) under this License, provided that you make a good faith effort to
   ensure that, in the event an Application does not supply the
   function or data, the facility still operates, and performs
   whatever part of its purpose remains meaningful, or

   b) under the GNU GPL, with none of the additional permissions of
   this License applicable to that copy.

  3. Object Code Incorporating Material from Library Header Files.

  The object code form of an Application may incorporate material from
a header file that is part of the Library.  You may convey such object
code under terms of your choice, provided that, if the incorporated
material is not limited to numerical parameters, data structure
layouts and accessors, or small macros, inline functions and templates
(ten or fewer lines in length), you do both of the following:

   a) Give prominent notice with each copy of the object code that the
   Library is used in it and that the Library and its use are
   covered by this License.

   b) Accompany the object code with a copy of the GNU GPL and this license
   document.

  4. Combined Works.

  You may convey a Combined Work under terms of your choice that,
taken together, effectively do not restrict modification of the
portions of the Library contained in the Combined Work and reverse
engineering for debugging such modifications, if you also do each of
the following:

   a) Give prominent notice with each copy of the Combined Work that
   the Library is used in it and that the Library and its use are
   covered by this License.

   b) Accompany the Combined Work with a copy of the GNU GPL and this license
   document.

   c) For a Combined Work that displays copyright notices during
   execution, include the copyright notice for the Library among
   these notices, as well as a reference directing the user to the
   copies of the GNU GPL and this license document.

   d) Do one of the following:

       0) Convey the Minimal Corresponding Source under the terms of this
       License, and the Corresponding Application Code in a form
       suitable for, and under terms that permit, the user to
       recombine or relink the Application with a modified version of
       the Linked Version to produce a modified Combined Work, in the
       manner specified by section 6 of the GNU GPL for conveying
       Corresponding Source.

       1) Use a suitable shared library mechanism for linking with the
       Library.  A suitable mechanism is one that (a) uses at run time
       a copy of the Library already present on the user's computer
       system, and (b) will operate properly with a modified version
       of the Library that is interface-compatible with the Linked
       Version.

   e) Provide Installation Information, but only if you would otherwise
   be required to provide such information under section 6 of the
   GNU GPL, and only to the extent that such information is
   necessary to install and execute a modified version of the
   Combined Work produced by recombining or relinking the
   Application with a modified version of the Linked Version. (If
   you use option 4d0, the Installation Information must accompany
   the Minimal Corresponding Source and Corresponding Application
   Code. If you use option 4d1, you must provide the Installation
   Information in the manner specified by section 6 of the GNU GPL
   for conveying Corresponding Source.)

  5. Combined Libraries.

  You may place library facilities that are a work based on the
Library side by side in a single library together with other library
facilities that are not Applications and are not covered by this
License, and convey such a combined library under terms of your
choice, if you do both of the following:

   a) Accompany the combined library with a copy of the same work based
   on the Library, uncombined with any other library facilities,
   conveyed under the terms of this License.

   b) Give prominent notice with the combined library that part of it
   is a work based on the Library, and explaining where to find the
   accompanying uncombined form of the same work.

  6. Revised Versions of the GNU Lesser General Public License.

  The Free Software Foundation may publish revised and/or new versions
of the GNU Lesser General Public License from time to time. Such new
versions will be similar in spirit to the present version, but may
differ in detail to address new problems or concerns.

  Each version is given a distinguishing version number. If the
Library as you received it specifies that a certain numbered version
of the GNU Lesser General Public License "or any later version"
applies to it, you have the option of following the terms and
conditions either of that published version or of any later version
published by the Free Software Foundation. If the Library as you
received it does not specify a version number of the GNU Lesser
General Public License, you may choose any version of the GNU Lesser
General Public License ever published by the Free Software Foundation.

  If the Library as you received it specifies that a proxy can decide
whether future versions of the GNU Lesser General Public License shall
apply, that proxy's public statement of acceptance of any version is
permanent authorization for you to choose that version for the
Library.
```
