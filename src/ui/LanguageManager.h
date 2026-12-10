// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "translations/TranslationCatalog.h"

#include <QHash>
#include <QLocale>
#include <QObject>
#include <QString>
#include <QTranslator>
#include <QVector>

enum class LanguageMode {
    System = 0,
    English = 1,
    German = 2,
    Dutch = 3
};

struct LanguageDescriptor {
    LanguageMode mode = LanguageMode::System;
    QString isoCode;
    QString defaultLocaleName;
    QLocale::Language qtLanguage = QLocale::AnyLanguage;
    const char *displayNameKey = "";
    const TranslationMap &(*catalogProvider)() = nullptr;
};

class LanguageManager : public QObject
{
    Q_OBJECT
public:
    static LanguageManager &instance();

    void initialize();

    LanguageMode languageMode() const { return m_mode; }
    void setLanguageMode(LanguageMode mode);

    LanguageMode resolvedLanguageMode() const;
    QString activeLanguageCode() const;
    QLocale activeLocale() const;

    const QVector<LanguageDescriptor> &availableLanguages() const;
    QString languageDisplayName(LanguageMode mode) const;

    bool isGermanActive() const { return resolvedLanguageMode() == LanguageMode::German; }
    bool isDutchActive() const { return resolvedLanguageMode() == LanguageMode::Dutch; }

    QString translate(const char *sourceText) const;
    bool tryTranslate(const char *sourceText, QString &out) const;

signals:
    void languageChanged();

private:
    explicit LanguageManager(QObject *parent = nullptr);
    void applyTranslator();
    void updateResolvedMode();
    void loadExternalOverrides();
    const LanguageDescriptor *descriptorForMode(LanguageMode mode) const;
    const LanguageDescriptor *descriptorForCode(const QString &isoCode) const;

    LanguageMode m_mode = LanguageMode::System;
    LanguageMode m_resolvedMode = LanguageMode::English;
    QTranslator *m_translator = nullptr;
    QHash<QString, TranslationMap> m_externalOverrides;
};
