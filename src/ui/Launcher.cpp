// SPDX-License-Identifier: GPL-3.0-or-later
#include "Launcher.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTextStream>
#include <QUrl>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#endif

static QString sanitizeShareName(const QString &shareName)
{
    const QString trimmed = shareName.trimmed();
    if (trimmed.isEmpty() || trimmed == QLatin1String(".") || trimmed.contains(QLatin1String("..")))
        return QString();

    for (const QChar &ch : trimmed) {
        if (ch.unicode() < 0x20 || ch == QLatin1Char('/') || ch == QLatin1Char('\\') ||
            ch == QLatin1Char(':') || ch == QLatin1Char(',') || ch == QLatin1Char('"')) {
            return QString();
        }
    }
    return trimmed;
}

static QString sanitizeUsername(const QString &user)
{
    const QString trimmed = user.trimmed();
    static const QRegularExpression safeUserRx(QStringLiteral("^[A-Za-z0-9._][A-Za-z0-9._-]{0,63}$"));
    if (safeUserRx.match(trimmed).hasMatch())
        return trimmed;
    return QString();
}

#ifdef Q_OS_WIN
static QString quoteWindowsCmdArg(const QString &token)
{
    QString out;
    out.reserve(token.size());
    for (const QChar &ch : token) {
        const ushort u = ch.unicode();
        if (u < 0x20 || ch == QLatin1Char('"') || ch == QLatin1Char('&') ||
            ch == QLatin1Char('|') || ch == QLatin1Char('<') || ch == QLatin1Char('>') ||
            ch == QLatin1Char('^') || ch == QLatin1Char('%') || ch == QLatin1Char('!') ||
            ch == QLatin1Char(';')) {
            continue;
        }
        out.append(ch);
    }
    if (out.isEmpty())
        return QString();
    if (out.contains(QLatin1Char(' ')) || out.contains(QLatin1Char('\t')))
        return QLatin1Char('"') + out + QLatin1Char('"');
    return out;
}

static QString windowsSystemExecutable(const QString &exeName)
{
    wchar_t sysDir[MAX_PATH] = {0};
    if (GetSystemDirectoryW(sysDir, MAX_PATH) > 0) {
        const QString fullPath = QString::fromWCharArray(sysDir) + QLatin1Char('\\') + exeName;
        if (QFileInfo::exists(fullPath))
            return fullPath;
    }
    wchar_t winDir[MAX_PATH] = {0};
    if (GetWindowsDirectoryW(winDir, MAX_PATH) > 0) {
        const QString fullPath = QString::fromWCharArray(winDir) + QLatin1Char('\\') + exeName;
        if (QFileInfo::exists(fullPath))
            return fullPath;
    }
    return exeName;
}

static QString expandWindowsEnvStrings(const QString &input)
{
    if (!input.contains(QLatin1Char('%')))
        return input;
    const std::wstring wIn = input.toStdWString();
    const DWORD needed = ExpandEnvironmentStringsW(wIn.c_str(), nullptr, 0);
    if (needed == 0 || needed > 32768)
        return input;
    std::wstring wOut(needed, L'\0');
    const DWORD written = ExpandEnvironmentStringsW(wIn.c_str(), wOut.data(), needed);
    if (written == 0 || written > needed)
        return input;
    if (!wOut.empty() && wOut.back() == L'\0')
        wOut.pop_back();
    return QString::fromStdWString(wOut);
}

static bool isDisallowedAssocExecutable(const QString &lowerFileName)
{
    if (lowerFileName.contains(QLatin1String("openipscanner")))
        return true;
    static const char *const blocked[] = {
        "rundll32.exe", "notepad.exe", "wordpad.exe", "cmd.exe",
        "powershell.exe", "pwsh.exe", "wscript.exe", "cscript.exe",
        "mshta.exe", "explorer.exe"
    };
    for (const char *name : blocked) {
        if (lowerFileName == QLatin1String(name))
            return true;
    }
    return false;
}

static bool isNonTerminalSshHandler(const QString &lowerFileName)
{
    return lowerFileName == QLatin1String("winscp.exe")
        || lowerFileName == QLatin1String("winscp.com");
}

/// Extracts and validates the executable path from a Windows registry command string (e.g. `"C:\Path\app.exe" "%1"`).
static QString extractExecutableFromCommand(const QString &cmd)
{
    const QString expanded = expandWindowsEnvStrings(cmd.trimmed());
    if (expanded.isEmpty())
        return QString();

    // Handle unquoted App Paths entries containing spaces (e.g. C:\Program Files\PuTTY\putty.exe)
    const QFileInfo directFi(expanded);
    if (directFi.exists() && directFi.isFile()) {
        if (!isDisallowedAssocExecutable(directFi.fileName().toLower()))
            return directFi.absoluteFilePath();
        return QString();
    }

    const QStringList parts = QProcess::splitCommand(expanded);
    if (parts.isEmpty())
        return QString();
    const QFileInfo fi(parts.first());
    const QString lowerName = fi.fileName().toLower();
    if (fi.exists() && fi.isFile() && !isDisallowedAssocExecutable(lowerName)) {
        return fi.absoluteFilePath();
    }
    return QString();
}

/// Resolves the open command for a ProgId or class key in HKCU/HKLM\Software\Classes.
static QString resolveClassCommand(const QString &className)
{
    if (className.isEmpty() || className.startsWith(QLatin1String("AppX")))
        return QString();

    const QString roots[] = {
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\"),
        QStringLiteral("HKEY_LOCAL_MACHINE\\Software\\Classes\\")
    };
    for (const QString &root : roots) {
        QSettings reg(root + className + QStringLiteral("\\shell\\open\\command"), QSettings::NativeFormat);
        const QString exe = extractExecutableFromCommand(reg.value(QStringLiteral(".")).toString());
        if (!exe.isEmpty())
            return exe;
    }
    return QString();
}

/// Queries the executable associated with a URL scheme (e.g. "vnc", "rdp", "ssh") or file extension (e.g. ".vnc", ".rdp").
static QString queryWindowsAssocExecutable(const QString &schemeOrExt)
{
    if (schemeOrExt.startsWith(QLatin1Char('.'))) {
        QSettings userChoice(
            QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\")
                + schemeOrExt + QStringLiteral("\\UserChoice"),
            QSettings::NativeFormat);
        const QString progId = userChoice.value(QStringLiteral("ProgId")).toString().trimmed();
        if (const QString exe = resolveClassCommand(progId); !exe.isEmpty())
            return exe;

        const QString roots[] = {
            QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\"),
            QStringLiteral("HKEY_LOCAL_MACHINE\\Software\\Classes\\")
        };
        for (const QString &root : roots) {
            QSettings extKey(root + schemeOrExt, QSettings::NativeFormat);
            const QString defaultProgId = extKey.value(QStringLiteral(".")).toString().trimmed();
            if (const QString exe = resolveClassCommand(defaultProgId); !exe.isEmpty())
                return exe;
        }
        return resolveClassCommand(schemeOrExt);
    }

    QSettings urlChoice(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\")
            + schemeOrExt + QStringLiteral("\\UserChoice"),
        QSettings::NativeFormat);
    const QString progId = urlChoice.value(QStringLiteral("ProgId")).toString().trimmed();
    if (const QString exe = resolveClassCommand(progId); !exe.isEmpty())
        return exe;

    return resolveClassCommand(schemeOrExt);
}

/// Searches PATH, Windows App Paths registry keys, and standard Program Files directories for a client executable.
static QString findWindowsProgram(const QStringList &exeNames, const QStringList &relativeInstallPaths)
{
    for (const QString &exe : exeNames) {
        const QString inPath = QStandardPaths::findExecutable(exe);
        if (!inPath.isEmpty())
            return inPath;

        const QString appPathRoots[] = {
            QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\"),
            QStringLiteral("HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\")
        };
        for (const QString &root : appPathRoots) {
            QSettings appPathReg(root + exe, QSettings::NativeFormat);
            const QString candidate = extractExecutableFromCommand(appPathReg.value(QStringLiteral(".")).toString());
            if (!candidate.isEmpty())
                return candidate;
        }
    }

    QStringList baseDirs;
    for (const char *envVar : {"ProgramW6432", "ProgramFiles", "ProgramFiles(x86)"}) {
        const QString dir = qEnvironmentVariable(envVar);
        if (!dir.isEmpty() && !baseDirs.contains(dir))
            baseDirs.append(dir);
    }
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    if (!localAppData.isEmpty()) {
        baseDirs.append(localAppData + QStringLiteral("\\Programs"));
        baseDirs.append(localAppData);
    }

    for (const QString &base : baseDirs) {
        for (const QString &rel : relativeInstallPaths) {
            const QFileInfo fi(QDir(base).filePath(rel));
            if (fi.exists() && fi.isFile())
                return fi.absoluteFilePath();
        }
    }
    return QString();
}

static QString findWindowsProgramInRelativePaths(const QStringList &relativePaths)
{
    return findWindowsProgram({}, relativePaths);
}

static QString findWindowsVncVendor(const QStringList &relativePaths, const QStringList &vendorTokens)
{
    const QString byPath = findWindowsProgramInRelativePaths(relativePaths);
    if (!byPath.isEmpty())
        return byPath;

    const QString candidate = findWindowsProgram({QStringLiteral("vncviewer.exe")}, {});
    if (!candidate.isEmpty()) {
        const QString lower = candidate.toLower();
        for (const QString &token : vendorTokens) {
            if (lower.contains(token))
                return candidate;
        }
    }
    return QString();
}

static QString findWindowsOpenSshExecutable()
{
    const QString inPathSsh = QStandardPaths::findExecutable(QStringLiteral("ssh"));
    if (!inPathSsh.isEmpty())
        return inPathSsh;
    const QString sysSsh = windowsSystemExecutable(QStringLiteral("OpenSSH\\ssh.exe"));
    if (QFileInfo::exists(sysSsh))
        return sysSsh;
    return QString();
}

static QString findWindowsTelnetExecutable()
{
    const QString inPathTelnet = QStandardPaths::findExecutable(QStringLiteral("telnet"));
    if (!inPathTelnet.isEmpty())
        return inPathTelnet;
    const QString sysTelnet = windowsSystemExecutable(QStringLiteral("telnet.exe"));
    if (QFileInfo::exists(sysTelnet))
        return sysTelnet;
    return QString();
}
#endif

#ifndef Q_OS_WIN
static bool isRunningInFlatpak()
{
    static const bool s_inFlatpak = QFileInfo::exists(QStringLiteral("/.flatpak-info"));
    return s_inFlatpak;
}

static QProcessEnvironment hostProcessEnvironment()
{
    return Launcher::sanitizeLinuxChildEnvironment(QProcessEnvironment::systemEnvironment());
}

static QString flatpakSpawnExecutable()
{
    const QString inPath = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
    if (!inPath.isEmpty())
        return inPath;
    const QString fallback = QStringLiteral("/usr/bin/flatpak-spawn");
    return QFileInfo::exists(fallback) ? fallback : QStringLiteral("flatpak-spawn");
}

static QString runHostCommand(const QString &program, const QStringList &args, int timeoutMs, bool *ok = nullptr)
{
    if (ok)
        *ok = false;
    QProcess p;
    p.setProcessEnvironment(hostProcessEnvironment());
    if (isRunningInFlatpak()) {
        QStringList spawnArgs;
        spawnArgs << QStringLiteral("--host") << program;
        spawnArgs.append(args);
        p.start(flatpakSpawnExecutable(), spawnArgs);
    } else {
        p.start(program, args);
    }
    if (!p.waitForFinished(timeoutMs)) {
        if (p.state() != QProcess::NotRunning) {
            p.kill();
            p.waitForFinished(300);
        }
        return QString();
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        return QString();
    if (ok)
        *ok = true;
    return QString::fromUtf8(p.readAllStandardOutput());
}

static bool startHostProcessDetached(const QString &program, const QStringList &args)
{
    QProcess proc;
    proc.setProcessEnvironment(hostProcessEnvironment());
    if (isRunningInFlatpak()) {
        QStringList spawnArgs;
        spawnArgs << QStringLiteral("--host") << program;
        spawnArgs.append(args);
        proc.setProgram(flatpakSpawnExecutable());
        proc.setArguments(spawnArgs);
    } else {
        proc.setProgram(program);
        proc.setArguments(args);
    }
    return proc.startDetached();
}

static QString findHostExecutable(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return QString();

    if (!isRunningInFlatpak()) {
        if (trimmed.contains(QLatin1Char('/'))) {
            const QFileInfo fi(trimmed);
            return (fi.exists() && fi.isFile() && fi.isExecutable()) ? fi.absoluteFilePath() : QString();
        }
        const QString inPath = QStandardPaths::findExecutable(trimmed);
        if (!inPath.isEmpty())
            return inPath;
        const QStringList extraDirs = {
            QStringLiteral("/usr/local/bin"),
            QStringLiteral("/usr/bin"),
            QStringLiteral("/bin"),
            QStringLiteral("/snap/bin"),
            QDir::homePath() + QStringLiteral("/.local/bin"),
            QStringLiteral("/var/lib/flatpak/exports/bin"),
            QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/bin")
        };
        for (const QString &dir : extraDirs) {
            const QFileInfo fi(QDir(dir).filePath(trimmed));
            if (fi.exists() && fi.isFile() && fi.isExecutable())
                return fi.absoluteFilePath();
        }
        return QString();
    }

    struct ExecCache {
        QMutex mutex;
        QElapsedTimer timer;
        QHash<QString, QString> entries;
    };
    static ExecCache s_cache;

    {
        QMutexLocker locker(&s_cache.mutex);
        if (s_cache.timer.isValid() && s_cache.timer.elapsed() < 5000) {
            const auto it = s_cache.entries.constFind(trimmed);
            if (it != s_cache.entries.constEnd())
                return it.value();
        } else {
            s_cache.entries.clear();
            s_cache.timer.restart();
        }
    }

    bool ok = false;
    const QString resolved = runHostCommand(
        QStringLiteral("/bin/sh"),
        {QStringLiteral("-c"),
         QStringLiteral("PATH=\"${PATH}:/usr/local/bin:/usr/bin:/bin:/snap/bin:${HOME}/.local/bin\" command -v \"$1\" 2>/dev/null"),
         QStringLiteral("_"),
         trimmed},
        1200,
        &ok).trimmed();
    const QString result = ok ? resolved : QString();

    QMutexLocker locker(&s_cache.mutex);
    s_cache.entries.insert(trimmed, result);
    return result;
}

static QString resolveHostCanonicalPath(const QString &path)
{
    if (path.isEmpty())
        return QString();
    if (!isRunningInFlatpak()) {
        const QString canonical = QFileInfo(path).canonicalFilePath();
        return canonical.isEmpty() ? path : canonical;
    }
    bool ok = false;
    const QString resolved = runHostCommand(
        QStringLiteral("readlink"), {QStringLiteral("-f"), path}, 1200, &ok).trimmed();
    return (ok && !resolved.isEmpty()) ? resolved : path;
}

static QString readSimpleConfigValue(const QString &filePath, const QString &section, const QString &key)
{
    if (filePath.isEmpty())
        return QString();
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();

    bool inSection = section.isEmpty();
    const QString wantedSection = section.isEmpty() ? QString() : (QLatin1Char('[') + section + QLatin1Char(']'));
    const QString prefix = key + QLatin1Char('=');
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            inSection = section.isEmpty() ? false : (line == wantedSection);
            continue;
        }
        if (inSection && line.startsWith(prefix))
            return line.mid(prefix.size()).trimmed();
    }
    return QString();
}

static QStringList resolveDesktopFileCommand(const QString &desktopId)
{
    QString id = desktopId.trimmed();
    if (id.isEmpty() || id.contains(QLatin1Char('/')) || id.contains(QLatin1String("..")))
        return {};
    if (!id.endsWith(QLatin1String(".desktop"), Qt::CaseInsensitive))
        id += QStringLiteral(".desktop");

    QStringList searchDirs = {
        QDir::homePath() + QStringLiteral("/.local/share/applications"),
        QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications"),
        QStringLiteral("/var/lib/flatpak/exports/share/applications"),
        QStringLiteral("/var/lib/snapd/desktop/applications"),
        QStringLiteral("/usr/local/share/applications"),
        QStringLiteral("/usr/share/applications")
    };
    const QString xdgDataDirs = hostProcessEnvironment().value(QStringLiteral("XDG_DATA_DIRS"));
    if (!xdgDataDirs.isEmpty()) {
        const QStringList dirs = xdgDataDirs.split(QLatin1Char(':'), Qt::SkipEmptyParts);
        for (const QString &d : dirs) {
            const QString appDir = QDir(d.trimmed()).filePath(QStringLiteral("applications"));
            if (!searchDirs.contains(appDir))
                searchDirs.append(appDir);
        }
    }
    if (isRunningInFlatpak()) {
        for (const QString &d : {QStringLiteral("/run/host/usr/local/share/applications"),
                                 QStringLiteral("/run/host/usr/share/applications")}) {
            if (!searchDirs.contains(d))
                searchDirs.append(d);
        }
    }

    for (const QString &dir : searchDirs) {
        const QString candidate = QDir(dir).filePath(id);
        if (!QFileInfo::exists(candidate))
            continue;
        const QString execLine = readSimpleConfigValue(candidate, QStringLiteral("Desktop Entry"), QStringLiteral("Exec"));
        const QStringList parsed = Launcher::parseDesktopExecLine(execLine);
        if (!parsed.isEmpty())
            return parsed;
    }
    return {};
}

/// Reads a GSettings string value (returns an empty string if gsettings or the schema is unavailable).
static QString gsettingsString(const QString &schema, const QString &key)
{
    if (findHostExecutable(QStringLiteral("gsettings")).isEmpty())
        return QString();
    bool ok = false;
    QString v = runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("get"), schema, key}, 1500, &ok).trimmed();
    if (!ok)
        return QString();
    if (v.size() >= 2 && (v.startsWith(QLatin1Char('\'')) || v.startsWith(QLatin1Char('"'))))
        v = v.mid(1, v.size() - 2);
    return v.trimmed();
}

/// Terminal commands configured by the user's desktop environment, most specific first.
/// Each entry is the terminal program plus optional fixed arguments; an optional
/// "exec argument" hint from GSettings is stored as the last element prefixed with '\x01'.
static QList<QStringList> preferredTerminals()
{
    QList<QStringList> result;
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toUpper();

    // 1. Explicit $TERMINAL environment variable
    const QString envTerminal = qEnvironmentVariable("TERMINAL").trimmed();
    if (!envTerminal.isEmpty()) {
        const QStringList parts = QProcess::splitCommand(envTerminal);
        if (!parts.isEmpty())
            result.append(parts);
    }

    // 2. KDE Plasma: System Settings -> Default Applications -> Terminal Emulator
    if (desktop.contains(QLatin1String("KDE"))) {
        QStringList kdeFiles;
        const QString homeKde = QDir::homePath() + QStringLiteral("/.config/kdeglobals");
        if (QFileInfo::exists(homeKde))
            kdeFiles.append(homeKde);
        const QString locatedKde = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, QStringLiteral("kdeglobals"));
        if (!locatedKde.isEmpty() && !kdeFiles.contains(locatedKde))
            kdeFiles.append(locatedKde);

        bool kdeFound = false;
        for (const QString &kdeglobals : kdeFiles) {
            const QString service = readSimpleConfigValue(kdeglobals, QStringLiteral("General"), QStringLiteral("TerminalService"));
            if (!service.isEmpty()) {
                const QStringList serviceCmd = resolveDesktopFileCommand(service);
                if (!serviceCmd.isEmpty()) {
                    result.append(serviceCmd);
                    kdeFound = true;
                }
            }
            const QString app = readSimpleConfigValue(kdeglobals, QStringLiteral("General"), QStringLiteral("TerminalApplication"));
            const QStringList appParts = QProcess::splitCommand(app);
            if (!appParts.isEmpty()) {
                result.append(appParts);
                kdeFound = true;
            }
        }
        if (!kdeFound)
            result.append({QStringLiteral("konsole")});
    }

    // 3. XFCE: Settings -> Default Applications -> Utilities -> Terminal Emulator
    if (desktop.contains(QLatin1String("XFCE"))) {
        const QString helpersRc = QDir::homePath() + QStringLiteral("/.config/xfce4/helpers.rc");
        QString xfceTerm = readSimpleConfigValue(helpersRc, QString(), QStringLiteral("TerminalEmulator"));
        if (xfceTerm == QLatin1String("debian-x-terminal-emulator"))
            xfceTerm = QStringLiteral("x-terminal-emulator");
        const QStringList parts = QProcess::splitCommand(xfceTerm);
        if (!parts.isEmpty())
            result.append(parts);
        else
            result.append({QStringLiteral("xfce4-terminal")});
    }

    // 4. LXQt: Session Settings -> Default Applications -> Terminal Emulator
    if (desktop.contains(QLatin1String("LXQT"))) {
        const QString lxqtConf = QDir::homePath() + QStringLiteral("/.config/lxqt/session.conf");
        const QString lxqtTerm = readSimpleConfigValue(lxqtConf, QStringLiteral("General"), QStringLiteral("terminal"));
        const QStringList parts = QProcess::splitCommand(lxqtTerm);
        if (!parts.isEmpty())
            result.append(parts);
        else
            result.append({QStringLiteral("qterminal")});
    }

    // 5. Cinnamon / MATE default terminal GSettings keys
    struct Schema { const char *schema; const char *execKey; const char *argKey; };
    const Schema deSchemas[] = {
        {"org.cinnamon.desktop.default-applications.terminal", "exec", "exec-arg"},
        {"org.mate.applications-terminal", "exec", "exec-arg"},
    };
    for (const Schema &s : deSchemas) {
        const QString schema = QString::fromLatin1(s.schema);
        if (schema.contains(QLatin1String("cinnamon")) && !desktop.contains(QLatin1String("CINNAMON")))
            continue;
        if (schema.contains(QLatin1String("mate")) && !desktop.contains(QLatin1String("MATE")))
            continue;
        const QStringList parts = QProcess::splitCommand(gsettingsString(schema, QString::fromLatin1(s.execKey)));
        if (parts.isEmpty())
            continue;
        QStringList entry = parts;
        const QString execArg = gsettingsString(schema, QString::fromLatin1(s.argKey));
        if (!execArg.isEmpty())
            entry.append(QString(QChar(0x01)) + execArg);
        result.append(entry);
    }

    // 6. Freedesktop default-terminal spec (xdg-terminal-exec), used by newer GNOME / distributions
    if (!findHostExecutable(QStringLiteral("xdg-terminal-exec")).isEmpty())
        result.append({QStringLiteral("xdg-terminal-exec")});

    // 7. GNOME default terminal GSettings key
    {
        const QString gnomeSchema = QStringLiteral("org.gnome.desktop.default-applications.terminal");
        const QStringList parts = QProcess::splitCommand(gsettingsString(gnomeSchema, QStringLiteral("exec")));
        if (!parts.isEmpty()) {
            QStringList entry = parts;
            const QString execArg = gsettingsString(gnomeSchema, QStringLiteral("exec-arg"));
            if (!execArg.isEmpty())
                entry.append(QString(QChar(0x01)) + execArg);
            result.append(entry);
        }
    }

    // 8. Debian / Ubuntu / Mint system default terminal alternative
    if (!findHostExecutable(QStringLiteral("x-terminal-emulator")).isEmpty())
        result.append({QStringLiteral("x-terminal-emulator")});

    return result;
}

/// Starts the given terminal so that it executes `command` (program + arguments).
static bool startTerminal(QStringList term, const QStringList &command)
{
    // Optional exec-argument hint from GSettings
    QString execArgHint;
    if (!term.isEmpty() && term.last().startsWith(QChar(0x01)))
        execArgHint = term.takeLast().mid(1);
    if (term.isEmpty())
        return false;

    const QString program = term.takeFirst();
    const QString resolvedProgram = findHostExecutable(program);
    if (resolvedProgram.isEmpty())
        return false;

    QString effectiveProgram = resolvedProgram;
    const QString canonicalPath = resolveHostCanonicalPath(resolvedProgram);
    QString effectiveName = QFileInfo(canonicalPath).fileName().toLower();

    // Snap binaries in /snap/bin/* are symlinks to /usr/bin/snap (and busybox applets to busybox):
    // preserve the symlink name so terminal CLI flags match the actual terminal program.
    if (effectiveName == QLatin1String("snap") || effectiveName == QLatin1String("busybox")) {
        effectiveName = QFileInfo(resolvedProgram).fileName().toLower();
    }

    // Flatpak terminal .desktop entries invoke `flatpak run [--command=...] <appId>`
    if (effectiveName == QLatin1String("flatpak") && term.contains(QStringLiteral("run"))) {
        QString detected;
        const int runIdx = term.indexOf(QStringLiteral("run"));
        for (int i = runIdx + 1; i < term.size(); ++i) {
            const QString &arg = term.at(i);
            if (arg.startsWith(QLatin1String("--command="))) {
                detected = QFileInfo(arg.mid(10).trimmed()).fileName().toLower();
                break;
            }
            if (!arg.startsWith(QLatin1Char('-')))
                detected = arg.trimmed().toLower();
        }
        if (!detected.isEmpty())
            effectiveName = detected;
    }

    // Unwrap Debian/Ubuntu Perl wrapper scripts when the real binary is installed
    if (effectiveName == QLatin1String("gnome-terminal.wrapper")
        || effectiveName == QLatin1String("xfce4-terminal.wrapper")
        || effectiveName == QLatin1String("mate-terminal.wrapper")
        || effectiveName == QLatin1String("tilix.wrapper")) {
        const QString realName = effectiveName.left(effectiveName.size() - 8); // strip ".wrapper"
        const QString realBin = findHostExecutable(realName);
        if (!realBin.isEmpty()) {
            effectiveProgram = realBin;
            effectiveName = realName;
        }
    }

    const QStringList args = Launcher::buildLinuxTerminalArguments(effectiveName, term, execArgHint, command);
    return startHostProcessDetached(effectiveProgram, args);
}

/// Queries xdg-mime for the default .desktop handler of a MIME type / URI scheme (cached 5s).
static QString xdgDefaultDesktopId(const QString &mimeType)
{
    struct MimeCache {
        QMutex mutex;
        QElapsedTimer timer;
        QHash<QString, QString> entries;
    };
    static MimeCache s_cache;

    {
        QMutexLocker locker(&s_cache.mutex);
        if (s_cache.timer.isValid() && s_cache.timer.elapsed() < 5000) {
            const auto it = s_cache.entries.constFind(mimeType);
            if (it != s_cache.entries.constEnd())
                return it.value();
        } else {
            s_cache.entries.clear();
            s_cache.timer.restart();
        }
    }

    QString result;
    if (!findHostExecutable(QStringLiteral("xdg-mime")).isEmpty()) {
        bool ok = false;
        const QString out = runHostCommand(
            QStringLiteral("xdg-mime"),
            {QStringLiteral("query"), QStringLiteral("default"), mimeType},
            1500,
            &ok);
        if (ok)
            result = out.trimmed();
    }

    QMutexLocker locker(&s_cache.mutex);
    s_cache.entries.insert(mimeType, result);
    return result;
}

/// Collects installed Flatpak application IDs in a single cached call (5s TTL) for fast UI client discovery.
static QSet<QString> detectInstalledFlatpaks()
{
    struct FlatpakCache {
        QMutex mutex;
        QElapsedTimer timer;
        QSet<QString> apps;
    };
    static FlatpakCache s_cache;

    {
        QMutexLocker locker(&s_cache.mutex);
        if (s_cache.timer.isValid() && s_cache.timer.elapsed() < 5000)
            return s_cache.apps;
    }

    QSet<QString> installed;
    const QString flatpak = findHostExecutable(QStringLiteral("flatpak"));
    if (!flatpak.isEmpty()) {
        bool ok = false;
        const QString out = runHostCommand(
            flatpak,
            {QStringLiteral("list"), QStringLiteral("--app"), QStringLiteral("--columns=application")},
            1500,
            &ok);
        if (ok) {
            const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &line : lines) {
                const QString appId = line.trimmed();
                if (!appId.isEmpty())
                    installed.insert(appId);
            }
        }
    }

    QMutexLocker locker(&s_cache.mutex);
    s_cache.apps = installed;
    s_cache.timer.restart();
    return installed;
}

/// Starts a Linux client executable only if it is actually installed on the system (or host when inside Flatpak).
static bool tryStartInstalled(const QString &program, const QStringList &args)
{
    const QString resolved = findHostExecutable(program);
    if (resolved.isEmpty())
        return false;
    return startHostProcessDetached(resolved, args);
}

/// Starts a Flatpak application if flatpak and the given app ID are installed.
static bool tryStartFlatpak(const QString &appId, const QStringList &args)
{
    const QString flatpak = findHostExecutable(QStringLiteral("flatpak"));
    if (flatpak.isEmpty())
        return false;
    if (!detectInstalledFlatpaks().contains(appId)) {
        bool ok = false;
        runHostCommand(flatpak, {QStringLiteral("info"), appId}, 1500, &ok);
        if (!ok)
            return false;
    }
    QStringList runArgs = {QStringLiteral("run"), appId};
    runArgs.append(args);
    return startHostProcessDetached(flatpak, runArgs);
}

static QString findFirstLinuxBinary(const QStringList &names)
{
    for (const QString &name : names) {
        const QString resolved = findHostExecutable(name);
        if (!resolved.isEmpty())
            return resolved;
    }
    return QString();
}

static QString findLinuxTelnetExecutable()
{
    return findFirstLinuxBinary({QStringLiteral("telnet"), QStringLiteral("telnet-ssl")});
}

static bool openHostUrl(const QUrl &url)
{
    if (isRunningInFlatpak()) {
        const QString scheme = url.scheme().toLower();
        const bool isRemoteScheme = (scheme == QLatin1String("vnc")
                                     || scheme == QLatin1String("rdp")
                                     || scheme == QLatin1String("ssh")
                                     || scheme == QLatin1String("telnet")
                                     || scheme == QLatin1String("smb")
                                     || scheme == QLatin1String("nfs")
                                     || scheme == QLatin1String("ftp"));
        if (isRemoteScheme) {
            if (tryStartInstalled(QStringLiteral("xdg-open"), {url.toString()}))
                return true;
            if (tryStartInstalled(QStringLiteral("gio"), {QStringLiteral("open"), url.toString()}))
                return true;
            return QDesktopServices::openUrl(url);
        }
        if (QDesktopServices::openUrl(url))
            return true;
        if (tryStartInstalled(QStringLiteral("xdg-open"), {url.toString()}))
            return true;
        return tryStartInstalled(QStringLiteral("gio"), {QStringLiteral("open"), url.toString()});
    }
    if (tryStartInstalled(QStringLiteral("xdg-open"), {url.toString()}))
        return true;
    if (tryStartInstalled(QStringLiteral("gio"), {QStringLiteral("open"), url.toString()}))
        return true;
    return QDesktopServices::openUrl(url);
}

static bool tryLaunchDesktopHandler(RemoteProtocol protocol,
                                    const QString &desktopId,
                                    quint32 ip,
                                    quint16 port,
                                    const QString &uri,
                                    const QString &user = QString())
{
    if (desktopId.isEmpty() || desktopId.contains(QLatin1String("openipscanner"), Qt::CaseInsensitive))
        return false;

    QStringList cmd = resolveDesktopFileCommand(desktopId);
    if (!cmd.isEmpty()) {
        const QString prog = cmd.takeFirst();
        const QString resolvedProg = findHostExecutable(prog);
        if (!resolvedProg.isEmpty()) {
            const QString hintName = cmd.isEmpty() ? resolvedProg : cmd.last();
            QStringList finalArgs = cmd;
            finalArgs.append(Launcher::buildCustomArguments(protocol, hintName, QString(), ip, port, user));
            if (startHostProcessDetached(resolvedProg, finalArgs))
                return true;
        }
    }
    return openHostUrl(QUrl(uri));
}

static bool launchCommandInLinuxTerminal(const QStringList &command)
{
    // 1. User's configured desktop environment terminal
    for (const QStringList &term : preferredTerminals()) {
        if (startTerminal(term, command))
            return true;
    }

    // 2. Well-known native Linux terminal emulators
    const QStringList fallbacks = {
        QStringLiteral("ptyxis"),
        QStringLiteral("kgx"),
        QStringLiteral("gnome-console"),
        QStringLiteral("gnome-terminal"),
        QStringLiteral("konsole"),
        QStringLiteral("xfce4-terminal"),
        QStringLiteral("mate-terminal"),
        QStringLiteral("tilix"),
        QStringLiteral("terminator"),
        QStringLiteral("qterminal"),
        QStringLiteral("lxterminal"),
        QStringLiteral("cosmic-term"),
        QStringLiteral("alacritty"),
        QStringLiteral("kitty"),
        QStringLiteral("ghostty"),
        QStringLiteral("wezterm"),
        QStringLiteral("foot"),
        QStringLiteral("blackbox"),
        QStringLiteral("blackbox-terminal"),
        QStringLiteral("rio"),
        QStringLiteral("deepin-terminal"),
        QStringLiteral("sakura"),
        QStringLiteral("urxvt"),
        QStringLiteral("xterm"),
        QStringLiteral("uxterm")
    };
    for (const QString &term : fallbacks) {
        if (startTerminal({term}, command))
            return true;
    }

    // 3. Flatpak terminal fallbacks
    struct FlatpakTerminal { const char *appId; const char *name; };
    const FlatpakTerminal flatpakTerms[] = {
        {"app.devsuite.Ptyxis", "ptyxis"},
        {"org.gnome.Console", "kgx"},
        {"org.kde.konsole", "konsole"},
        {"org.wezfurlong.wezterm", "wezterm"},
        {"com.raggesilver.BlackBox", "blackbox"}
    };
    for (const FlatpakTerminal &ft : flatpakTerms) {
        const QStringList termArgs = Launcher::buildLinuxTerminalArguments(
            QString::fromLatin1(ft.name), {}, {}, command);
        if (tryStartFlatpak(QString::fromLatin1(ft.appId), termArgs))
            return true;
    }
    return false;
}
#endif

static void saveChoice(QSettings &settings, const QString &prefix, const RemoteClientChoice &choice)
{
    const QString cleanId = choice.clientId.trimmed().isEmpty() ? QStringLiteral("auto") : choice.clientId.trimmed();
    settings.setValue(prefix + QStringLiteral("Client"), cleanId);
    settings.setValue(prefix + QStringLiteral("CustomPath"), choice.customPath.trimmed());
    settings.setValue(prefix + QStringLiteral("CustomArgs"), choice.customArgs.trimmed());
}

static RemoteClientChoice loadChoice(QSettings &settings, const QString &prefix)
{
    RemoteClientChoice choice;
    choice.clientId = settings.value(prefix + QStringLiteral("Client"), QStringLiteral("auto")).toString().trimmed();
    if (choice.clientId.isEmpty())
        choice.clientId = QStringLiteral("auto");
    choice.customPath = settings.value(prefix + QStringLiteral("CustomPath")).toString().trimmed();
    choice.customArgs = settings.value(prefix + QStringLiteral("CustomArgs")).toString().trimmed();
    return choice;
}

void RemoteClientPreferences::save(QSettings &settings) const
{
    settings.beginGroup(QStringLiteral("ExternalTools"));
    saveChoice(settings, QStringLiteral("rdp"), rdp);
    saveChoice(settings, QStringLiteral("ssh"), ssh);
    saveChoice(settings, QStringLiteral("telnet"), telnet);
    saveChoice(settings, QStringLiteral("vnc"), vnc);
    settings.endGroup();
}

void RemoteClientPreferences::load(QSettings &settings)
{
    settings.beginGroup(QStringLiteral("ExternalTools"));
    rdp = loadChoice(settings, QStringLiteral("rdp"));
    ssh = loadChoice(settings, QStringLiteral("ssh"));
    telnet = loadChoice(settings, QStringLiteral("telnet"));
    vnc = loadChoice(settings, QStringLiteral("vnc"));
    settings.endGroup();
}

RemoteClientPreferences Launcher::loadClientPreferences()
{
    QSettings settings;
    RemoteClientPreferences prefs;
    prefs.load(settings);
    return prefs;
}

void Launcher::saveClientPreferences(const RemoteClientPreferences &prefs)
{
    QSettings settings;
    prefs.save(settings);
    settings.sync();
}

QString Launcher::resolveCustomExecutable(const QString &pathOrCommand)
{
    const QString trimmed = pathOrCommand.trimmed();
    if (trimmed.isEmpty())
        return QString();

    if (trimmed.contains(QLatin1Char('/')) || trimmed.contains(QLatin1Char('\\'))) {
        const QFileInfo fi(trimmed);
        if (fi.exists() && fi.isFile()) {
#ifdef Q_OS_WIN
            return fi.absoluteFilePath();
#else
            if (fi.isExecutable())
                return fi.absoluteFilePath();
#endif
        }
#ifndef Q_OS_WIN
        if (isRunningInFlatpak())
            return findHostExecutable(trimmed);
#endif
        return QString();
    }

#ifdef Q_OS_WIN
    return QStandardPaths::findExecutable(trimmed);
#else
    return findHostExecutable(trimmed);
#endif
}

QStringList Launcher::buildCustomArguments(RemoteProtocol protocol,
                                           const QString &programPath,
                                           const QString &customArgsTemplate,
                                           quint32 ip,
                                           quint16 port,
                                           const QString &user)
{
    const QString ipStr = ipToString(ip);
    const QString portStr = QString::number(port);
    const QString safeUser = sanitizeUsername(user);
    const QString target = safeUser.isEmpty() ? ipStr : QStringLiteral("%1@%2").arg(safeUser, ipStr);

    quint16 defaultPort = 3389;
    QString scheme = QStringLiteral("rdp");
    if (protocol == RemoteProtocol::Ssh) {
        defaultPort = 22;
        scheme = QStringLiteral("ssh");
    } else if (protocol == RemoteProtocol::Telnet) {
        defaultPort = 23;
        scheme = QStringLiteral("telnet");
    } else if (protocol == RemoteProtocol::Vnc) {
        defaultPort = 5900;
        scheme = QStringLiteral("vnc");
    }

    const QString hostPort = (port == defaultPort) ? ipStr : QStringLiteral("%1:%2").arg(ipStr).arg(port);
    const QString hostVnc = (port == 5900) ? ipStr : QStringLiteral("%1::%2").arg(ipStr).arg(port);
    const QString uri = (protocol == RemoteProtocol::Ssh)
        ? ((port == 22) ? QStringLiteral("ssh://%1").arg(target)
                        : QStringLiteral("ssh://%1:%2").arg(target).arg(port))
        : QStringLiteral("%1://%2").arg(scheme, hostPort);

    const QString tmpl = customArgsTemplate.trimmed();
    if (!tmpl.isEmpty()) {
        const QStringList rawTokens = QProcess::splitCommand(tmpl);
        QStringList resolvedTokens;
        resolvedTokens.reserve(rawTokens.size());
        for (QString tok : rawTokens) {
            if (safeUser.isEmpty())
                tok.replace(QLatin1String("{user}@"), QString());
            tok.replace(QLatin1String("{host_port}"), hostPort);
            tok.replace(QLatin1String("{host_vnc}"), hostVnc);
            tok.replace(QLatin1String("{host}"), ipStr);
            tok.replace(QLatin1String("{port}"), portStr);
            tok.replace(QLatin1String("{user}"), safeUser);
            tok.replace(QLatin1String("{target}"), target);
            tok.replace(QLatin1String("{uri}"), uri);
            if (!tok.isEmpty())
                resolvedTokens.append(tok);
        }
        return resolvedTokens;
    }

    const QString baseName = QFileInfo(programPath.trimmed()).fileName().toLower();
    switch (protocol) {
    case RemoteProtocol::Rdp:
        if (baseName.contains(QLatin1String("mstsc")) || baseName.contains(QLatin1String("freerdp")))
            return {QStringLiteral("/v:") + hostPort};
        if (baseName.contains(QLatin1String("remmina")))
            return {QStringLiteral("-c"), uri};
        if (baseName.contains(QLatin1String("rdesktop")))
            return {hostPort};
        return {uri};

    case RemoteProtocol::Ssh: {
        QStringList sshArgs;
        if (port != 22)
            sshArgs << QStringLiteral("-p") << portStr;
        sshArgs << target;

        if (baseName.contains(QLatin1String("putty")) || baseName.contains(QLatin1String("kitty")))
            return {QStringLiteral("-ssh"), QStringLiteral("-P"), portStr, target};
        if (baseName.contains(QLatin1String("remmina")))
            return {QStringLiteral("-c"), uri};
        if (baseName == QLatin1String("wt") || baseName == QLatin1String("wt.exe")) {
            QStringList wtArgs = {QStringLiteral("--"), QStringLiteral("ssh")};
            wtArgs.append(sshArgs);
            return wtArgs;
        }
        if (baseName == QLatin1String("ssh") || baseName == QLatin1String("ssh.exe"))
            return sshArgs;
        return {uri};
    }

    case RemoteProtocol::Telnet: {
        if (baseName.contains(QLatin1String("putty")) || baseName.contains(QLatin1String("kitty")))
            return {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr};
        if (baseName.contains(QLatin1String("ttermpro")))
            return {ipStr, QStringLiteral("/P=") + portStr, QStringLiteral("/T=1")};
        if (baseName.contains(QLatin1String("mobaxterm")))
            return {QStringLiteral("-newtab"), QStringLiteral("telnet -r %1 %2").arg(ipStr, portStr)};
        if (baseName.contains(QLatin1String("securecrt")))
            return {QStringLiteral("/T"), QStringLiteral("/TELNET"), ipStr, portStr};
        if (baseName == QLatin1String("wt") || baseName == QLatin1String("wt.exe"))
            return {QStringLiteral("--"), QStringLiteral("telnet"), ipStr, portStr};
        if (baseName == QLatin1String("telnet") || baseName == QLatin1String("telnet.exe")
            || baseName == QLatin1String("telnet-ssl")) {
            return {ipStr, portStr};
        }
        return {uri};
    }

    case RemoteProtocol::Vnc:
        if (baseName.contains(QLatin1String("remmina")))
            return {QStringLiteral("-c"), uri};
        if (baseName.contains(QLatin1String("krdc"))
            || baseName.contains(QLatin1String("connections"))
            || baseName.contains(QLatin1String("vinagre"))) {
            return {uri};
        }
        if (baseName.contains(QLatin1String("gvncviewer")))
            return {hostPort};
        return {hostVnc};
    }
    return {};
}

QProcessEnvironment Launcher::sanitizeLinuxChildEnvironment(const QProcessEnvironment &input)
{
    QProcessEnvironment env = input;

    QStringList bundlePrefixes;
    for (const QString &var : {QStringLiteral("OIS_BUNDLE_DIR"), QStringLiteral("APPDIR")}) {
        QString p = env.value(var).trimmed();
        while (p.size() > 1 && p.endsWith(QLatin1Char('/')))
            p.chop(1);
        if (!p.isEmpty() && !bundlePrefixes.contains(p))
            bundlePrefixes.append(p);
    }

    if (env.value(QStringLiteral("OIS_ENV_SAVED")) == QLatin1String("1")) {
        struct RestorePair { const char *target; const char *saved; bool keepIfOrigMissing; };
        const RestorePair pairs[] = {
            {"PATH", "OIS_ORIG_PATH", true},
            {"LD_LIBRARY_PATH", "OIS_ORIG_LD_LIBRARY_PATH", false},
            {"QT_PLUGIN_PATH", "OIS_ORIG_QT_PLUGIN_PATH", false},
            {"QT_QPA_PLATFORM_PLUGIN_PATH", "OIS_ORIG_QT_QPA_PLATFORM_PLUGIN_PATH", false},
            {"XDG_DATA_DIRS", "OIS_ORIG_XDG_DATA_DIRS", true},
            {"QT_QPA_PLATFORM", "OIS_ORIG_QT_QPA_PLATFORM", false}
        };
        for (const RestorePair &pair : pairs) {
            const QString targetKey = QString::fromLatin1(pair.target);
            const QString savedKey = QString::fromLatin1(pair.saved);
            if (env.contains(savedKey))
                env.insert(targetKey, env.value(savedKey));
            else if (!pair.keepIfOrigMissing)
                env.remove(targetKey);
        }
    }

    auto isBundlePathEntry = [&bundlePrefixes](const QString &rawEntry) -> bool {
        QString entry = rawEntry.trimmed();
        if (entry.isEmpty())
            return true;
        while (entry.size() > 1 && entry.endsWith(QLatin1Char('/')))
            entry.chop(1);
        for (const QString &prefix : bundlePrefixes) {
            if (entry == prefix || entry.startsWith(prefix + QLatin1Char('/')))
                return true;
        }
        if (entry == QLatin1String("/app/lib") || entry.startsWith(QLatin1String("/app/lib/"))
            || entry == QLatin1String("/app/plugins") || entry.startsWith(QLatin1String("/app/plugins/"))) {
            return true;
        }
        if (entry.contains(QLatin1String("/.mount_"))
            || entry.contains(QLatin1String("/openipscanner-appimage."))) {
            return true;
        }
        return false;
    };

    for (const QString &key : {QStringLiteral("LD_LIBRARY_PATH"),
                               QStringLiteral("QT_PLUGIN_PATH"),
                               QStringLiteral("QT_QPA_PLATFORM_PLUGIN_PATH"),
                               QStringLiteral("XDG_DATA_DIRS"),
                               QStringLiteral("PATH")}) {
        if (!env.contains(key))
            continue;
        const QStringList parts = env.value(key).split(QLatin1Char(':'), Qt::SkipEmptyParts);
        QStringList kept;
        kept.reserve(parts.size());
        for (const QString &part : parts) {
            if (!isBundlePathEntry(part))
                kept.append(part);
        }
        if (kept.isEmpty()) {
            if (key != QLatin1String("PATH"))
                env.remove(key);
        } else {
            env.insert(key, kept.join(QLatin1Char(':')));
        }
    }

    for (const QString &internalKey : {QStringLiteral("OIS_ENV_SAVED"),
                                       QStringLiteral("OIS_BUNDLE_DIR"),
                                       QStringLiteral("OIS_ORIG_PATH"),
                                       QStringLiteral("OIS_ORIG_LD_LIBRARY_PATH"),
                                       QStringLiteral("OIS_ORIG_QT_PLUGIN_PATH"),
                                       QStringLiteral("OIS_ORIG_QT_QPA_PLATFORM_PLUGIN_PATH"),
                                       QStringLiteral("OIS_ORIG_XDG_DATA_DIRS"),
                                       QStringLiteral("OIS_ORIG_QT_QPA_PLATFORM"),
                                       QStringLiteral("APPIMAGE"),
                                       QStringLiteral("APPDIR"),
                                       QStringLiteral("OWD")}) {
        env.remove(internalKey);
    }

    return env;
}

QStringList Launcher::parseDesktopExecLine(const QString &execValue)
{
    const QStringList raw = QProcess::splitCommand(execValue.trimmed());
    if (raw.isEmpty())
        return {};

    int idx = 0;
    const QString firstName = QFileInfo(raw.first()).fileName();
    if (firstName == QLatin1String("env")) {
        ++idx;
        static const QRegularExpression envAssignRx(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*="));
        while (idx < raw.size()) {
            const QString &tok = raw.at(idx);
            if (tok == QLatin1String("-u") || tok == QLatin1String("--unset")) {
                idx += 2;
                continue;
            }
            if (tok == QLatin1String("-i") || tok.startsWith(QLatin1String("--ignore-environment"))) {
                ++idx;
                continue;
            }
            if (envAssignRx.match(tok).hasMatch()) {
                ++idx;
                continue;
            }
            break;
        }
    }

    static const QSet<QString> fieldCodes = {
        QStringLiteral("%f"), QStringLiteral("%F"),
        QStringLiteral("%u"), QStringLiteral("%U"),
        QStringLiteral("%d"), QStringLiteral("%D"),
        QStringLiteral("%n"), QStringLiteral("%N"),
        QStringLiteral("%i"), QStringLiteral("%c"),
        QStringLiteral("%k"), QStringLiteral("%v"),
        QStringLiteral("%m"), QStringLiteral("@@"),
        QStringLiteral("@@u")
    };

    bool isFlatpakRun = false;
    if (idx < raw.size() && QFileInfo(raw.at(idx)).fileName() == QLatin1String("flatpak")) {
        for (int j = idx + 1; j < raw.size(); ++j) {
            if (raw.at(j) == QLatin1String("run")) {
                isFlatpakRun = true;
                break;
            }
        }
    }

    QStringList result;
    for (; idx < raw.size(); ++idx) {
        const QString &tok = raw.at(idx);
        if (tok.isEmpty() || fieldCodes.contains(tok))
            continue;
        if (isFlatpakRun && tok == QLatin1String("--file-forwarding"))
            continue;
        result.append(tok);
    }
    return result;
}

QStringList Launcher::buildLinuxTerminalArguments(const QString &terminalName,
                                                  const QStringList &baseArgs,
                                                  const QString &execArgHint,
                                                  const QStringList &command)
{
    auto posixShellJoin = [](const QStringList &parts) -> QString {
        QStringList quoted;
        quoted.reserve(parts.size());
        for (QString p : parts) {
            p.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
            quoted.append(QLatin1Char('\'') + p + QLatin1Char('\''));
        }
        return quoted.join(QLatin1Char(' '));
    };

    QString name = terminalName.trimmed().toLower();
    if (name == QLatin1String("app.devsuite.ptyxis")) {
        name = QStringLiteral("ptyxis");
    } else if (name == QLatin1String("org.gnome.console")) {
        name = QStringLiteral("kgx");
    } else if (name == QLatin1String("org.kde.konsole")) {
        name = QStringLiteral("konsole");
    } else if (name == QLatin1String("org.wezfurlong.wezterm")) {
        name = QStringLiteral("wezterm");
    } else if (name == QLatin1String("com.raggesilver.blackbox")) {
        name = QStringLiteral("blackbox");
    } else if (name.endsWith(QLatin1String(".appimage"))) {
        static const char *const knownAppImageTerms[] = {
            "wezterm", "kitty", "foot", "ptyxis", "gnome-terminal", "gnome-console",
            "kgx", "xfce4-terminal", "mate-terminal", "terminator", "tilix",
            "blackbox", "konsole", "alacritty", "ghostty", "cosmic-term",
            "qterminal", "lxterminal", "rio", "sakura", "urxvt", "xterm"
        };
        for (const char *known : knownAppImageTerms) {
            if (name.contains(QLatin1String(known))) {
                name = QString::fromLatin1(known);
                break;
            }
        }
    }
    QStringList args = baseArgs;

    if (name == QLatin1String("xdg-terminal-exec")
        || name == QLatin1String("kitty")
        || name == QLatin1String("foot")) {
        args.append(command);
    } else if (name == QLatin1String("gnome-terminal")
               || name == QLatin1String("kgx")
               || name == QLatin1String("gnome-console")
               || name == QLatin1String("ptyxis")) {
        args << QStringLiteral("--");
        args.append(command);
    } else if (name == QLatin1String("wezterm")) {
        args << QStringLiteral("start") << QStringLiteral("--");
        args.append(command);
    } else if (name == QLatin1String("xfce4-terminal")
               || name == QLatin1String("mate-terminal")
               || name == QLatin1String("terminator")
               || name == QLatin1String("gnome-terminal.wrapper")
               || name == QLatin1String("xfce4-terminal.wrapper")
               || name == QLatin1String("mate-terminal.wrapper")) {
        args << QStringLiteral("-x");
        args.append(command);
    } else if (name == QLatin1String("tilix") || name == QLatin1String("tilix.wrapper")) {
        args << QStringLiteral("-e") << posixShellJoin(command);
    } else if (name == QLatin1String("blackbox") || name == QLatin1String("blackbox-terminal")) {
        args << QStringLiteral("-c") << posixShellJoin(command);
    } else if (name == QLatin1String("konsole")
               || name == QLatin1String("alacritty")
               || name == QLatin1String("ghostty")
               || name == QLatin1String("cosmic-term")
               || name == QLatin1String("qterminal")
               || name == QLatin1String("lxterminal")
               || name == QLatin1String("xterm")
               || name == QLatin1String("uxterm")
               || name == QLatin1String("urxvt")
               || name == QLatin1String("rxvt")
               || name == QLatin1String("st")
               || name == QLatin1String("rio")
               || name == QLatin1String("deepin-terminal")
               || name == QLatin1String("sakura")) {
        args << QStringLiteral("-e");
        args.append(command);
    } else if (!execArgHint.isEmpty()) {
        args << execArgHint;
        args.append(command);
    } else {
        args << QStringLiteral("-e");
        args.append(command);
    }

    return args;
}

QVector<RemoteClientOption> Launcher::availableClients(RemoteProtocol protocol)
{
    QVector<RemoteClientOption> options;

#ifdef Q_OS_WIN
    auto addOpt = [&options](const QString &id, const QString &name, const QString &path) {
        RemoteClientOption opt;
        opt.id = id;
        opt.displayName = name;
        opt.installed = !path.isEmpty();
        opt.detectedPath = opt.installed ? QDir::toNativeSeparators(path) : QString();
        options.append(opt);
    };

    switch (protocol) {
    case RemoteProtocol::Rdp: {
        const QString mstsc = windowsSystemExecutable(QStringLiteral("mstsc.exe"));
        addOpt(QStringLiteral("mstsc"),
               QStringLiteral("Microsoft Remote Desktop (mstsc)"),
               QFileInfo::exists(mstsc) ? mstsc : QString());
        addOpt(QStringLiteral("wfreerdp"),
               QStringLiteral("FreeRDP (wfreerdp)"),
               findWindowsProgram({QStringLiteral("wfreerdp.exe")}, {QStringLiteral("FreeRDP\\bin\\wfreerdp.exe")}));
        break;
    }
    case RemoteProtocol::Ssh: {
        const QString sshExe = findWindowsOpenSshExecutable();
        addOpt(QStringLiteral("openssh"), QStringLiteral("OpenSSH (System Terminal)"), sshExe);

        const QString wtExe = findWindowsProgram({QStringLiteral("wt.exe")},
                                                 {QStringLiteral("Microsoft\\WindowsApps\\wt.exe")});
        addOpt(QStringLiteral("wt-ssh"),
               QStringLiteral("Windows Terminal (OpenSSH)"),
               (!sshExe.isEmpty() && !wtExe.isEmpty()) ? wtExe : QString());
        addOpt(QStringLiteral("putty"),
               QStringLiteral("PuTTY"),
               findWindowsProgram({QStringLiteral("putty.exe")}, {QStringLiteral("PuTTY\\putty.exe")}));
        addOpt(QStringLiteral("kitty"),
               QStringLiteral("KiTTY"),
               findWindowsProgram({QStringLiteral("kitty.exe")}, {QStringLiteral("KiTTY\\kitty.exe")}));
        break;
    }
    case RemoteProtocol::Telnet: {
        const QString telnetExe = findWindowsTelnetExecutable();
        addOpt(QStringLiteral("telnet-terminal"), QStringLiteral("Telnet (System Terminal)"), telnetExe);

        const QString wtExe = findWindowsProgram({QStringLiteral("wt.exe")},
                                                 {QStringLiteral("Microsoft\\WindowsApps\\wt.exe")});
        addOpt(QStringLiteral("wt-telnet"),
               QStringLiteral("Windows Terminal (Telnet)"),
               (!telnetExe.isEmpty() && !wtExe.isEmpty()) ? wtExe : QString());
        addOpt(QStringLiteral("putty"),
               QStringLiteral("PuTTY"),
               findWindowsProgram({QStringLiteral("putty.exe")}, {QStringLiteral("PuTTY\\putty.exe")}));
        addOpt(QStringLiteral("kitty"),
               QStringLiteral("KiTTY"),
               findWindowsProgram({QStringLiteral("kitty.exe")}, {QStringLiteral("KiTTY\\kitty.exe")}));
        addOpt(QStringLiteral("teraterm"),
               QStringLiteral("Tera Term"),
               findWindowsProgram({QStringLiteral("ttermpro.exe")},
                                  {QStringLiteral("teraterm\\ttermpro.exe"),
                                   QStringLiteral("teraterm5\\ttermpro.exe")}));
        addOpt(QStringLiteral("mobaxterm"),
               QStringLiteral("MobaXterm"),
               findWindowsProgram({QStringLiteral("MobaXterm.exe")},
                                  {QStringLiteral("Mobatek\\MobaXterm\\MobaXterm.exe")}));
        addOpt(QStringLiteral("securecrt"),
               QStringLiteral("SecureCRT"),
               findWindowsProgram({QStringLiteral("SecureCRT.exe")},
                                  {QStringLiteral("VanDyke Software\\SecureCRT\\SecureCRT.exe"),
                                   QStringLiteral("VanDyke Software\\Clients\\SecureCRT.exe")}));
        break;
    }
    case RemoteProtocol::Vnc:
        addOpt(QStringLiteral("realvnc"),
               QStringLiteral("RealVNC Viewer"),
               findWindowsVncVendor({QStringLiteral("RealVNC\\VNC Viewer\\vncviewer.exe")},
                                    {QStringLiteral("realvnc")}));
        addOpt(QStringLiteral("tightvnc"),
               QStringLiteral("TightVNC Viewer"),
               findWindowsProgram({QStringLiteral("tvnviewer.exe")}, {QStringLiteral("TightVNC\\tvnviewer.exe")}));
        addOpt(QStringLiteral("tigervnc"),
               QStringLiteral("TigerVNC Viewer"),
               findWindowsVncVendor({QStringLiteral("TigerVNC\\vncviewer.exe")},
                                    {QStringLiteral("tigervnc")}));
        addOpt(QStringLiteral("ultravnc"),
               QStringLiteral("UltraVNC Viewer"),
               findWindowsVncVendor({QStringLiteral("uvnc bvba\\UltraVNC\\vncviewer.exe"),
                                     QStringLiteral("UltraVNC\\vncviewer.exe")},
                                    {QStringLiteral("ultravnc"), QStringLiteral("uvnc")}));
        addOpt(QStringLiteral("turbovnc"),
               QStringLiteral("TurboVNC Viewer"),
               findWindowsVncVendor({QStringLiteral("TurboVNC\\vncviewer.exe")},
                                    {QStringLiteral("turbovnc")}));
        break;
    }
#else
    const QSet<QString> flatpaks = detectInstalledFlatpaks();
    auto detectNativeOrFlatpak = [&flatpaks](const QStringList &bins, const QString &flatpakId) -> QString {
        if (const QString bin = findFirstLinuxBinary(bins); !bin.isEmpty())
            return bin;
        if (!flatpakId.isEmpty() && flatpaks.contains(flatpakId))
            return QStringLiteral("Flatpak: %1").arg(flatpakId);
        return QString();
    };
    auto addOpt = [&options](const QString &id, const QString &name, const QString &path) {
        RemoteClientOption opt;
        opt.id = id;
        opt.displayName = name;
        opt.detectedPath = path;
        opt.installed = !path.isEmpty();
        options.append(opt);
    };

    switch (protocol) {
    case RemoteProtocol::Rdp:
        addOpt(QStringLiteral("remmina"), QStringLiteral("Remmina"),
               detectNativeOrFlatpak({QStringLiteral("remmina")}, QStringLiteral("org.remmina.Remmina")));
        addOpt(QStringLiteral("krdc"), QStringLiteral("KRDC (KDE)"),
               detectNativeOrFlatpak({QStringLiteral("krdc")}, QStringLiteral("org.kde.krdc")));
        addOpt(QStringLiteral("gnome-connections"), QStringLiteral("GNOME Connections"),
               detectNativeOrFlatpak({QStringLiteral("gnome-connections")}, QStringLiteral("org.gnome.Connections")));
        addOpt(QStringLiteral("xfreerdp"), QStringLiteral("FreeRDP (X11)"),
               findFirstLinuxBinary({QStringLiteral("xfreerdp3"), QStringLiteral("xfreerdp")}));
        addOpt(QStringLiteral("wlfreerdp"), QStringLiteral("FreeRDP (Wayland)"),
               findFirstLinuxBinary({QStringLiteral("wlfreerdp")}));
        addOpt(QStringLiteral("sdl-freerdp"), QStringLiteral("FreeRDP (SDL)"),
               findFirstLinuxBinary({QStringLiteral("sdl-freerdp3"), QStringLiteral("sdl-freerdp")}));
        addOpt(QStringLiteral("rdesktop"), QStringLiteral("rdesktop"),
               findFirstLinuxBinary({QStringLiteral("rdesktop")}));
        break;

    case RemoteProtocol::Ssh:
        addOpt(QStringLiteral("openssh"), QStringLiteral("OpenSSH (System Terminal)"),
               findFirstLinuxBinary({QStringLiteral("ssh")}));
        addOpt(QStringLiteral("putty"), QStringLiteral("PuTTY"),
               findFirstLinuxBinary({QStringLiteral("putty")}));
        addOpt(QStringLiteral("remmina"), QStringLiteral("Remmina"),
               detectNativeOrFlatpak({QStringLiteral("remmina")}, QStringLiteral("org.remmina.Remmina")));
        break;

    case RemoteProtocol::Telnet: {
        const QString telnetBin = findLinuxTelnetExecutable();
        addOpt(QStringLiteral("telnet-terminal"), QStringLiteral("Telnet (System Terminal)"), telnetBin);

        const QString konsoleBin = findFirstLinuxBinary({QStringLiteral("konsole")});
        addOpt(QStringLiteral("konsole-telnet"), QStringLiteral("Konsole (Telnet)"),
               (!telnetBin.isEmpty() && !konsoleBin.isEmpty()) ? konsoleBin : QString());

        const QString gnomeTermBin = findFirstLinuxBinary(
            {QStringLiteral("gnome-terminal"), QStringLiteral("kgx"), QStringLiteral("ptyxis")});
        addOpt(QStringLiteral("gnome-terminal-telnet"), QStringLiteral("GNOME Terminal (Telnet)"),
               (!telnetBin.isEmpty() && !gnomeTermBin.isEmpty()) ? gnomeTermBin : QString());

        const QString xtermBin = findFirstLinuxBinary({QStringLiteral("xterm")});
        addOpt(QStringLiteral("xterm-telnet"), QStringLiteral("XTerm (Telnet)"),
               (!telnetBin.isEmpty() && !xtermBin.isEmpty()) ? xtermBin : QString());

        addOpt(QStringLiteral("putty"), QStringLiteral("PuTTY"),
               findFirstLinuxBinary({QStringLiteral("putty")}));
        break;
    }

    case RemoteProtocol::Vnc: {
        addOpt(QStringLiteral("tigervnc"), QStringLiteral("TigerVNC Viewer"),
               detectNativeOrFlatpak({QStringLiteral("xtigervncviewer"), QStringLiteral("tigervncviewer"), QStringLiteral("vncviewer")},
                                     QStringLiteral("org.tigervnc.vncviewer")));
        addOpt(QStringLiteral("tightvnc"), QStringLiteral("TightVNC Viewer"),
               findFirstLinuxBinary({QStringLiteral("xtightvncviewer"), QStringLiteral("tightvncviewer")}));

        QString realVncPath;
        if (const QString bin = findFirstLinuxBinary({QStringLiteral("realvnc-vncviewer"), QStringLiteral("vncviewer")});
            !bin.isEmpty() && bin.toLower().contains(QLatin1String("realvnc"))) {
            realVncPath = bin;
        } else if (flatpaks.contains(QStringLiteral("com.realvnc.VNCViewer"))) {
            realVncPath = QStringLiteral("Flatpak: com.realvnc.VNCViewer");
        }
        addOpt(QStringLiteral("realvnc"), QStringLiteral("RealVNC Viewer"), realVncPath);

        addOpt(QStringLiteral("remmina"), QStringLiteral("Remmina"),
               detectNativeOrFlatpak({QStringLiteral("remmina")}, QStringLiteral("org.remmina.Remmina")));
        addOpt(QStringLiteral("krdc"), QStringLiteral("KRDC (KDE)"),
               detectNativeOrFlatpak({QStringLiteral("krdc")}, QStringLiteral("org.kde.krdc")));
        addOpt(QStringLiteral("gnome-connections"), QStringLiteral("GNOME Connections"),
               detectNativeOrFlatpak({QStringLiteral("gnome-connections")}, QStringLiteral("org.gnome.Connections")));
        addOpt(QStringLiteral("gvncviewer"), QStringLiteral("GTK-VNC Viewer (gvncviewer)"),
               findFirstLinuxBinary({QStringLiteral("gvncviewer")}));
        addOpt(QStringLiteral("vinagre"), QStringLiteral("Vinagre"),
               findFirstLinuxBinary({QStringLiteral("vinagre")}));
        break;
    }
    }
#endif

    std::stable_partition(options.begin(), options.end(), [](const RemoteClientOption &opt) {
        return opt.installed;
    });
    return options;
}

QString Launcher::resolveAutoClientDescription(RemoteProtocol protocol)
{
#ifdef Q_OS_WIN
    switch (protocol) {
    case RemoteProtocol::Rdp: {
        QString assocExe = queryWindowsAssocExecutable(QStringLiteral("rdp"));
        if (assocExe.isEmpty())
            assocExe = queryWindowsAssocExecutable(QStringLiteral(".rdp"));
        if (!assocExe.isEmpty())
            return QDir::toNativeSeparators(assocExe);

        const QString mstsc = windowsSystemExecutable(QStringLiteral("mstsc.exe"));
        if (QFileInfo::exists(mstsc))
            return QDir::toNativeSeparators(mstsc);

        const QString freerdp = findWindowsProgram(
            {QStringLiteral("wfreerdp.exe")},
            {QStringLiteral("FreeRDP\\bin\\wfreerdp.exe")});
        return freerdp.isEmpty() ? QString() : QDir::toNativeSeparators(freerdp);
    }
    case RemoteProtocol::Ssh: {
        const QString assocSsh = queryWindowsAssocExecutable(QStringLiteral("ssh"));
        if (!assocSsh.isEmpty()) {
            const QString fileName = QFileInfo(assocSsh).fileName().toLower();
            if (fileName != QLatin1String("ssh.exe") && !isNonTerminalSshHandler(fileName))
                return QDir::toNativeSeparators(assocSsh);
        }
        const QString sshExe = findWindowsOpenSshExecutable();
        if (!sshExe.isEmpty())
            return QDir::toNativeSeparators(sshExe);
        const QString puttyExe = findWindowsProgram(
            {QStringLiteral("putty.exe"), QStringLiteral("kitty.exe")},
            {QStringLiteral("PuTTY\\putty.exe"), QStringLiteral("KiTTY\\kitty.exe")});
        return puttyExe.isEmpty() ? QString() : QDir::toNativeSeparators(puttyExe);
    }
    case RemoteProtocol::Telnet: {
        const QString assocTelnet = queryWindowsAssocExecutable(QStringLiteral("telnet"));
        if (!assocTelnet.isEmpty()) {
            const QString fileName = QFileInfo(assocTelnet).fileName().toLower();
            if (fileName != QLatin1String("telnet.exe"))
                return QDir::toNativeSeparators(assocTelnet);
        }
        const QString telnetExe = findWindowsTelnetExecutable();
        if (!telnetExe.isEmpty())
            return QDir::toNativeSeparators(telnetExe);
        const QString altExe = findWindowsProgram(
            {QStringLiteral("putty.exe"), QStringLiteral("kitty.exe"), QStringLiteral("ttermpro.exe"),
             QStringLiteral("MobaXterm.exe"), QStringLiteral("SecureCRT.exe")},
            {QStringLiteral("PuTTY\\putty.exe"), QStringLiteral("KiTTY\\kitty.exe"),
             QStringLiteral("teraterm\\ttermpro.exe"), QStringLiteral("teraterm5\\ttermpro.exe"),
             QStringLiteral("Mobatek\\MobaXterm\\MobaXterm.exe"),
             QStringLiteral("VanDyke Software\\SecureCRT\\SecureCRT.exe"),
             QStringLiteral("VanDyke Software\\Clients\\SecureCRT.exe")});
        return altExe.isEmpty() ? QString() : QDir::toNativeSeparators(altExe);
    }
    case RemoteProtocol::Vnc: {
        QString vncExe = queryWindowsAssocExecutable(QStringLiteral("vnc"));
        if (vncExe.isEmpty())
            vncExe = queryWindowsAssocExecutable(QStringLiteral(".vnc"));
        if (vncExe.isEmpty()) {
            vncExe = findWindowsProgram(
                {QStringLiteral("vncviewer.exe"), QStringLiteral("tvnviewer.exe")},
                {
                    QStringLiteral("RealVNC\\VNC Viewer\\vncviewer.exe"),
                    QStringLiteral("TightVNC\\tvnviewer.exe"),
                    QStringLiteral("TigerVNC\\vncviewer.exe"),
                    QStringLiteral("uvnc bvba\\UltraVNC\\vncviewer.exe"),
                    QStringLiteral("UltraVNC\\vncviewer.exe"),
                    QStringLiteral("TurboVNC\\vncviewer.exe")
                });
        }
        return vncExe.isEmpty() ? QString() : QDir::toNativeSeparators(vncExe);
    }
    }
    return QString();
#else
    const QSet<QString> flatpaks = detectInstalledFlatpaks();
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toUpper();
    auto checkNativeOrFlatpak = [&flatpaks](const QString &bin, const QString &flatpakId) -> QString {
        if (const QString p = findHostExecutable(bin); !p.isEmpty())
            return p;
        if (!flatpakId.isEmpty() && flatpaks.contains(flatpakId))
            return QStringLiteral("Flatpak: %1").arg(flatpakId);
        return QString();
    };

    switch (protocol) {
    case RemoteProtocol::Rdp: {
        const QString def = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/rdp"));
        const QString defLower = def.toLower();
        if (defLower.contains(QLatin1String("krdc")) || (def.isEmpty() && desktop.contains(QLatin1String("KDE")))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("krdc"), QStringLiteral("org.kde.krdc")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("connections")) || (def.isEmpty() && desktop.contains(QLatin1String("GNOME")))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("gnome-connections"), QStringLiteral("org.gnome.Connections")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("remmina"))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("remmina"), QStringLiteral("org.remmina.Remmina")); !p.isEmpty())
                return p;
        }
        if (!def.isEmpty() && !defLower.contains(QLatin1String("openipscanner"))) {
            const QStringList cmd = resolveDesktopFileCommand(def);
            return cmd.isEmpty() ? def : cmd.first();
        }
        if (const QString p = findFirstLinuxBinary({
                QStringLiteral("remmina"), QStringLiteral("krdc"), QStringLiteral("gnome-connections"),
                QStringLiteral("xfreerdp3"), QStringLiteral("xfreerdp"), QStringLiteral("wlfreerdp"),
                QStringLiteral("sdl-freerdp3"), QStringLiteral("sdl-freerdp"), QStringLiteral("rdesktop")});
            !p.isEmpty()) {
            return p;
        }
        for (const QString &fp : {QStringLiteral("org.remmina.Remmina"), QStringLiteral("org.kde.krdc"), QStringLiteral("org.gnome.Connections")}) {
            if (flatpaks.contains(fp))
                return QStringLiteral("Flatpak: %1").arg(fp);
        }
        return QString();
    }
    case RemoteProtocol::Ssh: {
        const QString def = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/ssh"));
        const QString defLower = def.toLower();
        if (defLower.contains(QLatin1String("remmina"))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("remmina"), QStringLiteral("org.remmina.Remmina")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("putty"))) {
            if (const QString p = findHostExecutable(QStringLiteral("putty")); !p.isEmpty())
                return p;
        }
        if (!def.isEmpty() && !defLower.contains(QLatin1String("openipscanner"))) {
            const QStringList cmd = resolveDesktopFileCommand(def);
            return cmd.isEmpty() ? def : cmd.first();
        }
        if (const QString p = findFirstLinuxBinary({QStringLiteral("ssh"), QStringLiteral("putty"), QStringLiteral("remmina")}); !p.isEmpty())
            return p;
        if (flatpaks.contains(QStringLiteral("org.remmina.Remmina")))
            return QStringLiteral("Flatpak: org.remmina.Remmina");
        return QString();
    }
    case RemoteProtocol::Telnet: {
        const QString def = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/telnet"));
        const QString defLower = def.toLower();
        if (defLower.contains(QLatin1String("putty"))) {
            if (const QString p = findHostExecutable(QStringLiteral("putty")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("remmina"))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("remmina"), QStringLiteral("org.remmina.Remmina")); !p.isEmpty())
                return p;
        }
        if (!def.isEmpty() && !defLower.contains(QLatin1String("openipscanner"))) {
            const QStringList cmd = resolveDesktopFileCommand(def);
            return cmd.isEmpty() ? def : cmd.first();
        }
        if (const QString p = findLinuxTelnetExecutable(); !p.isEmpty())
            return p;
        if (const QString p = findHostExecutable(QStringLiteral("putty")); !p.isEmpty())
            return p;
        return QString();
    }
    case RemoteProtocol::Vnc: {
        QString def = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/vnc"));
        if (def.isEmpty())
            def = xdgDefaultDesktopId(QStringLiteral("application/x-vnc"));
        const QString defLower = def.toLower();
        if (defLower.contains(QLatin1String("krdc")) || (def.isEmpty() && desktop.contains(QLatin1String("KDE")))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("krdc"), QStringLiteral("org.kde.krdc")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("connections")) || (def.isEmpty() && desktop.contains(QLatin1String("GNOME")))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("gnome-connections"), QStringLiteral("org.gnome.Connections")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("remmina"))) {
            if (const QString p = checkNativeOrFlatpak(QStringLiteral("remmina"), QStringLiteral("org.remmina.Remmina")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("tigervnc"))) {
            if (const QString p = findFirstLinuxBinary({QStringLiteral("xtigervncviewer"), QStringLiteral("tigervncviewer"), QStringLiteral("vncviewer")}); !p.isEmpty())
                return p;
            if (flatpaks.contains(QStringLiteral("org.tigervnc.vncviewer")))
                return QStringLiteral("Flatpak: org.tigervnc.vncviewer");
        } else if (defLower.contains(QLatin1String("realvnc"))) {
            if (const QString p = findFirstLinuxBinary({QStringLiteral("realvnc-vncviewer"), QStringLiteral("vncviewer")}); !p.isEmpty())
                return p;
            if (flatpaks.contains(QStringLiteral("com.realvnc.VNCViewer")))
                return QStringLiteral("Flatpak: com.realvnc.VNCViewer");
        } else if (defLower.contains(QLatin1String("tightvnc"))) {
            if (const QString p = findFirstLinuxBinary({QStringLiteral("xtightvncviewer"), QStringLiteral("tightvncviewer")}); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("vinagre"))) {
            if (const QString p = findHostExecutable(QStringLiteral("vinagre")); !p.isEmpty())
                return p;
        } else if (defLower.contains(QLatin1String("gvncviewer"))) {
            if (const QString p = findHostExecutable(QStringLiteral("gvncviewer")); !p.isEmpty())
                return p;
        }
        if (!def.isEmpty() && !defLower.contains(QLatin1String("openipscanner"))) {
            const QStringList cmd = resolveDesktopFileCommand(def);
            return cmd.isEmpty() ? def : cmd.first();
        }
        if (const QString p = findFirstLinuxBinary({
                QStringLiteral("vncviewer"), QStringLiteral("xtigervncviewer"), QStringLiteral("tigervncviewer"),
                QStringLiteral("realvnc-vncviewer"), QStringLiteral("xtightvncviewer"), QStringLiteral("tightvncviewer"),
                QStringLiteral("remmina"), QStringLiteral("krdc"), QStringLiteral("gnome-connections"),
                QStringLiteral("gvncviewer"), QStringLiteral("vinagre"), QStringLiteral("ssvncviewer")});
            !p.isEmpty()) {
            return p;
        }
        for (const QString &fp : {QStringLiteral("org.tigervnc.vncviewer"), QStringLiteral("com.realvnc.VNCViewer"),
                                  QStringLiteral("org.remmina.Remmina"), QStringLiteral("org.kde.krdc"),
                                  QStringLiteral("org.gnome.Connections")}) {
            if (flatpaks.contains(fp))
                return QStringLiteral("Flatpak: %1").arg(fp);
        }
        return QString();
    }
    }
    return QString();
#endif
}

bool Launcher::exploreShares(quint32 ip, const QString &shareName)
{
    const QString ipStr = ipToString(ip);
    const QString safeShare = sanitizeShareName(shareName);

#ifdef Q_OS_WIN
    QString path = QStringLiteral("\\\\%1").arg(ipStr);
    if (!safeShare.isEmpty())
        path += QStringLiteral("\\%1").arg(safeShare);
    return QProcess::startDetached(windowsSystemExecutable(QStringLiteral("explorer.exe")), {path});
#else
    QUrl url;
    url.setScheme(QStringLiteral("smb"));
    url.setHost(ipStr);
    url.setPath(safeShare.isEmpty() ? QStringLiteral("/") : QStringLiteral("/") + safeShare);
    return openHostUrl(url);
#endif
}

bool Launcher::openShare(quint32 ip, const ShareInfo &share)
{
    const QString proto = share.protocol.trimmed().toUpper();
    if (proto == QLatin1String("IPP"))
        return openHttp(ip, 631);
    if (proto == QLatin1String("FTP")) {
        QString cleanPath = share.name.trimmed();
        if (cleanPath.contains(QLatin1String("..")))
            return false;
        while (cleanPath.startsWith(QLatin1Char('/')))
            cleanPath.remove(0, 1);
        for (const QChar &ch : cleanPath) {
            if (ch.unicode() < 0x20 || ch == QLatin1Char('\\'))
                return false;
        }
        QUrl url;
        url.setScheme(QStringLiteral("ftp"));
        url.setHost(ipToString(ip));
        url.setPath(cleanPath.isEmpty() ? QStringLiteral("/") : QLatin1Char('/') + cleanPath);
#ifdef Q_OS_WIN
        return QDesktopServices::openUrl(url);
#else
        return openHostUrl(url);
#endif
    }

    if (proto == QLatin1String("NFS")) {
        QString cleanPath = share.name.trimmed();
        if (cleanPath.isEmpty())
            return false;
        for (const QChar &ch : cleanPath) {
            if (ch.unicode() < 0x20)
                return false;
        }
        if (!cleanPath.startsWith(QLatin1Char('/')))
            cleanPath.prepend(QLatin1Char('/'));
        QUrl url;
        url.setScheme(QStringLiteral("nfs"));
        url.setHost(ipToString(ip));
        url.setPath(cleanPath);
#ifdef Q_OS_WIN
        if (queryWindowsAssocExecutable(QStringLiteral("nfs")).isEmpty())
            return false;
        return QDesktopServices::openUrl(url);
#else
        return openHostUrl(url);
#endif
    }

    return exploreShares(ip, share.name);
}

bool Launcher::openHttp(quint32 ip, quint16 port)
{
    const QString url = (port == 80)
        ? QStringLiteral("http://%1/").arg(ipToString(ip))
        : QStringLiteral("http://%1:%2/").arg(ipToString(ip)).arg(port);
#ifdef Q_OS_WIN
    return QDesktopServices::openUrl(QUrl(url));
#else
    return openHostUrl(QUrl(url));
#endif
}

bool Launcher::openHttps(quint32 ip, quint16 port)
{
    const QString url = (port == 443)
        ? QStringLiteral("https://%1/").arg(ipToString(ip))
        : QStringLiteral("https://%1:%2/").arg(ipToString(ip)).arg(port);
#ifdef Q_OS_WIN
    return QDesktopServices::openUrl(QUrl(url));
#else
    return openHostUrl(QUrl(url));
#endif
}

bool Launcher::openFtp(quint32 ip, quint16 port)
{
    const QString url = (port == 21)
        ? QStringLiteral("ftp://%1/").arg(ipToString(ip))
        : QStringLiteral("ftp://%1:%2/").arg(ipToString(ip)).arg(port);
#ifdef Q_OS_WIN
    return QDesktopServices::openUrl(QUrl(url));
#else
    return openHostUrl(QUrl(url));
#endif
}

bool Launcher::launchRdp(quint32 ip, quint16 port)
{
    const QString ipStr = (port == 3389)
        ? ipToString(ip)
        : QStringLiteral("%1:%2").arg(ipToString(ip)).arg(port);

    const RemoteClientChoice choice = loadClientPreferences().rdp;
    if (choice.clientId == QLatin1String("custom")) {
        const QString exe = resolveCustomExecutable(choice.customPath);
        if (exe.isEmpty())
            return false;
        const QStringList customArgs = buildCustomArguments(RemoteProtocol::Rdp, exe, choice.customArgs, ip, port);
#ifdef Q_OS_WIN
        return QProcess::startDetached(exe, customArgs);
#else
        return startHostProcessDetached(exe, customArgs);
#endif
    }

#ifdef Q_OS_WIN
    if (choice.clientId == QLatin1String("mstsc")) {
        const QString mstsc = windowsSystemExecutable(QStringLiteral("mstsc.exe"));
        return QFileInfo::exists(mstsc) && QProcess::startDetached(mstsc, {QStringLiteral("/v:") + ipStr});
    }
    if (choice.clientId == QLatin1String("wfreerdp")) {
        const QString freerdp = findWindowsProgram(
            {QStringLiteral("wfreerdp.exe")},
            {QStringLiteral("FreeRDP\\bin\\wfreerdp.exe")});
        return !freerdp.isEmpty() && QProcess::startDetached(freerdp, {QStringLiteral("/v:") + ipStr});
    }

    // 1. Check OS protocol/file association for rdp:// or .rdp
    QString assocExe = queryWindowsAssocExecutable(QStringLiteral("rdp"));
    if (assocExe.isEmpty())
        assocExe = queryWindowsAssocExecutable(QStringLiteral(".rdp"));

    if (!assocExe.isEmpty()) {
        const QString name = QFileInfo(assocExe).fileName().toLower();
        if (name == QLatin1String("mstsc.exe") || name.contains(QLatin1String("freerdp"))) {
            if (QProcess::startDetached(assocExe, {QStringLiteral("/v:") + ipStr}))
                return true;
        } else {
            if (QProcess::startDetached(assocExe, {QStringLiteral("rdp://") + ipStr}))
                return true;
        }
    }

    // 2. Built-in Windows Remote Desktop Connection (mstsc.exe) or FreeRDP
    const QString mstsc = windowsSystemExecutable(QStringLiteral("mstsc.exe"));
    if (QFileInfo::exists(mstsc) && QProcess::startDetached(mstsc, {QStringLiteral("/v:") + ipStr}))
        return true;

    const QString freerdp = findWindowsProgram(
        {QStringLiteral("wfreerdp.exe")},
        {QStringLiteral("FreeRDP\\bin\\wfreerdp.exe")});
    if (!freerdp.isEmpty())
        return QProcess::startDetached(freerdp, {QStringLiteral("/v:") + ipStr});

    return false;
#else
    const QString rdpUri = QStringLiteral("rdp://") + ipStr;

    if (choice.clientId == QLatin1String("remmina")) {
        return tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), rdpUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), rdpUri});
    }
    if (choice.clientId == QLatin1String("krdc")) {
        return tryStartInstalled(QStringLiteral("krdc"), {rdpUri})
            || tryStartFlatpak(QStringLiteral("org.kde.krdc"), {rdpUri});
    }
    if (choice.clientId == QLatin1String("gnome-connections")) {
        return tryStartInstalled(QStringLiteral("gnome-connections"), {rdpUri})
            || tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {rdpUri});
    }
    if (choice.clientId == QLatin1String("xfreerdp")) {
        return tryStartInstalled(QStringLiteral("xfreerdp3"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")})
            || tryStartInstalled(QStringLiteral("xfreerdp"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")});
    }
    if (choice.clientId == QLatin1String("wlfreerdp")) {
        return tryStartInstalled(QStringLiteral("wlfreerdp"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")});
    }
    if (choice.clientId == QLatin1String("sdl-freerdp")) {
        return tryStartInstalled(QStringLiteral("sdl-freerdp3"), {QStringLiteral("/v:") + ipStr})
            || tryStartInstalled(QStringLiteral("sdl-freerdp"), {QStringLiteral("/v:") + ipStr});
    }
    if (choice.clientId == QLatin1String("rdesktop")) {
        return tryStartInstalled(QStringLiteral("rdesktop"), {ipStr});
    }

    const QString defaultHandler = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/rdp"));
    const QString defaultLower = defaultHandler.toLower();
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toUpper();

    // 1. Honour explicit XDG default handler or desktop-environment native client first
    if (defaultLower.contains(QLatin1String("krdc"))
        || (defaultHandler.isEmpty() && desktop.contains(QLatin1String("KDE")))) {
        if (tryStartInstalled(QStringLiteral("krdc"), {rdpUri})
            || tryStartFlatpak(QStringLiteral("org.kde.krdc"), {rdpUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("connections"))
               || (defaultHandler.isEmpty() && desktop.contains(QLatin1String("GNOME")))) {
        if (tryStartInstalled(QStringLiteral("gnome-connections"), {rdpUri})
            || tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {rdpUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("remmina"))) {
        if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), rdpUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), rdpUri}))
            return true;
    }
    if (!defaultHandler.isEmpty() && !defaultLower.contains(QLatin1String("openipscanner"))) {
        if (tryLaunchDesktopHandler(RemoteProtocol::Rdp, defaultHandler, ip, port, rdpUri))
            return true;
    }

    // 2. Probe all known Linux RDP clients in order
    if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), rdpUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("krdc"), {rdpUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("gnome-connections"), {rdpUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("xfreerdp3"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")}))
        return true;
    if (tryStartInstalled(QStringLiteral("xfreerdp"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")}))
        return true;
    if (tryStartInstalled(QStringLiteral("wlfreerdp"), {QStringLiteral("/v:") + ipStr, QStringLiteral("/dynamic-resolution")}))
        return true;
    if (tryStartInstalled(QStringLiteral("sdl-freerdp3"), {QStringLiteral("/v:") + ipStr}))
        return true;
    if (tryStartInstalled(QStringLiteral("sdl-freerdp"), {QStringLiteral("/v:") + ipStr}))
        return true;
    if (tryStartInstalled(QStringLiteral("rdesktop"), {ipStr}))
        return true;

    // 3. Flatpak fallbacks
    if (tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), rdpUri}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.kde.krdc"), {rdpUri}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {rdpUri}))
        return true;

    return false;
#endif
}

static bool runInTerminal(const QString &title, const QString &cmd, const QStringList &args)
{
#ifdef Q_OS_WIN
    QString cmdInvocation;
    if (cmd.contains(QLatin1Char('\\')) || cmd.contains(QLatin1Char('/'))) {
        const QFileInfo fi(cmd);
        if (!fi.exists() || !fi.isFile())
            return false;
        const QString nativeExe = QDir::toNativeSeparators(fi.absoluteFilePath());
        for (const QChar &ch : nativeExe) {
            if (ch.unicode() < 0x20 || ch == QLatin1Char('"') || ch == QLatin1Char('&') ||
                ch == QLatin1Char('|') || ch == QLatin1Char('<') || ch == QLatin1Char('>') ||
                ch == QLatin1Char('^') || ch == QLatin1Char('%') || ch == QLatin1Char('!')) {
                return false;
            }
        }
        cmdInvocation = QStringLiteral("\"") + nativeExe + QStringLiteral("\"");
    } else {
        cmdInvocation = quoteWindowsCmdArg(cmd);
    }
    if (cmdInvocation.isEmpty())
        return false;

    QStringList safeArgs;
    for (const QString &a : args) {
        const QString quoted = quoteWindowsCmdArg(a);
        if (!quoted.isEmpty())
            safeArgs.append(quoted);
    }
    const QString fullCmd = safeArgs.isEmpty()
        ? cmdInvocation
        : (cmdInvocation + QStringLiteral(" ") + safeArgs.join(QLatin1Char(' ')));

    wchar_t sysDir[MAX_PATH] = {0};
    if (!GetSystemDirectoryW(sysDir, MAX_PATH))
        return false;

    const std::wstring cmdExe = std::wstring(sysDir) + L"\\cmd.exe";
    const std::wstring cmdLineStr = L"\"" + cmdExe + L"\" /d /s /k \"" + fullCmd.toStdWString() + L"\"";
    std::wstring titleStr = title.toStdWString();

    std::vector<wchar_t> mutableCmd(cmdLineStr.begin(), cmdLineStr.end());
    mutableCmd.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.lpTitle = titleStr.empty() ? nullptr : titleStr.data();

    // CREATE_NEW_CONSOLE honours the Windows "Default terminal application" setting
    // (Settings -> System -> For developers -> Terminal): the console is handed off to
    // Windows Terminal automatically if selected there, otherwise the classic console host is used.
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(cmdExe.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    Q_UNUSED(title);
    // Run through sh so the terminal stays open after the command has finished.
    // The command and its arguments are passed as positional parameters ("$0" "$@"),
    // so they are never interpreted by the shell.
    QStringList fullArgs = {
        QStringLiteral("sh"), QStringLiteral("-c"),
        QStringLiteral("\"$0\" \"$@\"; printf '\\n[Press Enter to close]'; read _"),
        cmd
    };
    fullArgs.append(args);

    return launchCommandInLinuxTerminal(fullArgs);
#endif
}

bool Launcher::launchSsh(quint32 ip, quint16 port, const QString &user)
{
    const QString ipStr = ipToString(ip);
    const QString safeUser = sanitizeUsername(user);
    QString target = ipStr;
    if (!safeUser.isEmpty())
        target = QStringLiteral("%1@%2").arg(safeUser, ipStr);

    QStringList sshArgs;
    if (port != 22) {
        sshArgs << QStringLiteral("-p") << QString::number(port);
    }
    sshArgs << target;

    const RemoteClientChoice choice = loadClientPreferences().ssh;
    if (choice.clientId == QLatin1String("custom")) {
        const QString exe = resolveCustomExecutable(choice.customPath);
        if (exe.isEmpty())
            return false;
        const QStringList customArgs = buildCustomArguments(RemoteProtocol::Ssh, exe, choice.customArgs, ip, port, user);
        const QString base = QFileInfo(exe).fileName().toLower();
        if (base == QLatin1String("ssh") || base == QLatin1String("ssh.exe"))
            return runInTerminal(QStringLiteral("SSH - ") + target, exe, customArgs);
#ifdef Q_OS_WIN
        return QProcess::startDetached(exe, customArgs);
#else
        return startHostProcessDetached(exe, customArgs);
#endif
    }

#ifdef Q_OS_WIN
    if (choice.clientId == QLatin1String("openssh")) {
        const QString sshExe = findWindowsOpenSshExecutable();
        return !sshExe.isEmpty() && runInTerminal(QStringLiteral("SSH - ") + target, sshExe, sshArgs);
    }
    if (choice.clientId == QLatin1String("wt-ssh")) {
        const QString sshExe = findWindowsOpenSshExecutable();
        const QString wtExe = findWindowsProgram({QStringLiteral("wt.exe")},
                                                 {QStringLiteral("Microsoft\\WindowsApps\\wt.exe")});
        if (sshExe.isEmpty() || wtExe.isEmpty())
            return false;
        QStringList wtArgs = {QStringLiteral("new-tab"), QStringLiteral("--title"), QStringLiteral("SSH - ") + target, QStringLiteral("--"), sshExe};
        wtArgs.append(sshArgs);
        return QProcess::startDetached(wtExe, wtArgs);
    }
    if (choice.clientId == QLatin1String("putty")) {
        const QString puttyExe = findWindowsProgram({QStringLiteral("putty.exe")}, {QStringLiteral("PuTTY\\putty.exe")});
        return !puttyExe.isEmpty()
            && QProcess::startDetached(puttyExe, {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target});
    }
    if (choice.clientId == QLatin1String("kitty")) {
        const QString kittyExe = findWindowsProgram({QStringLiteral("kitty.exe")}, {QStringLiteral("KiTTY\\kitty.exe")});
        return !kittyExe.isEmpty()
            && QProcess::startDetached(kittyExe, {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target});
    }

    // 1. Check if the user has registered an ssh:// URI handler (e.g. PuTTY, KiTTY, MobaXterm, Tabby)
    const QString assocSsh = queryWindowsAssocExecutable(QStringLiteral("ssh"));
    if (!assocSsh.isEmpty()) {
        const QString fileName = QFileInfo(assocSsh).fileName().toLower();
        if (fileName.contains(QLatin1String("putty")) || fileName.contains(QLatin1String("kitty"))) {
            return QProcess::startDetached(assocSsh, {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target});
        }
        if (fileName != QLatin1String("ssh.exe") && !isNonTerminalSshHandler(fileName)) {
            const QString sshUri = (port == 22)
                ? QStringLiteral("ssh://%1").arg(target)
                : QStringLiteral("ssh://%1:%2").arg(target).arg(port);
            if (QProcess::startDetached(assocSsh, {sshUri}))
                return true;
        }
    }

    // 2. Use built-in Windows OpenSSH (ssh.exe) inside the OS default terminal if available
    const QString sshExe = findWindowsOpenSshExecutable();
    if (!sshExe.isEmpty()) {
        if (runInTerminal(QStringLiteral("SSH - ") + target, sshExe, sshArgs))
            return true;
    }

    // 3. Auto-detect installed PuTTY / KiTTY in PATH, App Paths, or Program Files
    const QString puttyExe = findWindowsProgram(
        {QStringLiteral("putty.exe"), QStringLiteral("kitty.exe")},
        {
            QStringLiteral("PuTTY\\putty.exe"),
            QStringLiteral("KiTTY\\kitty.exe")
        });
    if (!puttyExe.isEmpty()) {
        return QProcess::startDetached(puttyExe, {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target});
    }

    return false;
#else
    const QString sshUri = (port == 22)
        ? QStringLiteral("ssh://%1").arg(target)
        : QStringLiteral("ssh://%1:%2").arg(target).arg(port);

    if (choice.clientId == QLatin1String("openssh")) {
        return !findHostExecutable(QStringLiteral("ssh")).isEmpty()
            && runInTerminal(QStringLiteral("SSH - ") + target, QStringLiteral("ssh"), sshArgs);
    }
    if (choice.clientId == QLatin1String("putty")) {
        return tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target});
    }
    if (choice.clientId == QLatin1String("remmina")) {
        return tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), sshUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), sshUri});
    }

    const QString defaultHandler = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/ssh"));
    const QString defaultLower = defaultHandler.toLower();

    if (defaultLower.contains(QLatin1String("remmina"))) {
        if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), sshUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), sshUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("putty"))) {
        if (tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target}))
            return true;
    }
    if (!defaultHandler.isEmpty() && !defaultLower.contains(QLatin1String("openipscanner"))) {
        if (tryLaunchDesktopHandler(RemoteProtocol::Ssh, defaultHandler, ip, port, sshUri, user))
            return true;
    }

    // Run OpenSSH inside the user's configured default desktop terminal
    if (!findHostExecutable(QStringLiteral("ssh")).isEmpty()) {
        if (runInTerminal(QStringLiteral("SSH - ") + target, QStringLiteral("ssh"), sshArgs))
            return true;
    }

    // Fallback to GUI SSH clients if ssh CLI is not installed
    if (tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-ssh"), QStringLiteral("-P"), QString::number(port), target}))
        return true;
    if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), sshUri}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), sshUri}))
        return true;

    return false;
#endif
}

bool Launcher::launchTelnet(quint32 ip, quint16 port)
{
    const QString ipStr = ipToString(ip);
    const QString portStr = QString::number(port);
    const QStringList args = {ipStr, portStr};

    const RemoteClientChoice choice = loadClientPreferences().telnet;
    if (choice.clientId == QLatin1String("custom")) {
        const QString exe = resolveCustomExecutable(choice.customPath);
        if (exe.isEmpty())
            return false;
        const QStringList customArgs = buildCustomArguments(RemoteProtocol::Telnet, exe, choice.customArgs, ip, port);
        const QString base = QFileInfo(exe).fileName().toLower();
        if (base == QLatin1String("telnet") || base == QLatin1String("telnet.exe") || base == QLatin1String("telnet-ssl"))
            return runInTerminal(QStringLiteral("Telnet - ") + ipStr, exe, customArgs);
#ifdef Q_OS_WIN
        return QProcess::startDetached(exe, customArgs);
#else
        return startHostProcessDetached(exe, customArgs);
#endif
    }

#ifdef Q_OS_WIN
    if (choice.clientId == QLatin1String("telnet-terminal")) {
        const QString exe = findWindowsTelnetExecutable();
        return !exe.isEmpty() && runInTerminal(QStringLiteral("Telnet - ") + ipStr, exe, args);
    }
    if (choice.clientId == QLatin1String("wt-telnet")) {
        const QString exe = findWindowsTelnetExecutable();
        const QString wtExe = findWindowsProgram({QStringLiteral("wt.exe")},
                                                 {QStringLiteral("Microsoft\\WindowsApps\\wt.exe")});
        if (exe.isEmpty() || wtExe.isEmpty())
            return false;
        return QProcess::startDetached(wtExe,
                                       {QStringLiteral("new-tab"), QStringLiteral("--title"),
                                        QStringLiteral("Telnet - ") + ipStr, QStringLiteral("--"), exe, ipStr, portStr});
    }
    if (choice.clientId == QLatin1String("putty")) {
        const QString exe = findWindowsProgram({QStringLiteral("putty.exe")}, {QStringLiteral("PuTTY\\putty.exe")});
        return !exe.isEmpty()
            && QProcess::startDetached(exe, {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr});
    }
    if (choice.clientId == QLatin1String("kitty")) {
        const QString exe = findWindowsProgram({QStringLiteral("kitty.exe")}, {QStringLiteral("KiTTY\\kitty.exe")});
        return !exe.isEmpty()
            && QProcess::startDetached(exe, {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr});
    }
    if (choice.clientId == QLatin1String("teraterm")) {
        const QString exe = findWindowsProgram({QStringLiteral("ttermpro.exe")},
                                               {QStringLiteral("teraterm\\ttermpro.exe"),
                                                QStringLiteral("teraterm5\\ttermpro.exe")});
        return !exe.isEmpty()
            && QProcess::startDetached(exe, {ipStr, QStringLiteral("/P=") + portStr, QStringLiteral("/T=1")});
    }
    if (choice.clientId == QLatin1String("mobaxterm")) {
        const QString exe = findWindowsProgram({QStringLiteral("MobaXterm.exe")},
                                               {QStringLiteral("Mobatek\\MobaXterm\\MobaXterm.exe")});
        return !exe.isEmpty()
            && QProcess::startDetached(exe, {QStringLiteral("-newtab"), QStringLiteral("telnet -r %1 %2").arg(ipStr, portStr)});
    }
    if (choice.clientId == QLatin1String("securecrt")) {
        const QString exe = findWindowsProgram({QStringLiteral("SecureCRT.exe")},
                                               {QStringLiteral("VanDyke Software\\SecureCRT\\SecureCRT.exe"),
                                                QStringLiteral("VanDyke Software\\Clients\\SecureCRT.exe")});
        return !exe.isEmpty()
            && QProcess::startDetached(exe, {QStringLiteral("/T"), QStringLiteral("/TELNET"), ipStr, portStr});
    }

    // Auto-detect: honour OS telnet:// handler first
    const QString assocTelnet = queryWindowsAssocExecutable(QStringLiteral("telnet"));
    if (!assocTelnet.isEmpty()) {
        const QString fileName = QFileInfo(assocTelnet).fileName().toLower();
        if (fileName.contains(QLatin1String("putty")) || fileName.contains(QLatin1String("kitty")))
            return QProcess::startDetached(assocTelnet, {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr});
        if (fileName.contains(QLatin1String("ttermpro")))
            return QProcess::startDetached(assocTelnet, {ipStr, QStringLiteral("/P=") + portStr, QStringLiteral("/T=1")});
        if (fileName.contains(QLatin1String("mobaxterm")))
            return QProcess::startDetached(assocTelnet, {QStringLiteral("-newtab"), QStringLiteral("telnet -r %1 %2").arg(ipStr, portStr)});
        if (fileName.contains(QLatin1String("securecrt")))
            return QProcess::startDetached(assocTelnet, {QStringLiteral("/T"), QStringLiteral("/TELNET"), ipStr, portStr});
        if (fileName != QLatin1String("telnet.exe")) {
            const QString telnetUri = (port == 23)
                ? QStringLiteral("telnet://%1").arg(ipStr)
                : QStringLiteral("telnet://%1:%2").arg(ipStr, portStr);
            if (QProcess::startDetached(assocTelnet, {telnetUri}))
                return true;
        }
    }

    const QString telnetExe = findWindowsTelnetExecutable();
    if (!telnetExe.isEmpty() && runInTerminal(QStringLiteral("Telnet - ") + ipStr, telnetExe, args))
        return true;

    const QString fallbackExe = findWindowsProgram(
        {QStringLiteral("putty.exe"), QStringLiteral("kitty.exe"), QStringLiteral("ttermpro.exe"),
         QStringLiteral("MobaXterm.exe"), QStringLiteral("SecureCRT.exe")},
        {QStringLiteral("PuTTY\\putty.exe"), QStringLiteral("KiTTY\\kitty.exe"),
         QStringLiteral("teraterm\\ttermpro.exe"), QStringLiteral("teraterm5\\ttermpro.exe"),
         QStringLiteral("Mobatek\\MobaXterm\\MobaXterm.exe"),
         QStringLiteral("VanDyke Software\\SecureCRT\\SecureCRT.exe"),
         QStringLiteral("VanDyke Software\\Clients\\SecureCRT.exe")});
    if (!fallbackExe.isEmpty()) {
        return QProcess::startDetached(
            fallbackExe,
            buildCustomArguments(RemoteProtocol::Telnet, fallbackExe, QString(), ip, port));
    }
    return false;
#else
    auto runTelnetInSpecificTerminal = [&](const QStringList &termNames) -> bool {
        const QString telnetBin = findLinuxTelnetExecutable();
        const QString termBin = findFirstLinuxBinary(termNames);
        if (telnetBin.isEmpty() || termBin.isEmpty())
            return false;
        const QStringList fullArgs = {
            QStringLiteral("sh"), QStringLiteral("-c"),
            QStringLiteral("\"$0\" \"$@\"; printf '\\n[Press Enter to close]'; read _"),
            telnetBin, ipStr, portStr
        };
        return startTerminal({termBin}, fullArgs);
    };

    if (choice.clientId == QLatin1String("telnet-terminal")) {
        const QString telnetBin = findLinuxTelnetExecutable();
        return !telnetBin.isEmpty() && runInTerminal(QStringLiteral("Telnet - ") + ipStr, telnetBin, args);
    }
    if (choice.clientId == QLatin1String("konsole-telnet"))
        return runTelnetInSpecificTerminal({QStringLiteral("konsole")});
    if (choice.clientId == QLatin1String("gnome-terminal-telnet"))
        return runTelnetInSpecificTerminal({QStringLiteral("gnome-terminal"), QStringLiteral("kgx"), QStringLiteral("ptyxis")});
    if (choice.clientId == QLatin1String("xterm-telnet"))
        return runTelnetInSpecificTerminal({QStringLiteral("xterm")});
    if (choice.clientId == QLatin1String("putty")) {
        return tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr});
    }

    const QString defaultHandler = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/telnet"));
    const QString defaultLower = defaultHandler.toLower();
    const QString telnetUri = (port == 23)
        ? QStringLiteral("telnet://%1").arg(ipStr)
        : QStringLiteral("telnet://%1:%2").arg(ipStr, portStr);

    if (defaultLower.contains(QLatin1String("putty"))) {
        if (tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr}))
            return true;
    } else if (defaultLower.contains(QLatin1String("remmina"))) {
        if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), telnetUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), telnetUri}))
            return true;
    }
    if (!defaultHandler.isEmpty() && !defaultLower.contains(QLatin1String("openipscanner"))) {
        if (tryLaunchDesktopHandler(RemoteProtocol::Telnet, defaultHandler, ip, port, telnetUri))
            return true;
    }

    const QString telnetBin = findLinuxTelnetExecutable();
    if (!telnetBin.isEmpty() && runInTerminal(QStringLiteral("Telnet - ") + ipStr, telnetBin, args))
        return true;

    return tryStartInstalled(QStringLiteral("putty"), {QStringLiteral("-telnet"), QStringLiteral("-P"), portStr, ipStr});
#endif
}

bool Launcher::launchVnc(quint32 ip, quint16 port)
{
    const QString ipHost = ipToString(ip);
    const QString ipColonPort = (port == 5900)
        ? ipHost
        : QStringLiteral("%1:%2").arg(ipHost).arg(port);
    // Standard VNC viewers (RealVNC, TightVNC, TigerVNC, UltraVNC) use "::port" for raw TCP ports
    const QString ipDoubleColonPort = (port == 5900)
        ? ipHost
        : QStringLiteral("%1::%2").arg(ipHost).arg(port);

    const RemoteClientChoice choice = loadClientPreferences().vnc;
    if (choice.clientId == QLatin1String("custom")) {
        const QString exe = resolveCustomExecutable(choice.customPath);
        if (exe.isEmpty())
            return false;
        const QStringList customArgs = buildCustomArguments(RemoteProtocol::Vnc, exe, choice.customArgs, ip, port);
#ifdef Q_OS_WIN
        return QProcess::startDetached(exe, customArgs);
#else
        return startHostProcessDetached(exe, customArgs);
#endif
    }

#ifdef Q_OS_WIN
    auto launchWinVncIfFound = [&ipDoubleColonPort](const QString &exe) -> bool {
        return !exe.isEmpty() && QProcess::startDetached(exe, {ipDoubleColonPort});
    };
    if (choice.clientId == QLatin1String("realvnc")) {
        return launchWinVncIfFound(findWindowsVncVendor({QStringLiteral("RealVNC\\VNC Viewer\\vncviewer.exe")},
                                                        {QStringLiteral("realvnc")}));
    }
    if (choice.clientId == QLatin1String("tightvnc")) {
        return launchWinVncIfFound(findWindowsProgram({QStringLiteral("tvnviewer.exe")},
                                                      {QStringLiteral("TightVNC\\tvnviewer.exe")}));
    }
    if (choice.clientId == QLatin1String("tigervnc")) {
        return launchWinVncIfFound(findWindowsVncVendor({QStringLiteral("TigerVNC\\vncviewer.exe")},
                                                        {QStringLiteral("tigervnc")}));
    }
    if (choice.clientId == QLatin1String("ultravnc")) {
        return launchWinVncIfFound(findWindowsVncVendor({QStringLiteral("uvnc bvba\\UltraVNC\\vncviewer.exe"),
                                                         QStringLiteral("UltraVNC\\vncviewer.exe")},
                                                        {QStringLiteral("ultravnc"), QStringLiteral("uvnc")}));
    }
    if (choice.clientId == QLatin1String("turbovnc")) {
        return launchWinVncIfFound(findWindowsVncVendor({QStringLiteral("TurboVNC\\vncviewer.exe")},
                                                        {QStringLiteral("turbovnc")}));
    }

    // 1. Check Windows protocol/file association for vnc:// or .vnc
    QString vncExe = queryWindowsAssocExecutable(QStringLiteral("vnc"));
    if (vncExe.isEmpty())
        vncExe = queryWindowsAssocExecutable(QStringLiteral(".vnc"));

    // 2. Search PATH, App Paths, and standard Program Files folders for common VNC viewers
    if (vncExe.isEmpty()) {
        vncExe = findWindowsProgram(
            {
                QStringLiteral("vncviewer.exe"),
                QStringLiteral("tvnviewer.exe")
            },
            {
                QStringLiteral("RealVNC\\VNC Viewer\\vncviewer.exe"),
                QStringLiteral("TightVNC\\tvnviewer.exe"),
                QStringLiteral("TigerVNC\\vncviewer.exe"),
                QStringLiteral("uvnc bvba\\UltraVNC\\vncviewer.exe"),
                QStringLiteral("UltraVNC\\vncviewer.exe"),
                QStringLiteral("TurboVNC\\vncviewer.exe")
            });
    }

    if (!vncExe.isEmpty())
        return QProcess::startDetached(vncExe, {ipDoubleColonPort});

    return false;
#else
    const QString vncUri = QStringLiteral("vnc://") + ipColonPort;

    if (choice.clientId == QLatin1String("tigervnc")) {
        return tryStartInstalled(QStringLiteral("xtigervncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("tigervncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("vncviewer"), {ipDoubleColonPort})
            || tryStartFlatpak(QStringLiteral("org.tigervnc.vncviewer"), {ipDoubleColonPort});
    }
    if (choice.clientId == QLatin1String("tightvnc")) {
        return tryStartInstalled(QStringLiteral("xtightvncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("tightvncviewer"), {ipDoubleColonPort});
    }
    if (choice.clientId == QLatin1String("realvnc")) {
        const QString bin = findFirstLinuxBinary({QStringLiteral("realvnc-vncviewer"), QStringLiteral("vncviewer")});
        if (!bin.isEmpty() && bin.toLower().contains(QLatin1String("realvnc")))
            return startHostProcessDetached(bin, {ipDoubleColonPort});
        return tryStartFlatpak(QStringLiteral("com.realvnc.VNCViewer"), {ipDoubleColonPort});
    }
    if (choice.clientId == QLatin1String("remmina")) {
        return tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), vncUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), vncUri});
    }
    if (choice.clientId == QLatin1String("krdc")) {
        return tryStartInstalled(QStringLiteral("krdc"), {vncUri})
            || tryStartFlatpak(QStringLiteral("org.kde.krdc"), {vncUri});
    }
    if (choice.clientId == QLatin1String("gnome-connections")) {
        return tryStartInstalled(QStringLiteral("gnome-connections"), {vncUri})
            || tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {vncUri});
    }
    if (choice.clientId == QLatin1String("gvncviewer")) {
        return tryStartInstalled(QStringLiteral("gvncviewer"), {ipColonPort});
    }
    if (choice.clientId == QLatin1String("vinagre")) {
        return tryStartInstalled(QStringLiteral("vinagre"), {vncUri});
    }

    QString defaultHandler = xdgDefaultDesktopId(QStringLiteral("x-scheme-handler/vnc"));
    if (defaultHandler.isEmpty())
        defaultHandler = xdgDefaultDesktopId(QStringLiteral("application/x-vnc"));
    const QString defaultLower = defaultHandler.toLower();
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toUpper();

    // 1. Honour explicit XDG default handler or desktop-environment native client first
    if (defaultLower.contains(QLatin1String("krdc"))
        || (defaultHandler.isEmpty() && desktop.contains(QLatin1String("KDE")))) {
        if (tryStartInstalled(QStringLiteral("krdc"), {vncUri})
            || tryStartFlatpak(QStringLiteral("org.kde.krdc"), {vncUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("connections"))
               || (defaultHandler.isEmpty() && desktop.contains(QLatin1String("GNOME")))) {
        if (tryStartInstalled(QStringLiteral("gnome-connections"), {vncUri})
            || tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {vncUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("remmina"))) {
        if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), vncUri})
            || tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), vncUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("tigervnc"))) {
        if (tryStartInstalled(QStringLiteral("xtigervncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("tigervncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("vncviewer"), {ipDoubleColonPort})
            || tryStartFlatpak(QStringLiteral("org.tigervnc.vncviewer"), {ipDoubleColonPort}))
            return true;
    } else if (defaultLower.contains(QLatin1String("realvnc"))) {
        if (tryStartInstalled(QStringLiteral("realvnc-vncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("vncviewer"), {ipDoubleColonPort})
            || tryStartFlatpak(QStringLiteral("com.realvnc.VNCViewer"), {ipDoubleColonPort}))
            return true;
    } else if (defaultLower.contains(QLatin1String("tightvnc"))) {
        if (tryStartInstalled(QStringLiteral("xtightvncviewer"), {ipDoubleColonPort})
            || tryStartInstalled(QStringLiteral("tightvncviewer"), {ipDoubleColonPort}))
            return true;
    } else if (defaultLower.contains(QLatin1String("vinagre"))) {
        if (tryStartInstalled(QStringLiteral("vinagre"), {vncUri}))
            return true;
    } else if (defaultLower.contains(QLatin1String("gvncviewer"))) {
        if (tryStartInstalled(QStringLiteral("gvncviewer"), {ipColonPort}))
            return true;
    }
    if (!defaultHandler.isEmpty() && !defaultLower.contains(QLatin1String("openipscanner"))) {
        if (tryLaunchDesktopHandler(RemoteProtocol::Vnc, defaultHandler, ip, port, vncUri))
            return true;
    }

    // 2. Probe all known Linux VNC clients in order
    if (tryStartInstalled(QStringLiteral("vncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("xtigervncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("tigervncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("realvnc-vncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("xtightvncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("tightvncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("remmina"), {QStringLiteral("-c"), vncUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("krdc"), {vncUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("gnome-connections"), {vncUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("gvncviewer"), {ipColonPort}))
        return true;
    if (tryStartInstalled(QStringLiteral("vinagre"), {vncUri}))
        return true;
    if (tryStartInstalled(QStringLiteral("ssvncviewer"), {ipDoubleColonPort}))
        return true;

    // 3. Flatpak fallbacks
    if (tryStartFlatpak(QStringLiteral("org.tigervnc.vncviewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartFlatpak(QStringLiteral("com.realvnc.VNCViewer"), {ipDoubleColonPort}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.remmina.Remmina"), {QStringLiteral("-c"), vncUri}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.kde.krdc"), {vncUri}))
        return true;
    if (tryStartFlatpak(QStringLiteral("org.gnome.Connections"), {vncUri}))
        return true;

    return false;
#endif
}

bool Launcher::launchPingTerminal(quint32 ip)
{
    const QString ipStr = ipToString(ip);
#ifdef Q_OS_WIN
    return runInTerminal(QStringLiteral("Ping - ") + ipStr,
                         windowsSystemExecutable(QStringLiteral("ping.exe")),
                         {ipStr, QStringLiteral("-t")});
#else
    return runInTerminal(QStringLiteral("Ping - ") + ipStr, QStringLiteral("ping"), {ipStr});
#endif
}

static QString sanitizeScriptDisplayLabel(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar &ch : text) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('.') || ch == QLatin1Char('_') ||
            ch == QLatin1Char('-') || ch == QLatin1Char(' ') || ch == QLatin1Char(':') ||
            ch == QLatin1Char('+')) {
            out.append(ch);
        }
    }
    return out.trimmed();
}

bool Launcher::launchPingLogTerminal(quint32 ip, const QString &hostName)
{
    const QString ipStr = ipToString(ip);
    if (ipStr.isEmpty() || ipStr == QLatin1String("0.0.0.0"))
        return false;

    const QString startStamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
    const QString safeHost = sanitizeScriptDisplayLabel(hostName);
    const QString displayTarget = (!safeHost.isEmpty() && safeHost != ipStr)
        ? QStringLiteral("%1 (%2)").arg(ipStr, safeHost)
        : ipStr;
    const QString fileName = QStringLiteral("%1_%2.txt").arg(ipStr, startStamp);

    const QString strTitle = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Ping monitoring running..."));
    const QString strRuntime = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Runtime:")).leftJustified(12, QLatin1Char(' '));
    const QString strTarget = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Target IP:")).leftJustified(12, QLatin1Char(' '));
    const QString strLogDir = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Log Folder:")).leftJustified(12, QLatin1Char(' '));
    const QString strLogFile = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Log File:")).leftJustified(12, QLatin1Char(' '));
    const QString strStopHint = sanitizeScriptDisplayLabel(QCoreApplication::translate("Launcher", "Press Ctrl+C to stop."));

    auto ensureUnifiedSubdir = [](const QString &baseDir, const QString &sub) -> QString {
        QString dir = baseDir + QLatin1Char('/') + sub;
        if (!QDir().mkpath(dir)) {
            static QTemporaryDir s_fallbackTempDir;
            const QString fallbackBase = s_fallbackTempDir.isValid()
                ? s_fallbackTempDir.path()
                : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            dir = fallbackBase + QLatin1Char('/') + sub;
            QDir().mkpath(dir);
        }
        QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        return dir;
    };

    QString baseDataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!baseDataDir.isEmpty()) {
        baseDataDir += QStringLiteral("/OpenIPScanner");
    } else {
        baseDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (baseDataDir.isEmpty()) {
            static QTemporaryDir s_fallbackBaseTempDir;
            baseDataDir = s_fallbackBaseTempDir.isValid() ? s_fallbackBaseTempDir.path() : QDir::tempPath();
        }
    }

    const QString logDir = ensureUnifiedSubdir(baseDataDir, QStringLiteral("PingLogs"));
    const QString scriptDir = ensureUnifiedSubdir(baseDataDir, QStringLiteral("scripts"));

    // Prune stale pinglog helper scripts older than 24 hours
    const QDateTime staleCutoff = QDateTime::currentDateTimeUtc().addSecs(-24 * 3600);
    const QFileInfoList staleScripts = QDir(scriptDir).entryInfoList(
        {QStringLiteral("openipscanner_pinglog_*.bat"), QStringLiteral("openipscanner_pinglog_*.sh")},
        QDir::Files);
    for (const QFileInfo &fi : staleScripts) {
        if (fi.lastModified().toUTC() < staleCutoff)
            QFile::remove(fi.absoluteFilePath());
    }

#ifdef Q_OS_WIN
    const QString nativeLogDir = QDir::toNativeSeparators(QDir::cleanPath(logDir));
    const QString nativeLogFile = QDir::toNativeSeparators(QDir(nativeLogDir).filePath(fileName));

    auto escapeBatPercent = [](QString v) {
        v.remove(QLatin1Char('"'));
        v.remove(QLatin1Char('\r'));
        v.remove(QLatin1Char('\n'));
        return v.replace(QLatin1Char('%'), QStringLiteral("%%"));
    };

    QTemporaryFile scriptFile(QDir(scriptDir).filePath(
        QStringLiteral("openipscanner_pinglog_%1_%2_XXXXXX.bat").arg(ipStr, startStamp)));
    scriptFile.setAutoRemove(false);
    if (!scriptFile.open())
        return false;
    const QString scriptPath = QDir::toNativeSeparators(scriptFile.fileName());

    const QString headerLines = QStringLiteral(
        "echo ==================================================\r\n"
        "echo %1\r\n"
        "echo %2 !run_h!:!run_m!:!run_s!\r\n"
        "echo %3 !target_display!\r\n"
        "echo %4 !log_dir!\r\n"
        "echo %5 !logfile!\r\n"
        "echo ==================================================\r\n"
        "echo %6\r\n"
    ).arg(strTitle, strRuntime, strTarget, strLogDir, strLogFile, strStopHint);

    const QString bat = QStringLiteral(
        "@echo off\r\n"
        "chcp 65001 >nul\r\n"
        "setlocal DISABLEDELAYEDEXPANSION\r\n"
        "set \"target_ip=%1\"\r\n"
        "set \"target_display=%2\"\r\n"
        "set \"log_dir=%3\"\r\n"
        "set \"logfile=%4\"\r\n"
        "setlocal ENABLEDELAYEDEXPANSION\r\n"
        "if not exist \"!log_dir!\" mkdir \"!log_dir!\"\r\n"
        "for /f \"tokens=1-3 delims=:.,\" %%a in (\"%time: =0%\") do (\r\n"
        "    set /a \"start_total_sec=(1%%a-100)*3600 + (1%%b-100)*60 + (1%%c-100)\"\r\n"
        ")\r\n"
        ":loop\r\n"
        "for /f \"tokens=1-3 delims=:.,\" %%a in (\"%time: =0%\") do (\r\n"
        "    set /a \"curr_total_sec=(1%%a-100)*3600 + (1%%b-100)*60 + (1%%c-100)\"\r\n"
        ")\r\n"
        "set /a \"elapsed_sec=curr_total_sec - start_total_sec\"\r\n"
        "if !elapsed_sec! lss 0 set /a \"elapsed_sec+=86400\"\r\n"
        "set /a \"run_h=elapsed_sec / 3600\"\r\n"
        "set /a \"run_m=(elapsed_sec %% 3600) / 60\"\r\n"
        "set /a \"run_s=elapsed_sec %% 60\"\r\n"
        "if !run_h! lss 10 set \"run_h=0!run_h!\"\r\n"
        "if !run_m! lss 10 set \"run_m=0!run_m!\"\r\n"
        "if !run_s! lss 10 set \"run_s=0!run_s!\"\r\n"
        "cls\r\n"
        "%5"
        "echo.\r\n"
        "for /f \"usebackq tokens=*\" %%P in (`%SystemRoot%\\System32\\ping.exe -n 1 !target_ip!`) do (\r\n"
        "    for /f \"tokens=1-3 delims=:.,\" %%a in (\"!time: =0!\") do set \"ts_time=%%a:%%b:%%c\"\r\n"
        "    set \"timestamp=!date! !ts_time!\"\r\n"
        "    echo [!timestamp!] %%P>> \"!logfile!\"\r\n"
        "    echo %%P\r\n"
        ")\r\n"
        "%SystemRoot%\\System32\\timeout.exe /t 1 >nul\r\n"
        "goto loop\r\n"
    ).arg(escapeBatPercent(ipStr),
          escapeBatPercent(displayTarget),
          escapeBatPercent(nativeLogDir),
          escapeBatPercent(nativeLogFile),
          headerLines);

    scriptFile.write(bat.toUtf8());
    scriptFile.close();
    QFile::setPermissions(scriptPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    wchar_t sysDir[MAX_PATH] = {0};
    if (!GetSystemDirectoryW(sysDir, MAX_PATH))
        return false;

    const std::wstring cmdExe = std::wstring(sysDir) + L"\\cmd.exe";
    const std::wstring cmdLineStr = L"\"" + cmdExe + L"\" /d /s /k \"\"" + scriptPath.toStdWString() + L"\"\"";
    std::wstring titleStr = (QStringLiteral("Ping Log - ") + ipStr).toStdWString();

    std::vector<wchar_t> mutableCmd(cmdLineStr.begin(), cmdLineStr.end());
    mutableCmd.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.lpTitle = titleStr.empty() ? nullptr : titleStr.data();

    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(cmdExe.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    const QString logFile = QDir(logDir).filePath(fileName);
    QTemporaryFile scriptFile(QDir(scriptDir).filePath(
        QStringLiteral("openipscanner_pinglog_%1_%2_XXXXXX.sh").arg(ipStr, startStamp)));
    scriptFile.setAutoRemove(false);
    if (!scriptFile.open())
        return false;
    const QString scriptPath = scriptFile.fileName();

    auto shQuote = [](QString v) {
        return v.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    };

    const QString shHeader = QStringLiteral(
        "    echo \"==================================================\"\n"
        "    echo \"%1\"\n"
        "    echo \"%2 ${run_h}:${run_m}:${run_s}\"\n"
        "    echo \"%3 ${target_display}\"\n"
        "    echo \"%4 ${log_dir}\"\n"
        "    echo \"%5 ${logfile}\"\n"
        "    echo \"==================================================\"\n"
        "    echo \"%6\"\n"
    ).arg(strTitle, strRuntime, strTarget, strLogDir, strLogFile, strStopHint);

    const QString sh = QStringLiteral(
        "#!/bin/sh\n"
        "target_ip='%1'\n"
        "target_display='%2'\n"
        "log_dir='%3'\n"
        "logfile='%4'\n"
        "mkdir -p \"$log_dir\"\n"
        "start_ts=$(date +%s)\n"
        "while true; do\n"
        "    now_ts=$(date +%s)\n"
        "    elapsed=$((now_ts - start_ts))\n"
        "    run_h=$(printf '%02d' $((elapsed / 3600)))\n"
        "    run_m=$(printf '%02d' $(((elapsed % 3600) / 60)))\n"
        "    run_s=$(printf '%02d' $((elapsed % 60)))\n"
        "    clear\n"
        "%5"
        "    echo \"\"\n"
        "    ts=$(date +\"%Y-%m-%d %H:%M:%S\")\n"
        "    ping -c 1 -W 1 \"$target_ip\" 2>&1 | while IFS= read -r line; do\n"
        "        if [ -n \"$line\" ]; then\n"
        "            echo \"[$ts] $line\" >> \"$logfile\"\n"
        "            echo \"$line\"\n"
        "        fi\n"
        "    done\n"
        "    sleep 1\n"
        "done\n"
    ).arg(shQuote(ipStr), shQuote(displayTarget), shQuote(logDir), shQuote(logFile), shHeader);

    scriptFile.write(sh.toUtf8());
    scriptFile.close();
    QFile::setPermissions(scriptPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    const QStringList cmd = {QStringLiteral("sh"), scriptPath};
    return launchCommandInLinuxTerminal(cmd);
#endif
}

bool Launcher::launchTracerouteTerminal(quint32 ip)
{
    const QString ipStr = ipToString(ip);
#ifdef Q_OS_WIN
    return runInTerminal(QStringLiteral("Traceroute - ") + ipStr,
                         windowsSystemExecutable(QStringLiteral("tracert.exe")),
                         {ipStr});
#else
    return runInTerminal(QStringLiteral("Traceroute - ") + ipStr, QStringLiteral("traceroute"), {ipStr});
#endif
}
