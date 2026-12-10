// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QReadWriteLock>
#include <QString>

class OuiDatabase
{
public:
    static OuiDatabase &instance();

    /// Look up manufacturer by MAC address (e.g. "00:11:22:33:44:55" or "001122")
    QString lookup(const QString &mac) const;

    /// Load an external OUI database file (manuf / oui.txt)
    bool loadExternalFile(const QString &filePath);

    /// Total number of prefixes in database
    int count() const;

private:
    OuiDatabase();
    void loadEmbeddedDefaults();

    mutable QReadWriteLock m_lock;
    QHash<quint32, QString> m_prefixes; // 24-bit OUI prefix -> Vendor Name
};
