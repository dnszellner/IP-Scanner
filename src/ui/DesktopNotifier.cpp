// SPDX-License-Identifier: GPL-3.0-or-later
#include "DesktopNotifier.h"
#include "AppIcons.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QPointer>
#include <QStandardPaths>
#include <QStringList>
#include <QSystemTrayIcon>
#include <QVariantMap>

#ifdef Q_OS_WIN
#include <windows.h>
#include <objbase.h>
#if defined(_MSC_VER)
#include <roapi.h>
#include <winstring.h>
#include <wrl.h>
#include <wrl/event.h>
#include <windows.data.xml.dom.h>
#include <windows.ui.notifications.h>
#endif
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(OPENIPSCANNER_HAS_QT_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

#ifdef Q_OS_WIN
namespace {

constexpr wchar_t kWindowsAumid[] = L"OpenIPScanner.OpenIPScanner";
constexpr wchar_t kWindowsDisplayName[] = L"OpenIPScanner";
constexpr wchar_t kWindowsAumidRegPath[] = L"Software\\Classes\\AppUserModelId\\OpenIPScanner.OpenIPScanner";

QString ensureNotificationIconFile()
{
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dataDir.isEmpty())
        return QString();

    QDir().mkpath(dataDir);
    const QString targetPath = QDir(dataDir).filePath(QStringLiteral("openipscanner-notification-icon.png"));
    const QFileInfo targetInfo(targetPath);
    if (targetInfo.exists() && targetInfo.size() > 0)
        return QDir::toNativeSeparators(targetPath);

    QFile src(QStringLiteral(":/icons/openipscanner.png"));
    if (!src.open(QIODevice::ReadOnly))
        return QString();

    const QByteArray bytes = src.readAll();
    if (bytes.isEmpty())
        return QString();

    QFile dst(targetPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QString();

    if (dst.write(bytes) != bytes.size())
        return QString();

    dst.close();
    return QDir::toNativeSeparators(targetPath);
}

void ensureWindowsAppUserModelRegistration()
{
    static bool registered = false;
    if (registered)
        return;
    registered = true;

    HKEY hKey = nullptr;
    DWORD disp = 0;
    const LONG rc = RegCreateKeyExW(
        HKEY_CURRENT_USER,
        kWindowsAumidRegPath,
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE,
        nullptr,
        &hKey,
        &disp);
    if (rc != ERROR_SUCCESS || !hKey)
        return;

    RegSetValueExW(hKey,
                   L"DisplayName",
                   0,
                   REG_SZ,
                   reinterpret_cast<const BYTE *>(kWindowsDisplayName),
                   static_cast<DWORD>(sizeof(kWindowsDisplayName)));

    constexpr wchar_t kBgColor[] = L"00000000";
    RegSetValueExW(hKey,
                   L"IconBackgroundColor",
                   0,
                   REG_SZ,
                   reinterpret_cast<const BYTE *>(kBgColor),
                   static_cast<DWORD>(sizeof(kBgColor)));

    const QString iconPath = ensureNotificationIconFile();
    if (!iconPath.isEmpty()) {
        const std::wstring wideIcon = iconPath.toStdWString();
        RegSetValueExW(hKey,
                       L"IconUri",
                       0,
                       REG_SZ,
                       reinterpret_cast<const BYTE *>(wideIcon.c_str()),
                       static_cast<DWORD>((wideIcon.size() + 1) * sizeof(wchar_t)));
    }

    RegCloseKey(hKey);
}

#if defined(_MSC_VER)
QString escapeToastXmlText(const QString &input)
{
    QString out;
    out.reserve(input.size() + 16);
    for (const QChar &ch : input) {
        switch (ch.unicode()) {
        case '&':  out += QStringLiteral("&amp;"); break;
        case '<':  out += QStringLiteral("&lt;"); break;
        case '>':  out += QStringLiteral("&gt;"); break;
        case '"':  out += QStringLiteral("&quot;"); break;
        case '\'': out += QStringLiteral("&apos;"); break;
        default:   out.append(ch); break;
        }
    }
    return out;
}
#endif

} // namespace
#endif

DesktopNotifier::DesktopNotifier(QObject *parent)
    : QObject(parent)
{
    m_coalesceTimer.setSingleShot(true);
    connect(&m_coalesceTimer, &QTimer::timeout, this, &DesktopNotifier::flushPending);
}

DesktopNotifier::~DesktopNotifier()
{
    m_coalesceTimer.stop();
    if (m_trayIcon)
        m_trayIcon->hide();
}

void DesktopNotifier::onScanRangeStarted(const QString &rangeKey)
{
    if (rangeKey != m_activeRangeKey) {
        m_activeRangeKey = rangeKey;
        m_baselineCompleted = false;
        m_knownIps.clear();
        m_pendingBatch.clear();
        m_coalesceTimer.stop();
    }
}

void DesktopNotifier::onResultsCleared()
{
    m_baselineCompleted = false;
    m_knownIps.clear();
    m_pendingBatch.clear();
    m_coalesceTimer.stop();
}

void DesktopNotifier::onInitialPassCompleted(const QVector<HostInfo> &currentHosts)
{
    for (const HostInfo &host : currentHosts) {
        if (host.status == HostStatus::Alive)
            m_knownIps.insert(host.ip);
    }
    m_baselineCompleted = true;
}

void DesktopNotifier::onHostDiscovered(const HostInfo &host, bool windowMinimized)
{
    if (host.status != HostStatus::Alive)
        return;

    if (!m_baselineCompleted) {
        m_knownIps.insert(host.ip);
        return;
    }

    if (m_knownIps.contains(host.ip))
        return;

    m_knownIps.insert(host.ip);
    if (!m_enabled || !windowMinimized)
        return;

    m_pendingBatch.append(host);
    if (m_coalesceMs <= 0) {
        flushPending();
    } else if (!m_coalesceTimer.isActive()) {
        m_coalesceTimer.start(m_coalesceMs);
    }
}

void DesktopNotifier::onWindowRestored()
{
    m_coalesceTimer.stop();
    m_pendingBatch.clear();
    if (m_trayIcon)
        m_trayIcon->hide();
}

void DesktopNotifier::setCoalesceDelayMs(int ms)
{
    m_coalesceMs = qMax(0, ms);
}

void DesktopNotifier::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!m_enabled) {
        m_coalesceTimer.stop();
        m_pendingBatch.clear();
        if (m_trayIcon)
            m_trayIcon->hide();
    }
}

void DesktopNotifier::setSystemDeliveryEnabled(bool enabled)
{
    m_systemDeliveryEnabled = enabled;
}

QString DesktopNotifier::formatDeviceLabel(const HostInfo &host)
{
    const QString ipStr = host.ipString();
    const QString name = host.displayName().trimmed();
    if (!name.isEmpty() && name != ipStr)
        return QStringLiteral("%1 (%2)").arg(name, ipStr);

    const QString vendor = host.vendor.trimmed();
    if (!vendor.isEmpty())
        return QStringLiteral("%1 (%2)").arg(ipStr, vendor);

    return ipStr;
}

QPair<QString, QString> DesktopNotifier::formatNotification(const QVector<HostInfo> &devices)
{
    const int count = devices.size();
    if (count <= 0)
        return {};

    if (count == 1) {
        return {tr("Device Found"),
                tr("New device: %1").arg(formatDeviceLabel(devices.at(0)))};
    }

    const QString title = tr("Device Found (%1)").arg(count);
    if (count <= 3) {
        QStringList labels;
        labels.reserve(count);
        for (const HostInfo &host : devices)
            labels.append(formatDeviceLabel(host));
        return {title, tr("%1 new devices: %2").arg(count).arg(labels.join(QStringLiteral(", ")))};
    }

    const QString summary = tr("%1, %2 and %3 more")
                                .arg(formatDeviceLabel(devices.at(0)),
                                     formatDeviceLabel(devices.at(1)))
                                .arg(count - 2);
    return {title, tr("%1 new devices: %2").arg(count).arg(summary)};
}

void DesktopNotifier::flushPending()
{
    if (m_pendingBatch.isEmpty())
        return;

    const QVector<HostInfo> batch = std::move(m_pendingBatch);
    m_pendingBatch.clear();

    const QPair<QString, QString> content = formatNotification(batch);
    if (content.first.isEmpty())
        return;

    emit notificationDispatched(content.first, content.second);

    if (m_systemDeliveryEnabled)
        dispatchNativeNotification(content.first, content.second);
}

void DesktopNotifier::onPortalActionInvoked(const QString &id, const QString &action, const QVariantList &parameter)
{
    Q_UNUSED(parameter);
    if (id.startsWith(QLatin1String("device-found-")) && action == QLatin1String("activate"))
        emit activateRequested();
}

void DesktopNotifier::onFreedesktopActionInvoked(uint id, const QString &actionKey)
{
    if (m_activeFdoIds.contains(id) && actionKey == QLatin1String("default"))
        emit activateRequested();
}

void DesktopNotifier::dispatchNativeNotification(const QString &title, const QString &body)
{
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(OPENIPSCANNER_HAS_QT_DBUS)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        const bool isFlatpak = QFileInfo::exists(QStringLiteral("/.flatpak-info"));
        if (isFlatpak) {
            if (!m_portalConnected) {
                m_portalConnected = bus.connect(
                    QStringLiteral("org.freedesktop.portal.Desktop"),
                    QStringLiteral("/org/freedesktop/portal/desktop"),
                    QStringLiteral("org.freedesktop.portal.Notification"),
                    QStringLiteral("ActionInvoked"),
                    this,
                    SLOT(onPortalActionInvoked(QString, QString, QVariantList)));
            }

            QVariantMap payload;
            payload.insert(QStringLiteral("title"), title);
            payload.insert(QStringLiteral("body"), body);
            payload.insert(QStringLiteral("category"), QStringLiteral("device.added"));
            payload.insert(QStringLiteral("priority"), QStringLiteral("normal"));
            payload.insert(QStringLiteral("default-action"), QStringLiteral("activate"));

            QDBusMessage msg = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.portal.Desktop"),
                QStringLiteral("/org/freedesktop/portal/desktop"),
                QStringLiteral("org.freedesktop.portal.Notification"),
                QStringLiteral("AddNotification"));
            msg << QStringLiteral("device-found-%1").arg(++m_portalSeq) << payload;

            QDBusPendingCall pending = bus.asyncCall(msg, 2000);
            auto *watcher = new QDBusPendingCallWatcher(pending, this);
            connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, title, body](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                const QDBusPendingReply<> reply(*w);
                if (reply.isError())
                    showTrayNotification(title, body);
            });
            return;
        }

        if (!m_fdoConnected) {
            m_fdoConnected = bus.connect(
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("/org/freedesktop/Notifications"),
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("ActionInvoked"),
                this,
                SLOT(onFreedesktopActionInvoked(uint, QString)));
        }

        QVariantMap hints;
        const QString desktopFile = QGuiApplication::desktopFileName();
        if (!desktopFile.isEmpty())
            hints.insert(QStringLiteral("desktop-entry"), desktopFile);
        hints.insert(QStringLiteral("category"), QStringLiteral("device.added"));
        hints.insert(QStringLiteral("x-kde-eventname"), QStringLiteral("deviceFound"));
        hints.insert(QStringLiteral("x-kde-display-appname"), QStringLiteral("OpenIPScanner"));
        hints.insert(QStringLiteral("transient"), false);
        hints.insert(QStringLiteral("urgency"), QVariant::fromValue<uchar>(1));

        const QStringList actions = {QStringLiteral("default"), tr("Show OpenIPScanner")};

        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("Notify"));
        msg << QStringLiteral("OpenIPScanner")
            << quint32(0)
            << QStringLiteral("org.openipscanner.OpenIPScanner")
            << title
            << body
            << actions
            << hints
            << -1;

        QDBusPendingCall pending = bus.asyncCall(msg, 2000);
        auto *watcher = new QDBusPendingCallWatcher(pending, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, title, body](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusPendingReply<uint> reply(*w);
            if (reply.isValid()) {
                if (m_activeFdoIds.size() > 64)
                    m_activeFdoIds.clear();
                m_activeFdoIds.insert(reply.value());
            } else {
                showTrayNotification(title, body);
            }
        });
        return;
    }
#elif defined(Q_OS_WIN)
    ensureWindowsAppUserModelRegistration();
    if (showWindowsToast(title, body))
        return;
#endif
    showTrayNotification(title, body);
}

bool DesktopNotifier::showWindowsToast(const QString &title, const QString &body)
{
#if defined(Q_OS_WIN) && defined(_MSC_VER)
    using Microsoft::WRL::ComPtr;
    using Microsoft::WRL::Wrappers::HStringReference;
    namespace Dom = ABI::Windows::Data::Xml::Dom;
    namespace Notif = ABI::Windows::UI::Notifications;

    const HRESULT initHr = RoInitialize(RO_INIT_SINGLETHREADED);
    if (FAILED(initHr) && initHr != RPC_E_CHANGED_MODE)
        return false;

    ComPtr<Dom::IXmlDocument> xmlDoc;
    HRESULT hr = RoActivateInstance(
        HStringReference(RuntimeClass_Windows_Data_Xml_Dom_XmlDocument).Get(),
        reinterpret_cast<IInspectable **>(xmlDoc.ReleaseAndGetAddressOf()));
    if (FAILED(hr) || !xmlDoc)
        return false;

    ComPtr<Dom::IXmlDocumentIO> xmlIo;
    hr = xmlDoc.As(&xmlIo);
    if (FAILED(hr) || !xmlIo)
        return false;

    const QString xml = QStringLiteral(
        "<toast>"
        "<visual><binding template=\"ToastGeneric\">"
        "<text>%1</text>"
        "<text>%2</text>"
        "</binding></visual>"
        "</toast>")
        .arg(escapeToastXmlText(title), escapeToastXmlText(body));

    const std::wstring wideXml = xml.toStdWString();
    hr = xmlIo->LoadXml(HStringReference(wideXml.c_str(), static_cast<unsigned int>(wideXml.size())).Get());
    if (FAILED(hr))
        return false;

    ComPtr<Notif::IToastNotificationFactory> toastFactory;
    hr = RoGetActivationFactory(
        HStringReference(RuntimeClass_Windows_UI_Notifications_ToastNotification).Get(),
        IID_PPV_ARGS(&toastFactory));
    if (FAILED(hr) || !toastFactory)
        return false;

    ComPtr<Notif::IToastNotification> toast;
    hr = toastFactory->CreateToastNotification(xmlDoc.Get(), &toast);
    if (FAILED(hr) || !toast)
        return false;

    QPointer<DesktopNotifier> self(this);
    EventRegistrationToken token = {};
    auto handler = Microsoft::WRL::Callback<
        ABI::Windows::Foundation::ITypedEventHandler<Notif::ToastNotification *, IInspectable *>>(
        [self](Notif::IToastNotification *, IInspectable *) -> HRESULT {
            if (self) {
                QMetaObject::invokeMethod(self, [self]() {
                    if (self)
                        emit self->activateRequested();
                }, Qt::QueuedConnection);
            }
            return S_OK;
        });
    toast->add_Activated(handler.Get(), &token);

    ComPtr<Notif::IToastNotificationManagerStatics> toastManager;
    hr = RoGetActivationFactory(
        HStringReference(RuntimeClass_Windows_UI_Notifications_ToastNotificationManager).Get(),
        IID_PPV_ARGS(&toastManager));
    if (FAILED(hr) || !toastManager)
        return false;

    ComPtr<Notif::IToastNotifier> notifier;
    hr = toastManager->CreateToastNotifierWithId(
        HStringReference(kWindowsAumid).Get(),
        &notifier);
    if (FAILED(hr) || !notifier)
        return false;

    hr = notifier->Show(toast.Get());
    return SUCCEEDED(hr);
#else
    Q_UNUSED(title);
    Q_UNUSED(body);
    return false;
#endif
}

void DesktopNotifier::ensureTrayIcon()
{
    if (m_trayIcon)
        return;

    m_trayIcon = new QSystemTrayIcon(AppIcons::appWindowIcon(), this);
    m_trayIcon->setToolTip(QStringLiteral("OpenIPScanner"));
    connect(m_trayIcon, &QSystemTrayIcon::messageClicked, this, &DesktopNotifier::activateRequested);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            emit activateRequested();
    });
}

void DesktopNotifier::showTrayNotification(const QString &title, const QString &body)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;

    ensureTrayIcon();
    if (!m_trayIcon->isVisible())
        m_trayIcon->show();

    m_trayIcon->showMessage(title, body, AppIcons::appWindowIcon(), 8000);
}
