// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppIcons.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>

static QPixmap makeCanvas(int sz = 32)
{
    QPixmap px(sz, sz);
    px.fill(Qt::transparent);
    return px;
}

static QIcon makeBadgeDocIcon(const QColor &badgeColor, const QString &label)
{
    QIcon icon;
    for (int sz : {16, 24, 32}) {
        QPixmap px = makeCanvas(sz);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = sz;

        // Document sheet
        p.setPen(QPen(QColor(90, 102, 118), s * 0.06));
        p.setBrush(QColor(246, 248, 252));
        p.drawRoundedRect(QRectF(s * 0.16, s * 0.10, s * 0.68, s * 0.80), s * 0.07, s * 0.07);

        // Colored banner at bottom
        p.setPen(Qt::NoPen);
        p.setBrush(badgeColor);
        p.drawRoundedRect(QRectF(s * 0.10, s * 0.46, s * 0.80, s * 0.34), s * 0.06, s * 0.06);

        QFont f;
        f.setPixelSize(qMax(6, int(s * 0.24)));
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRectF(s * 0.10, s * 0.46, s * 0.80, s * 0.34), Qt::AlignCenter, label);

        icon.addPixmap(px);
    }
    return icon;
}

QIcon AppIcons::appIcon()
{
    static const QIcon cached = []() {
        QIcon icon;
        const QImage img(QStringLiteral(":/icons/openipscanner.png"));
        if (!img.isNull()) {
            for (int sz : {16, 24, 32, 48, 64, 128, 256}) {
                if (img.width() == sz && img.height() == sz) {
                    icon.addPixmap(QPixmap::fromImage(img));
                } else {
                    icon.addPixmap(QPixmap::fromImage(
                        img.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
                }
            }
            return icon;
        }

        // Fallback only if embedded resource failed to load
        for (int sz : {16, 24, 32, 48, 64, 128}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);

            const qreal s = sz;
            p.setBrush(QColor(18, 28, 48));
            p.setPen(QPen(QColor(0, 160, 230), s * 0.06));
            p.drawEllipse(QRectF(s * 0.08, s * 0.08, s * 0.84, s * 0.84));

            p.setPen(QPen(QColor(0, 160, 230, 100), s * 0.04));
            p.drawEllipse(QRectF(s * 0.28, s * 0.28, s * 0.44, s * 0.44));

            p.setBrush(QColor(0, 220, 160, 130));
            p.setPen(Qt::NoPen);
            p.drawPie(QRectF(s * 0.1, s * 0.1, s * 0.8, s * 0.8), 30 * 16, 75 * 16);

            p.setBrush(QColor(50, 255, 120));
            p.drawEllipse(QRectF(s * 0.65, s * 0.35, s * 0.12, s * 0.12));
            p.setBrush(QColor(0, 200, 255));
            p.drawEllipse(QRectF(s * 0.30, s * 0.60, s * 0.10, s * 0.10));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

namespace {

QString normalizeDirPath(const QString &path)
{
    if (path.isEmpty())
        return QString();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (!canonical.isEmpty())
        return QDir::cleanPath(QDir::fromNativeSeparators(canonical));
    return QDir::cleanPath(QDir::fromNativeSeparators(path));
}

bool isInsideBundleDir(const QString &dirPath, const QString &bundleNorm)
{
    if (bundleNorm.isEmpty())
        return false;
    const QString norm = normalizeDirPath(dirPath);
    if (norm.isEmpty())
        return false;
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    return norm.compare(bundleNorm, cs) == 0
           || norm.startsWith(bundleNorm + QLatin1Char('/'), cs);
}

QString escapeDesktopExecArg(const QString &arg)
{
    QString out;
    out.reserve(arg.size() + 8);
    for (QChar ch : arg) {
        if (ch == QLatin1Char('%')) {
            out.append(QStringLiteral("%%"));
        } else if (ch == QLatin1Char('\\') || ch == QLatin1Char('"')
                   || ch == QLatin1Char('`') || ch == QLatin1Char('$')) {
            out.append(QLatin1Char('\\'));
            out.append(ch);
        } else {
            out.append(ch);
        }
    }
    return QLatin1Char('"') + out + QLatin1Char('"');
}

bool copyResourceIfMissing(const QString &resPath, const QString &destPath)
{
    const QFileInfo destInfo(destPath);
    if (destInfo.exists() && destInfo.size() > 0)
        return true;

    if (!QDir().mkpath(destInfo.absolutePath()))
        return false;

    QFile src(resPath);
    if (!src.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = src.readAll();
    if (data.isEmpty())
        return false;

    QFile dst(destPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const qint64 written = dst.write(data);
    dst.close();
    return written == data.size() && dst.error() == QFileDevice::NoError;
}

} // namespace

QString AppIcons::ensureLinuxDesktopIconIntegration()
{
    LinuxDesktopIconConfig cfg;
    cfg.isFlatpak = QFileInfo::exists(QStringLiteral("/.flatpak-info"));
    cfg.userDataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    cfg.bundleDir = qEnvironmentVariable("OIS_BUNDLE_DIR");

    const QString xdgDataDirsRaw = (qEnvironmentVariable("OIS_ENV_SAVED") == QStringLiteral("1"))
                                       ? qEnvironmentVariable("OIS_ORIG_XDG_DATA_DIRS")
                                       : qEnvironmentVariable("XDG_DATA_DIRS");
    cfg.hostDataDirs = xdgDataDirsRaw.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    cfg.hostDataDirs.append(QStringLiteral("/usr/local/share"));
    cfg.hostDataDirs.append(QStringLiteral("/usr/share"));
    cfg.hostDataDirs.append(QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share"));
    cfg.hostDataDirs.append(QStringLiteral("/var/lib/flatpak/exports/share"));

    const QString appImagePath = qEnvironmentVariable("APPIMAGE");
    cfg.executablePath = !appImagePath.isEmpty() ? appImagePath : QCoreApplication::applicationFilePath();

    return ensureLinuxDesktopIconIntegration(cfg);
}

QString AppIcons::ensureLinuxDesktopIconIntegration(const LinuxDesktopIconConfig &config)
{
    const QString kCanonicalAppId = QStringLiteral("org.openipscanner.OpenIPScanner");
    const QString kFallbackAppId = QStringLiteral("org.openipscanner.OpenIPScanner.appimage");
    const QByteArray kMarkerHeader = "# Generated by OpenIPScanner for Wayland icon resolution";

    if (config.isFlatpak || config.userDataDir.isEmpty())
        return kCanonicalAppId;

    const QString userDataClean = QDir::cleanPath(QDir::fromNativeSeparators(config.userDataDir));
    const QString bundleNorm = normalizeDirPath(config.bundleDir);
    const QString helperDesktopPath = userDataClean + QStringLiteral("/applications/")
                                      + kFallbackAppId + QStringLiteral(".desktop");

    QStringList searchDirs;
    searchDirs.append(userDataClean);
    for (const QString &dir : config.hostDataDirs) {
        if (!dir.isEmpty())
            searchDirs.append(dir);
    }

    bool hostDesktopFound = false;
    for (const QString &dir : searchDirs) {
        if (isInsideBundleDir(dir, bundleNorm))
            continue;
        const QString candidate = QDir::cleanPath(QDir::fromNativeSeparators(dir))
                                  + QStringLiteral("/applications/")
                                  + kCanonicalAppId + QStringLiteral(".desktop");
        if (QFileInfo::exists(candidate)) {
            hostDesktopFound = true;
            break;
        }
    }

    if (hostDesktopFound) {
        QFile helperFile(helperDesktopPath);
        if (helperFile.exists() && helperFile.open(QIODevice::ReadOnly)) {
            const QByteArray existing = helperFile.readAll();
            helperFile.close();
            if (existing.startsWith(kMarkerHeader))
                QFile::remove(helperDesktopPath);
        }
        return kCanonicalAppId;
    }

    const QString pngPath = userDataClean
                            + QStringLiteral("/icons/hicolor/256x256/apps/org.openipscanner.OpenIPScanner.png");
    const QString svgPath = userDataClean
                            + QStringLiteral("/icons/hicolor/scalable/apps/org.openipscanner.OpenIPScanner.svg");

    if (!copyResourceIfMissing(QStringLiteral(":/icons/openipscanner.png"), pngPath))
        return kCanonicalAppId;
    copyResourceIfMissing(QStringLiteral(":/icons/openipscanner.svg"), svgPath);

    const QString execLine = config.executablePath.isEmpty()
                                 ? QStringLiteral("openipscanner")
                                 : (escapeDesktopExecArg(config.executablePath) + QStringLiteral(" %U"));

    const QString desktopContent = QString::fromLatin1(kMarkerHeader) + QStringLiteral("\n"
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=OpenIPScanner\n"
        "GenericName=IP and Network Scanner\n"
        "Comment=IP and network scanner\n"
        "Exec=%1\n"
        "Icon=%2\n"
        "Terminal=false\n"
        "Categories=Network;System;Security;\n"
        "StartupWMClass=openipscanner\n"
        "NoDisplay=true\n").arg(execLine, pngPath);
    const QByteArray desiredBytes = desktopContent.toUtf8();

    QFile existingFile(helperDesktopPath);
    if (existingFile.exists()) {
        if (!existingFile.open(QIODevice::ReadOnly))
            return kCanonicalAppId;
        const QByteArray existing = existingFile.readAll();
        existingFile.close();
        if (!existing.startsWith(kMarkerHeader))
            return kCanonicalAppId;
        if (existing == desiredBytes)
            return kFallbackAppId;
    }

    if (!QDir().mkpath(QFileInfo(helperDesktopPath).absolutePath()))
        return kCanonicalAppId;

    QFile outFile(helperDesktopPath);
    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return kCanonicalAppId;
    const qint64 written = outFile.write(desiredBytes);
    outFile.close();
    if (written != desiredBytes.size() || outFile.error() != QFileDevice::NoError)
        return kCanonicalAppId;

    return kFallbackAppId;
}

QIcon AppIcons::appWindowIcon()
{
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    if (QIcon::fallbackThemeName().isEmpty())
        QIcon::setFallbackThemeName(QStringLiteral("hicolor"));
    const QIcon themed = QIcon::fromTheme(QStringLiteral("org.openipscanner.OpenIPScanner"));
    if (!themed.isNull() && !themed.name().isEmpty())
        return themed;
#endif
    return appIcon();
}

QIcon AppIcons::dialogWindowIcon(const QString &themeIconName, const QIcon &fallback)
{
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    Q_UNUSED(fallback);
    if (QIcon::fallbackThemeName().isEmpty())
        QIcon::setFallbackThemeName(QStringLiteral("hicolor"));
    if (!themeIconName.isEmpty()) {
        const QIcon themed = QIcon::fromTheme(themeIconName);
        if (!themed.isNull() && !themed.name().isEmpty())
            return themed;
    }
    return appWindowIcon();
#else
    Q_UNUSED(themeIconName);
    return fallback;
#endif
}

QIcon AppIcons::hostAlive()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);

            const qreal s = sz;
            p.setPen(QPen(QColor(39, 174, 96), s * 0.08));
            p.setBrush(QColor(230, 250, 238));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.56), s * 0.1, s * 0.1);

            p.fillRect(QRectF(s * 0.44, s * 0.68, s * 0.12, s * 0.16), QColor(46, 204, 113));
            p.fillRect(QRectF(s * 0.28, s * 0.84, s * 0.44, s * 0.08), QColor(46, 204, 113));

            p.setBrush(QColor(39, 174, 96));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QRectF(s * 0.38, s * 0.28, s * 0.24, s * 0.24));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::hostDead()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);

            const qreal s = sz;
            p.setPen(QPen(QColor(135, 145, 158), s * 0.08));
            p.setBrush(QColor(225, 230, 236));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.56), s * 0.1, s * 0.1);

            p.fillRect(QRectF(s * 0.44, s * 0.68, s * 0.12, s * 0.16), QColor(135, 145, 158));
            p.fillRect(QRectF(s * 0.28, s * 0.84, s * 0.44, s * 0.08), QColor(135, 145, 158));

            p.fillRect(QRectF(s * 0.22, s * 0.22, s * 0.56, s * 0.36), QColor(168, 178, 190));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::hostLocal()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);

            const qreal s = sz;
            p.setPen(QPen(QColor(41, 128, 185), s * 0.08));
            p.setBrush(QColor(220, 240, 255));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.56), s * 0.1, s * 0.1);

            p.fillRect(QRectF(s * 0.44, s * 0.68, s * 0.12, s * 0.16), QColor(41, 128, 185));
            p.fillRect(QRectF(s * 0.28, s * 0.84, s * 0.44, s * 0.08), QColor(41, 128, 185));

            p.setBrush(QColor(52, 152, 219));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QRectF(s * 0.36, s * 0.26, s * 0.28, s * 0.28));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

static QIcon makeHostPrinterIcon(const QColor &borderColor,
                                 const QColor &bodyFill,
                                 const QColor &paperFill,
                                 const QColor &ledColor)
{
    QIcon icon;
    for (int sz : {16, 24, 32}) {
        QPixmap px = makeCanvas(sz);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = sz;

        // Top paper feed sheet
        p.setPen(QPen(borderColor, qMax(1.0, s * 0.055)));
        p.setBrush(paperFill);
        p.drawRoundedRect(QRectF(s * 0.27, s * 0.10, s * 0.46, s * 0.28), s * 0.04, s * 0.04);

        // Printer body
        p.setPen(QPen(borderColor, qMax(1.0, s * 0.065)));
        p.setBrush(bodyFill);
        p.drawRoundedRect(QRectF(s * 0.11, s * 0.33, s * 0.78, s * 0.39), s * 0.09, s * 0.09);

        // Output paper tray sheet
        p.setPen(QPen(borderColor, qMax(1.0, s * 0.055)));
        p.setBrush(paperFill);
        p.drawRoundedRect(QRectF(s * 0.25, s * 0.62, s * 0.50, s * 0.26), s * 0.04, s * 0.04);

        // Printed line hint on output sheet
        p.setPen(QPen(borderColor.lighter(135), qMax(1.0, s * 0.045)));
        p.drawLine(QPointF(s * 0.34, s * 0.72), QPointF(s * 0.66, s * 0.72));
        p.drawLine(QPointF(s * 0.34, s * 0.80), QPointF(s * 0.56, s * 0.80));

        // Status LED dot on upper-right of printer body
        p.setPen(Qt::NoPen);
        p.setBrush(ledColor);
        p.drawEllipse(QRectF(s * 0.68, s * 0.42, s * 0.14, s * 0.14));

        icon.addPixmap(px);
    }
    return icon;
}

QIcon AppIcons::hostPrinterAlive()
{
    static const QIcon cached = makeHostPrinterIcon(
        QColor(39, 174, 96),
        QColor(230, 250, 238),
        QColor(255, 255, 255),
        QColor(46, 204, 113));
    return cached;
}

QIcon AppIcons::hostPrinterDead()
{
    static const QIcon cached = makeHostPrinterIcon(
        QColor(135, 145, 158),
        QColor(225, 230, 236),
        QColor(242, 244, 247),
        QColor(168, 178, 190));
    return cached;
}

QIcon AppIcons::router()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(110, 125, 145), s * 0.06));
            p.drawLine(QPointF(s * 0.25, s * 0.45), QPointF(s * 0.15, s * 0.15));
            p.drawLine(QPointF(s * 0.75, s * 0.45), QPointF(s * 0.85, s * 0.15));

            p.setBrush(QColor(52, 73, 94));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.45, s * 0.76, s * 0.38), s * 0.08, s * 0.08);

            p.setBrush(QColor(46, 204, 113));
            p.drawEllipse(QRectF(s * 0.24, s * 0.60, s * 0.08, s * 0.08));
            p.drawEllipse(QRectF(s * 0.38, s * 0.60, s * 0.08, s * 0.08));
            p.drawEllipse(QRectF(s * 0.52, s * 0.60, s * 0.08, s * 0.08));
            p.drawEllipse(QRectF(s * 0.66, s * 0.60, s * 0.08, s * 0.08));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::printer()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(Qt::white);
            p.setPen(QColor(160, 160, 160));
            p.drawRect(QRectF(s * 0.30, s * 0.12, s * 0.40, s * 0.25));

            p.setBrush(QColor(127, 140, 141));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.14, s * 0.36, s * 0.72, s * 0.40), s * 0.06, s * 0.06);

            p.setBrush(Qt::white);
            p.setPen(QColor(160, 160, 160));
            p.drawRect(QRectF(s * 0.26, s * 0.66, s * 0.48, s * 0.20));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::sharedFolder()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(230, 160, 30));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.20, s * 0.40, s * 0.30), s * 0.06, s * 0.06);

            p.setBrush(QColor(245, 185, 55));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.32, s * 0.76, s * 0.48), s * 0.06, s * 0.06);

            p.setBrush(QColor(41, 128, 185));
            p.drawEllipse(QRectF(s * 0.52, s * 0.56, s * 0.32, s * 0.32));
            p.setBrush(Qt::white);
            p.drawEllipse(QRectF(s * 0.62, s * 0.66, s * 0.12, s * 0.12));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::http()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(52, 152, 219), s * 0.08));
            p.setBrush(QColor(235, 245, 255));
            p.drawEllipse(QRectF(s * 0.14, s * 0.14, s * 0.72, s * 0.72));

            p.drawEllipse(QRectF(s * 0.32, s * 0.14, s * 0.36, s * 0.72));
            p.drawLine(QPointF(s * 0.15, s * 0.50), QPointF(s * 0.85, s * 0.50));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::https()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Globe
            p.setPen(QPen(QColor(52, 152, 219), s * 0.07));
            p.setBrush(QColor(235, 245, 255));
            p.drawEllipse(QRectF(s * 0.10, s * 0.10, s * 0.66, s * 0.66));
            p.drawEllipse(QRectF(s * 0.26, s * 0.10, s * 0.34, s * 0.66));
            p.drawLine(QPointF(s * 0.11, s * 0.43), QPointF(s * 0.75, s * 0.43));

            // Green security padlock in bottom-right
            p.setPen(QPen(QColor(39, 174, 96), s * 0.07));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(s * 0.56, s * 0.44, s * 0.24, s * 0.24), 0, 180 * 16);

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(46, 204, 113));
            p.drawRoundedRect(QRectF(s * 0.50, s * 0.56, s * 0.36, s * 0.32), s * 0.05, s * 0.05);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::rdp()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(0, 120, 215));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.14, s * 0.76, s * 0.58), s * 0.08, s * 0.08);

            p.setPen(QPen(Qt::white, s * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.30, s * 0.54), QPointF(s * 0.68, s * 0.30));
            p.drawLine(QPointF(s * 0.50, s * 0.30), QPointF(s * 0.68, s * 0.30));
            p.drawLine(QPointF(s * 0.68, s * 0.30), QPointF(s * 0.68, s * 0.48));

            p.setBrush(QColor(120, 135, 150));
            p.setPen(Qt::NoPen);
            p.drawRect(QRectF(s * 0.32, s * 0.78, s * 0.36, s * 0.08));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::ssh()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(34, 39, 46));
            p.setPen(QPen(QColor(90, 100, 115), s * 0.05));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.16, s * 0.76, s * 0.68), s * 0.08, s * 0.08);

            p.setPen(QPen(QColor(50, 230, 100), s * 0.09, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.26, s * 0.36), QPointF(s * 0.44, s * 0.50));
            p.drawLine(QPointF(s * 0.44, s * 0.50), QPointF(s * 0.26, s * 0.64));
            p.drawLine(QPointF(s * 0.52, s * 0.64), QPointF(s * 0.72, s * 0.64));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::telnet()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(38, 50, 72));
            p.setPen(QPen(QColor(100, 140, 200), s * 0.05));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.16, s * 0.76, s * 0.68), s * 0.08, s * 0.08);

            // Amber terminal prompt
            p.setPen(QPen(QColor(255, 190, 50), s * 0.09, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.26, s * 0.36), QPointF(s * 0.44, s * 0.50));
            p.drawLine(QPointF(s * 0.44, s * 0.50), QPointF(s * 0.26, s * 0.64));
            p.drawLine(QPointF(s * 0.52, s * 0.64), QPointF(s * 0.72, s * 0.64));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::ftp()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Folder
            p.setBrush(QColor(230, 160, 30));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.20, s * 0.40, s * 0.30), s * 0.06, s * 0.06);
            p.setBrush(QColor(245, 185, 55));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.32, s * 0.76, s * 0.48), s * 0.06, s * 0.06);

            // Up/Down transfer arrows
            p.setPen(QPen(QColor(30, 60, 100), s * 0.08, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.38, s * 0.42), QPointF(s * 0.62, s * 0.42));
            p.drawLine(QPointF(s * 0.62, s * 0.64), QPointF(s * 0.38, s * 0.64));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::vnc()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Dual overlapping screens for VNC
            p.setBrush(QColor(26, 188, 156));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.14, s * 0.56, s * 0.44), s * 0.06, s * 0.06);

            p.setBrush(QColor(52, 152, 219));
            p.setPen(QPen(Qt::white, s * 0.04));
            p.drawRoundedRect(QRectF(s * 0.32, s * 0.36, s * 0.58, s * 0.46), s * 0.06, s * 0.06);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::eye()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            QPainterPath path;
            path.moveTo(s * 0.10, s * 0.50);
            path.quadTo(s * 0.50, s * 0.16, s * 0.90, s * 0.50);
            path.quadTo(s * 0.50, s * 0.84, s * 0.10, s * 0.50);

            p.setPen(QPen(QColor(52, 152, 219), s * 0.08));
            p.setBrush(QColor(235, 245, 255));
            p.drawPath(path);

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(41, 128, 185));
            p.drawEllipse(QRectF(s * 0.36, s * 0.36, s * 0.28, s * 0.28));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::play()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(46, 204, 113));
            p.setPen(Qt::NoPen);

            QPolygonF poly;
            poly << QPointF(s * 0.24, s * 0.18)
                 << QPointF(s * 0.82, s * 0.50)
                 << QPointF(s * 0.24, s * 0.82);
            p.drawPolygon(poly);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::pause()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(243, 156, 18));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.24, s * 0.20, s * 0.20, s * 0.60), s * 0.05, s * 0.05);
            p.drawRoundedRect(QRectF(s * 0.56, s * 0.20, s * 0.20, s * 0.60), s * 0.05, s * 0.05);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::stop()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(231, 76, 60));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.22, s * 0.22, s * 0.56, s * 0.56), s * 0.08, s * 0.08);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::continuous()
{
    static const QIcon cached = []() {
        QIcon icon;
        const QColor color(0, 168, 232);
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;
            const QRectF arcRect(s * 0.20, s * 0.20, s * 0.60, s * 0.60);
            const qreal r = s * 0.30;
            const qreal cx = s * 0.50;
            const qreal cy = s * 0.50;

            QPen pen(color, qMax(1.6, s * 0.105), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);

            // Two opposite clockwise arcs leaving crisp gaps for arrowheads
            p.drawArc(arcRect, 155 * 16, -118 * 16);
            p.drawArc(arcRect, 335 * 16, -118 * 16);

            // Helper to draw filled clockwise arrowhead at Qt angle deg
            auto drawArrowHead = [&](qreal deg) {
                const qreal rad = qDegreesToRadians(deg);
                const QPointF tip(cx + r * qCos(rad), cy - r * qSin(rad));
                const QPointF tangent(qSin(rad), qCos(rad));   // clockwise unit tangent
                const QPointF normal(qCos(rad), -qSin(rad));   // outward unit normal
                const qreal headLen = s * 0.18;
                const qreal halfW = s * 0.14;
                const QPointF base = tip - tangent * (headLen * 0.55);
                const QPointF front = tip + tangent * (headLen * 0.45);
                QPolygonF head;
                head << front << (base + normal * halfW) << (base - normal * halfW);
                p.setPen(Qt::NoPen);
                p.setBrush(color);
                p.drawPolygon(head);
            };

            drawArrowHead(37.0);
            drawArrowHead(217.0);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::network()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Connecting links between network nodes
            p.setPen(QPen(QColor(80, 155, 220), s * 0.08, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.50, s * 0.24), QPointF(s * 0.22, s * 0.72));
            p.drawLine(QPointF(s * 0.50, s * 0.24), QPointF(s * 0.78, s * 0.72));
            p.drawLine(QPointF(s * 0.22, s * 0.72), QPointF(s * 0.78, s * 0.72));

            // Top hub node
            p.setPen(QPen(QColor(25, 95, 160), s * 0.05));
            p.setBrush(QColor(52, 152, 219));
            p.drawEllipse(QRectF(s * 0.36, s * 0.10, s * 0.28, s * 0.28));

            // Bottom-left and bottom-right nodes
            p.setPen(QPen(QColor(30, 140, 80), s * 0.05));
            p.setBrush(QColor(46, 204, 113));
            p.drawEllipse(QRectF(s * 0.10, s * 0.58, s * 0.26, s * 0.26));
            p.drawEllipse(QRectF(s * 0.64, s * 0.58, s * 0.26, s * 0.26));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::star()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(241, 196, 15));
            p.setPen(QPen(QColor(214, 137, 16), s * 0.04));

            QPolygonF star;
            star << QPointF(s * 0.50, s * 0.12)
                 << QPointF(s * 0.62, s * 0.38)
                 << QPointF(s * 0.90, s * 0.38)
                 << QPointF(s * 0.67, s * 0.55)
                 << QPointF(s * 0.76, s * 0.83)
                 << QPointF(s * 0.50, s * 0.66)
                 << QPointF(s * 0.24, s * 0.83)
                 << QPointF(s * 0.33, s * 0.55)
                 << QPointF(s * 0.10, s * 0.38)
                 << QPointF(s * 0.38, s * 0.38);
            p.drawPolygon(star);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::starOff()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(150, 160, 175), s * 0.07));

            QPolygonF star;
            star << QPointF(s * 0.50, s * 0.12)
                 << QPointF(s * 0.62, s * 0.38)
                 << QPointF(s * 0.90, s * 0.38)
                 << QPointF(s * 0.67, s * 0.55)
                 << QPointF(s * 0.76, s * 0.83)
                 << QPointF(s * 0.50, s * 0.66)
                 << QPointF(s * 0.24, s * 0.83)
                 << QPointF(s * 0.33, s * 0.55)
                 << QPointF(s * 0.10, s * 0.38)
                 << QPointF(s * 0.38, s * 0.38);
            p.drawPolygon(star);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::settings()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(125, 138, 155), s * 0.15));
            p.setBrush(Qt::transparent);
            p.drawEllipse(QRectF(s * 0.26, s * 0.26, s * 0.48, s * 0.48));

            p.setPen(QPen(QColor(125, 138, 155), s * 0.12));
            for (int i = 0; i < 6; ++i) {
                p.save();
                p.translate(s * 0.5, s * 0.5);
                p.rotate(i * 60);
                p.drawLine(QPointF(0, -s * 0.25), QPointF(0, -s * 0.42));
                p.restore();
            }

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::openFile()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(230, 160, 30));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.20, s * 0.38, s * 0.28), s * 0.06, s * 0.06);

            p.setBrush(QColor(245, 190, 65));
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.30, s * 0.80, s * 0.52), s * 0.07, s * 0.07);

            // Up-right arrow
            p.setPen(QPen(QColor(41, 128, 185), s * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.50, s * 0.68), QPointF(s * 0.50, s * 0.38));
            p.drawLine(QPointF(s * 0.36, s * 0.50), QPointF(s * 0.50, s * 0.36));
            p.drawLine(QPointF(s * 0.64, s * 0.50), QPointF(s * 0.50, s * 0.36));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::exportIcon()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(100, 115, 135), s * 0.08));
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(s * 0.18, s * 0.15, s * 0.52, s * 0.70), s * 0.06, s * 0.06);

            p.setPen(QPen(QColor(52, 152, 219), s * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.36, s * 0.55), QPointF(s * 0.82, s * 0.55));
            p.drawLine(QPointF(s * 0.65, s * 0.38), QPointF(s * 0.82, s * 0.55));
            p.drawLine(QPointF(s * 0.65, s * 0.72), QPointF(s * 0.82, s * 0.55));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::csvFile()
{
    static const QIcon cached = makeBadgeDocIcon(QColor(39, 174, 96), QStringLiteral("CSV"));
    return cached;
}

QIcon AppIcons::htmlFile()
{
    static const QIcon cached = makeBadgeDocIcon(QColor(230, 126, 34), QStringLiteral("HTM"));
    return cached;
}

QIcon AppIcons::xmlFile()
{
    static const QIcon cached = makeBadgeDocIcon(QColor(41, 128, 185), QStringLiteral("XML"));
    return cached;
}

QIcon AppIcons::jsonFile()
{
    static const QIcon cached = makeBadgeDocIcon(QColor(142, 68, 173), QStringLiteral("JSN"));
    return cached;
}

QIcon AppIcons::exitApp()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Door frame
            p.setPen(QPen(QColor(140, 152, 168), s * 0.08, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.50, s * 0.16), QPointF(s * 0.18, s * 0.16));
            p.drawLine(QPointF(s * 0.18, s * 0.16), QPointF(s * 0.18, s * 0.84));
            p.drawLine(QPointF(s * 0.18, s * 0.84), QPointF(s * 0.50, s * 0.84));

            // Exit arrow
            p.setPen(QPen(QColor(231, 76, 60), s * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(s * 0.36, s * 0.50), QPointF(s * 0.84, s * 0.50));
            p.drawLine(QPointF(s * 0.66, s * 0.32), QPointF(s * 0.84, s * 0.50));
            p.drawLine(QPointF(s * 0.66, s * 0.68), QPointF(s * 0.84, s * 0.50));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::clear()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(231, 76, 60), s * 0.12, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.25, s * 0.25), QPointF(s * 0.75, s * 0.75));
            p.drawLine(QPointF(s * 0.75, s * 0.25), QPointF(s * 0.25, s * 0.75));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::expandAll()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(52, 152, 219), s * 0.08));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(s * 0.16, s * 0.16, s * 0.68, s * 0.68), s * 0.10, s * 0.10);

            p.setPen(QPen(QColor(46, 204, 113), s * 0.10, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.32, s * 0.50), QPointF(s * 0.68, s * 0.50));
            p.drawLine(QPointF(s * 0.50, s * 0.32), QPointF(s * 0.50, s * 0.68));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::collapseAll()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(52, 152, 219), s * 0.08));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(s * 0.16, s * 0.16, s * 0.68, s * 0.68), s * 0.10, s * 0.10);

            p.setPen(QPen(QColor(243, 156, 18), s * 0.10, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.32, s * 0.50), QPointF(s * 0.68, s * 0.50));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::tools()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Crossed wrench/screwdriver style
            p.setPen(QPen(QColor(135, 150, 170), s * 0.12, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.24, s * 0.76), QPointF(s * 0.72, s * 0.28));
            p.setBrush(QColor(135, 150, 170));
            p.drawEllipse(QRectF(s * 0.60, s * 0.14, s * 0.26, s * 0.26));

            p.setPen(QPen(QColor(52, 152, 219), s * 0.10, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.24, s * 0.24), QPointF(s * 0.76, s * 0.76));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::ping()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // ECG / network pulse wave
            QPainterPath wave;
            wave.moveTo(s * 0.10, s * 0.52);
            wave.lineTo(s * 0.30, s * 0.52);
            wave.lineTo(s * 0.42, s * 0.20);
            wave.lineTo(s * 0.58, s * 0.82);
            wave.lineTo(s * 0.70, s * 0.52);
            wave.lineTo(s * 0.90, s * 0.52);

            p.setPen(QPen(QColor(46, 204, 113), s * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(wave);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::traceroute()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(52, 152, 219), s * 0.08, Qt::DashLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.22, s * 0.76), QPointF(s * 0.50, s * 0.30));
            p.drawLine(QPointF(s * 0.50, s * 0.30), QPointF(s * 0.80, s * 0.64));

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(46, 204, 113));
            p.drawEllipse(QRectF(s * 0.12, s * 0.66, s * 0.20, s * 0.20));
            p.setBrush(QColor(241, 196, 15));
            p.drawEllipse(QRectF(s * 0.40, s * 0.20, s * 0.20, s * 0.20));
            p.setBrush(QColor(52, 152, 219));
            p.drawEllipse(QRectF(s * 0.70, s * 0.54, s * 0.20, s * 0.20));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::wakeOnLan()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(241, 196, 15));
            p.setPen(QPen(QColor(211, 84, 0), s * 0.04));

            QPolygonF bolt;
            bolt << QPointF(s * 0.54, s * 0.10)
                 << QPointF(s * 0.22, s * 0.52)
                 << QPointF(s * 0.48, s * 0.52)
                 << QPointF(s * 0.42, s * 0.90)
                 << QPointF(s * 0.78, s * 0.44)
                 << QPointF(s * 0.52, s * 0.44);
            p.drawPolygon(bolt);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::shutdown()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(231, 76, 60), s * 0.10, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(s * 0.20, s * 0.20, s * 0.60, s * 0.60), 45 * 16, 270 * 16);
            p.drawLine(QPointF(s * 0.50, s * 0.14), QPointF(s * 0.50, s * 0.46));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::theme()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Color wheel / palette circle
            p.setPen(QPen(QColor(120, 135, 155), s * 0.06));
            p.setBrush(QColor(238, 242, 248));
            p.drawEllipse(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.76));

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(231, 76, 60));
            p.drawEllipse(QRectF(s * 0.26, s * 0.28, s * 0.18, s * 0.18));
            p.setBrush(QColor(46, 204, 113));
            p.drawEllipse(QRectF(s * 0.52, s * 0.26, s * 0.18, s * 0.18));
            p.setBrush(QColor(52, 152, 219));
            p.drawEllipse(QRectF(s * 0.56, s * 0.52, s * 0.18, s * 0.18));
            p.setBrush(QColor(241, 196, 15));
            p.drawEllipse(QRectF(s * 0.28, s * 0.54, s * 0.18, s * 0.18));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::themeSystem()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            const QRectF screenRect(s * 0.12, s * 0.14, s * 0.76, s * 0.54);
            QPainterPath clipPath;
            clipPath.addRoundedRect(screenRect, s * 0.08, s * 0.08);

            p.save();
            p.setClipPath(clipPath);

            // Left/top-left light theme half
            QPolygonF lightHalf;
            lightHalf << QPointF(s * 0.10, s * 0.10)
                      << QPointF(s * 0.90, s * 0.10)
                      << QPointF(s * 0.10, s * 0.70);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(242, 246, 252));
            p.drawPolygon(lightHalf);

            // Warm sun dot in light half
            p.setBrush(QColor(243, 156, 18));
            p.drawEllipse(QRectF(s * 0.22, s * 0.22, s * 0.18, s * 0.18));

            // Right/bottom-right dark theme half
            QPolygonF darkHalf;
            darkHalf << QPointF(s * 0.90, s * 0.10)
                     << QPointF(s * 0.90, s * 0.70)
                     << QPointF(s * 0.10, s * 0.70);
            p.setBrush(QColor(34, 42, 56));
            p.drawPolygon(darkHalf);

            // Golden moon/star dot in dark half
            p.setBrush(QColor(241, 196, 15));
            p.drawEllipse(QRectF(s * 0.58, s * 0.42, s * 0.16, s * 0.16));

            p.restore();

            // Monitor bezel & stand
            p.setPen(QPen(QColor(70, 130, 195), s * 0.07));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(screenRect, s * 0.08, s * 0.08);

            p.fillRect(QRectF(s * 0.44, s * 0.68, s * 0.12, s * 0.14), QColor(110, 125, 145));
            p.fillRect(QRectF(s * 0.28, s * 0.82, s * 0.44, s * 0.08), QColor(110, 125, 145));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::themeLight()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(243, 156, 18));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QRectF(s * 0.28, s * 0.28, s * 0.44, s * 0.44));

            p.setPen(QPen(QColor(241, 196, 15), s * 0.09, Qt::SolidLine, Qt::RoundCap));
            for (int i = 0; i < 8; ++i) {
                p.save();
                p.translate(s * 0.5, s * 0.5);
                p.rotate(i * 45);
                p.drawLine(QPointF(0, -s * 0.30), QPointF(0, -s * 0.42));
                p.restore();
            }

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::themeDark()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            QPainterPath full;
            full.addEllipse(QRectF(s * 0.16, s * 0.16, s * 0.68, s * 0.68));
            QPainterPath cut;
            cut.addEllipse(QRectF(s * 0.34, s * 0.10, s * 0.62, s * 0.62));
            QPainterPath crescent = full.subtracted(cut);

            p.setPen(QPen(QColor(241, 196, 15), s * 0.04));
            p.setBrush(QColor(241, 196, 15));
            p.drawPath(crescent);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::styleNative()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // OS application window frame
            p.setPen(QPen(QColor(65, 125, 185), s * 0.06));
            p.setBrush(QColor(242, 246, 252));
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.14, s * 0.80, s * 0.72), s * 0.08, s * 0.08);

            // Title bar
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(52, 152, 219));
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.14, s * 0.80, s * 0.24), s * 0.08, s * 0.08);
            p.drawRect(QRectF(s * 0.10, s * 0.26, s * 0.80, s * 0.12));

            // Window control dots
            p.setBrush(Qt::white);
            p.drawEllipse(QRectF(s * 0.60, s * 0.22, s * 0.07, s * 0.07));
            p.drawEllipse(QRectF(s * 0.72, s * 0.22, s * 0.07, s * 0.07));

            // Inner UI button/content preview
            p.setBrush(QColor(195, 212, 230));
            p.drawRoundedRect(QRectF(s * 0.20, s * 0.48, s * 0.36, s * 0.12), s * 0.03, s * 0.03);
            p.setBrush(QColor(46, 204, 113));
            p.drawRoundedRect(QRectF(s * 0.20, s * 0.66, s * 0.26, s * 0.12), s * 0.03, s * 0.03);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::languageSystem()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // System monitor backdrop
            p.setPen(QPen(QColor(85, 110, 140), s * 0.07));
            p.setBrush(QColor(232, 240, 250));
            p.drawRoundedRect(QRectF(s * 0.10, s * 0.14, s * 0.66, s * 0.50), s * 0.07, s * 0.07);
            p.fillRect(QRectF(s * 0.37, s * 0.64, s * 0.12, s * 0.14), QColor(100, 120, 145));
            p.fillRect(QRectF(s * 0.24, s * 0.78, s * 0.38, s * 0.07), QColor(100, 120, 145));

            // Speech / translation bubble overlay in bottom-right
            p.setPen(QPen(Qt::white, s * 0.04));
            p.setBrush(QColor(41, 128, 185));
            p.drawRoundedRect(QRectF(s * 0.42, s * 0.38, s * 0.48, s * 0.42), s * 0.09, s * 0.09);

            QFont f;
            f.setPixelSize(qMax(6, int(s * 0.26)));
            f.setBold(true);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(QRectF(s * 0.42, s * 0.38, s * 0.48, s * 0.42), Qt::AlignCenter, QStringLiteral("A"));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

static QIcon makeLanguageBadgeIcon(const QColor &bgColor, const QColor &borderColor, const QString &code)
{
    QIcon icon;
    for (int sz : {16, 24, 32}) {
        QPixmap px = makeCanvas(sz);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = sz;

        p.setPen(QPen(borderColor, s * 0.06));
        p.setBrush(bgColor);
        p.drawRoundedRect(QRectF(s * 0.10, s * 0.18, s * 0.80, s * 0.64), s * 0.12, s * 0.12);

        QFont f;
        f.setPixelSize(qMax(7, int(s * 0.34)));
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRectF(s * 0.10, s * 0.18, s * 0.80, s * 0.64), Qt::AlignCenter, code);

        icon.addPixmap(px);
    }
    return icon;
}

QIcon AppIcons::languageEn()
{
    static const QIcon cached = makeLanguageBadgeIcon(QColor(41, 128, 185), QColor(26, 82, 118), QStringLiteral("EN"));
    return cached;
}

QIcon AppIcons::languageDe()
{
    static const QIcon cached = makeLanguageBadgeIcon(QColor(211, 84, 0), QColor(140, 50, 0), QStringLiteral("DE"));
    return cached;
}

QIcon AppIcons::languageNl()
{
    static const QIcon cached = makeLanguageBadgeIcon(QColor(57, 73, 171), QColor(36, 48, 128), QStringLiteral("NL"));
    return cached;
}

QIcon AppIcons::languageForCode(const QString &isoCode)
{
    const QString code = isoCode.trimmed().toLower();
    if (code == QLatin1String("system") || code.isEmpty())
        return languageSystem();
    if (code == QLatin1String("en"))
        return languageEn();
    if (code == QLatin1String("de"))
        return languageDe();
    if (code == QLatin1String("nl"))
        return languageNl();
    return makeLanguageBadgeIcon(QColor(84, 110, 122), QColor(55, 71, 79), code.left(2).toUpper());
}

QIcon AppIcons::results()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Table / list card background
            p.setPen(QPen(QColor(80, 105, 135), s * 0.06));
            p.setBrush(QColor(246, 249, 253));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.76), s * 0.08, s * 0.08);

            // Top table header bar
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(52, 152, 219));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.12, s * 0.76, s * 0.22), s * 0.08, s * 0.08);
            p.drawRect(QRectF(s * 0.12, s * 0.24, s * 0.76, s * 0.10));

            // 3 result rows with status dots and text bars
            const qreal rowYs[3] = {s * 0.44, s * 0.59, s * 0.74};
            const QColor dotColors[3] = {QColor(46, 204, 113), QColor(46, 204, 113), QColor(52, 152, 219)};
            for (int i = 0; i < 3; ++i) {
                const qreal y = rowYs[i];
                p.setPen(Qt::NoPen);
                p.setBrush(dotColors[i]);
                p.drawEllipse(QRectF(s * 0.21, y - s * 0.045, s * 0.09, s * 0.09));

                p.setPen(QPen(QColor(95, 115, 140), s * 0.07, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(s * 0.38, y), QPointF(s * 0.76, y));
            }

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::autoDetect()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Outer radar / target ring
            p.setPen(QPen(QColor(52, 152, 219), s * 0.08));
            p.setBrush(QColor(232, 246, 255));
            p.drawEllipse(QRectF(s * 0.16, s * 0.16, s * 0.68, s * 0.68));

            // Crosshair ticks around the ring
            p.setPen(QPen(QColor(41, 128, 185), s * 0.08, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.50, s * 0.06), QPointF(s * 0.50, s * 0.22));
            p.drawLine(QPointF(s * 0.50, s * 0.78), QPointF(s * 0.50, s * 0.94));
            p.drawLine(QPointF(s * 0.06, s * 0.50), QPointF(s * 0.22, s * 0.50));
            p.drawLine(QPointF(s * 0.78, s * 0.50), QPointF(s * 0.94, s * 0.50));

            // Detected center pulse
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(46, 204, 113));
            p.drawEllipse(QRectF(s * 0.35, s * 0.35, s * 0.30, s * 0.30));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::license()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Document page
            p.setPen(QPen(QColor(95, 110, 130), s * 0.06));
            p.setBrush(QColor(248, 250, 253));
            p.drawRoundedRect(QRectF(s * 0.16, s * 0.10, s * 0.64, s * 0.78), s * 0.06, s * 0.06);

            // Text lines
            p.setPen(QPen(QColor(130, 145, 165), s * 0.06, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.28, s * 0.26), QPointF(s * 0.66, s * 0.26));
            p.drawLine(QPointF(s * 0.28, s * 0.40), QPointF(s * 0.66, s * 0.40));
            p.drawLine(QPointF(s * 0.28, s * 0.54), QPointF(s * 0.50, s * 0.54));

            // Golden seal & ribbon in bottom-right
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(231, 76, 60));
            QPolygonF ribbon;
            ribbon << QPointF(s * 0.62, s * 0.68)
                   << QPointF(s * 0.56, s * 0.92)
                   << QPointF(s * 0.68, s * 0.85)
                   << QPointF(s * 0.80, s * 0.92)
                   << QPointF(s * 0.74, s * 0.68);
            p.drawPolygon(ribbon);

            p.setBrush(QColor(241, 196, 15));
            p.setPen(QPen(QColor(214, 137, 16), s * 0.04));
            p.drawEllipse(QRectF(s * 0.52, s * 0.48, s * 0.32, s * 0.32));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::qtLogo()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            // Classic Qt green rounded badge
            p.setPen(QPen(QColor(33, 150, 55), s * 0.05));
            p.setBrush(QColor(65, 205, 82));
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.14, s * 0.76, s * 0.72), s * 0.14, s * 0.14);

            QFont f;
            f.setPixelSize(qMax(7, int(s * 0.42)));
            f.setBold(true);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(QRectF(s * 0.12, s * 0.14, s * 0.76, s * 0.72), Qt::AlignCenter, QStringLiteral("Qt"));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::hamburger()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(90, 165, 235), s * 0.11, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.20, s * 0.28), QPointF(s * 0.80, s * 0.28));
            p.drawLine(QPointF(s * 0.20, s * 0.50), QPointF(s * 0.80, s * 0.50));
            p.drawLine(QPointF(s * 0.20, s * 0.72), QPointF(s * 0.80, s * 0.72));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::hamburgerActive(const QColor &accentColor)
{
    const QColor dot = accentColor.isValid() ? accentColor : QColor(0x00, 0x78, 0xD4);
    QIcon icon;
    for (int sz : {16, 24, 32}) {
        QPixmap px = makeCanvas(sz);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = sz;

        p.setPen(QPen(QColor(90, 165, 235), s * 0.11, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(s * 0.16, s * 0.28), QPointF(s * 0.78, s * 0.28));
        p.drawLine(QPointF(s * 0.16, s * 0.50), QPointF(s * 0.78, s * 0.50));
        p.drawLine(QPointF(s * 0.16, s * 0.72), QPointF(s * 0.54, s * 0.72));

        // Accent indicator badge in bottom-right corner
        const QRectF haloRect(s * 0.54, s * 0.52, s * 0.42, s * 0.42);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(24, 24, 24, 210));
        p.drawEllipse(haloRect);

        const QRectF dotRect = haloRect.adjusted(s * 0.06, s * 0.06, -s * 0.06, -s * 0.06);
        p.setBrush(dot);
        p.drawEllipse(dotRect);

        icon.addPixmap(px);
    }
    return icon;
}

QIcon AppIcons::info()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setBrush(QColor(52, 152, 219));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QRectF(s * 0.14, s * 0.14, s * 0.72, s * 0.72));

            p.setPen(QPen(Qt::white, s * 0.11, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.50, s * 0.46), QPointF(s * 0.50, s * 0.70));
            p.setBrush(Qt::white);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QRectF(s * 0.44, s * 0.26, s * 0.12, s * 0.12));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::copy()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(115, 130, 150), s * 0.07));
            p.setBrush(QColor(225, 232, 240));
            p.drawRoundedRect(QRectF(s * 0.16, s * 0.14, s * 0.50, s * 0.58), s * 0.06, s * 0.06);

            p.setPen(QPen(QColor(52, 152, 219), s * 0.07));
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(s * 0.34, s * 0.28, s * 0.50, s * 0.58), s * 0.06, s * 0.06);

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}

QIcon AppIcons::comment()
{
    static const QIcon cached = []() {
        QIcon icon;
        for (int sz : {16, 24, 32}) {
            QPixmap px = makeCanvas(sz);
            QPainter p(&px);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal s = sz;

            p.setPen(QPen(QColor(214, 137, 16), s * 0.07));
            p.setBrush(QColor(254, 243, 199));
            p.drawRoundedRect(QRectF(s * 0.14, s * 0.18, s * 0.72, s * 0.54), s * 0.12, s * 0.12);

            p.setPen(QPen(QColor(180, 120, 20), s * 0.07, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(s * 0.28, s * 0.36), QPointF(s * 0.72, s * 0.36));
            p.drawLine(QPointF(s * 0.28, s * 0.52), QPointF(s * 0.58, s * 0.52));

            icon.addPixmap(px);
        }
        return icon;
    }();
    return cached;
}
