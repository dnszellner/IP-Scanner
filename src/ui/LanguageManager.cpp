// SPDX-License-Identifier: GPL-3.0-or-later
#include "LanguageManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>

namespace {

class ModularCatalogTranslator : public QTranslator
{
public:
    explicit ModularCatalogTranslator(QObject *parent = nullptr)
        : QTranslator(parent)
    {
    }

    QString translate(const char *context,
                      const char *sourceText,
                      const char *disambiguation = nullptr,
                      int n = -1) const override
    {
        Q_UNUSED(context);
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);
        if (!sourceText || !*sourceText)
            return QString();

        QString translated;
        if (LanguageManager::instance().tryTranslate(sourceText, translated))
            return translated;
        return QString();
    }

    bool isEmpty() const override { return false; }
};

QString extractPrimarySubtag(const QString &localeTag)
{
    QString tag = localeTag.trimmed().toLower();
    const int dashIdx = tag.indexOf(QLatin1Char('-'));
    if (dashIdx > 0)
        tag = tag.left(dashIdx);
    const int underIdx = tag.indexOf(QLatin1Char('_'));
    if (underIdx > 0)
        tag = tag.left(underIdx);
    return tag;
}

} // namespace

LanguageManager &LanguageManager::instance()
{
    static LanguageManager s_instance;
    return s_instance;
}

LanguageManager::LanguageManager(QObject *parent)
    : QObject(parent)
{
    m_translator = new ModularCatalogTranslator(this);
    updateResolvedMode();
}

const QVector<LanguageDescriptor> &LanguageManager::availableLanguages() const
{
    static const QVector<LanguageDescriptor> s_languages = {
        {
            LanguageMode::System,
            QStringLiteral("system"),
            QString(),
            QLocale::AnyLanguage,
            QT_TRANSLATE_NOOP("SettingsDialog", "System (Follow OS Language)"),
            nullptr
        },
        {
            LanguageMode::English,
            QStringLiteral("en"),
            QStringLiteral("en_US"),
            QLocale::English,
            QT_TRANSLATE_NOOP("SettingsDialog", "English"),
            nullptr
        },
        {
            LanguageMode::German,
            QStringLiteral("de"),
            QStringLiteral("de_DE"),
            QLocale::German,
            QT_TRANSLATE_NOOP("SettingsDialog", "Deutsch (German)"),
            &Translations::germanCatalog
        },
        {
            LanguageMode::Dutch,
            QStringLiteral("nl"),
            QStringLiteral("nl_NL"),
            QLocale::Dutch,
            QT_TRANSLATE_NOOP("SettingsDialog", "Nederlands (Dutch)"),
            &Translations::dutchCatalog
        }
    };
    return s_languages;
}

const LanguageDescriptor *LanguageManager::descriptorForMode(LanguageMode mode) const
{
    const auto &langs = availableLanguages();
    for (const LanguageDescriptor &desc : langs) {
        if (desc.mode == mode)
            return &desc;
    }
    return nullptr;
}

const LanguageDescriptor *LanguageManager::descriptorForCode(const QString &isoCode) const
{
    const QString normalized = extractPrimarySubtag(isoCode);
    if (normalized.isEmpty())
        return nullptr;

    const auto &langs = availableLanguages();
    for (const LanguageDescriptor &desc : langs) {
        if (desc.isoCode.compare(normalized, Qt::CaseInsensitive) == 0)
            return &desc;
    }
    return nullptr;
}

void LanguageManager::initialize()
{
    loadExternalOverrides();

    QSettings settings;
    const QString savedCode = settings.value(QStringLiteral("Appearance/languageCode")).toString().trimmed();
    if (!savedCode.isEmpty()) {
        if (const LanguageDescriptor *desc = descriptorForCode(savedCode)) {
            m_mode = desc->mode;
            applyTranslator();
            return;
        }
    }

    const int maxMode = int(LanguageMode::Dutch);
    const int saved = settings.value(QStringLiteral("Appearance/languageMode"), int(LanguageMode::System)).toInt();
    m_mode = static_cast<LanguageMode>(qBound(0, saved, maxMode));
    applyTranslator();
}

void LanguageManager::updateResolvedMode()
{
    if (m_mode != LanguageMode::System) {
        m_resolvedMode = m_mode;
        return;
    }

    const QLocale sysLocale = QLocale::system();

    // 1. Check user's ordered preferred UI languages from the OS
    const QStringList uiLangs = sysLocale.uiLanguages();
    for (const QString &uiTag : uiLangs) {
        const QString subtag = extractPrimarySubtag(uiTag);
        if (const LanguageDescriptor *desc = descriptorForCode(subtag)) {
            if (desc->mode != LanguageMode::System) {
                m_resolvedMode = desc->mode;
                return;
            }
        }
    }

    // 2. Check primary QLocale::Language enum
    const auto &langs = availableLanguages();
    for (const LanguageDescriptor &desc : langs) {
        if (desc.mode != LanguageMode::System && desc.qtLanguage == sysLocale.language()) {
            m_resolvedMode = desc.mode;
            return;
        }
    }

    // 3. Check locale name prefix (e.g. "de_DE", "nl_NL", "nl_BE")
    const QString nameSubtag = extractPrimarySubtag(sysLocale.name());
    if (const LanguageDescriptor *desc = descriptorForCode(nameSubtag)) {
        if (desc->mode != LanguageMode::System) {
            m_resolvedMode = desc->mode;
            return;
        }
    }

    m_resolvedMode = LanguageMode::English;
}

LanguageMode LanguageManager::resolvedLanguageMode() const
{
    return m_resolvedMode;
}

QString LanguageManager::activeLanguageCode() const
{
    const LanguageMode resolved = resolvedLanguageMode();
    if (const LanguageDescriptor *desc = descriptorForMode(resolved))
        return desc->isoCode;
    return QStringLiteral("en");
}

QLocale LanguageManager::activeLocale() const
{
    const QLocale sysLocale = QLocale::system();
    if (m_mode == LanguageMode::System)
        return sysLocale;

    const LanguageMode resolved = resolvedLanguageMode();
    if (const LanguageDescriptor *desc = descriptorForMode(resolved)) {
        if (!desc->defaultLocaleName.isEmpty())
            return QLocale(desc->defaultLocaleName);
    }
    return sysLocale;
}

QString LanguageManager::languageDisplayName(LanguageMode mode) const
{
    if (const LanguageDescriptor *desc = descriptorForMode(mode))
        return translate(desc->displayNameKey);
    return QString();
}

void LanguageManager::setLanguageMode(LanguageMode mode)
{
    if (m_mode == mode)
        return;

    m_mode = mode;
    QSettings settings;
    settings.setValue(QStringLiteral("Appearance/languageMode"), int(m_mode));
    if (const LanguageDescriptor *desc = descriptorForMode(m_mode))
        settings.setValue(QStringLiteral("Appearance/languageCode"), desc->isoCode);
    settings.sync();

    applyTranslator();
    emit languageChanged();
}

bool LanguageManager::tryTranslate(const char *sourceText, QString &out) const
{
    if (!sourceText || !*sourceText)
        return false;

    const LanguageMode resolved = m_resolvedMode;
    if (resolved == LanguageMode::English)
        return false;

    const QByteArray key(sourceText);

    if (const LanguageDescriptor *desc = descriptorForMode(resolved)) {
        // 1. Check optional external JSON overrides for this language code first
        const auto extIt = m_externalOverrides.constFind(desc->isoCode);
        if (extIt != m_externalOverrides.constEnd()) {
            const auto strIt = extIt->constFind(key);
            if (strIt != extIt->constEnd()) {
                out = strIt.value();
                return true;
            }
        }

        // 2. Look up in the compiled modular language catalog
        if (desc->catalogProvider) {
            const TranslationMap &catalog = desc->catalogProvider();
            const auto it = catalog.constFind(key);
            if (it != catalog.constEnd()) {
                out = it.value();
                return true;
            }
        }
    }

    return false;
}

QString LanguageManager::translate(const char *sourceText) const
{
    if (!sourceText)
        return QString();

    QString out;
    if (tryTranslate(sourceText, out))
        return out;

    return QString::fromUtf8(sourceText);
}

void LanguageManager::applyTranslator()
{
    updateResolvedMode();
    QLocale::setDefault(activeLocale());

    if (!qApp)
        return;

    qApp->removeTranslator(m_translator);
    if (m_resolvedMode != LanguageMode::English) {
        qApp->installTranslator(m_translator);
    }
}

void LanguageManager::loadExternalOverrides()
{
    m_externalOverrides.clear();

    QStringList searchDirs;
    const QString genericDataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!genericDataDir.isEmpty())
        searchDirs << (genericDataDir + QStringLiteral("/OpenIPScanner/translations"));

    const auto &langs = availableLanguages();
    for (const QString &dirPath : searchDirs) {
        const QDir dir(dirPath);
        if (!dir.exists())
            continue;

        for (const LanguageDescriptor &desc : langs) {
            if (desc.mode == LanguageMode::System || desc.mode == LanguageMode::English)
                continue;
            const QString filePath = dir.filePath(desc.isoCode + QStringLiteral(".json"));
            QFile f(filePath);
            if (!f.exists() || f.size() > 2 * 1024 * 1024)
                continue;
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;

            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (!doc.isObject())
                continue;

            TranslationMap &overrideMap = m_externalOverrides[desc.isoCode];
            const QJsonObject obj = doc.object();
            for (auto it = obj.begin(); it != obj.end(); ++it) {
                if (it.value().isString())
                    overrideMap.insert(it.key().toUtf8(), it.value().toString());
            }
        }
    }
}
