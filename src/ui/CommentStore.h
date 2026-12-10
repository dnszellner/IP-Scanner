// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QHash>
#include <QObject>
#include <QVector>

class CommentStore : public QObject
{
    Q_OBJECT
public:
    static CommentStore &instance();

    QString getComment(const QString &key) const;
    void setComment(const QString &key, const QString &comment, bool persist = true);

    bool isFavorite(quint32 ip) const;
    QVector<HostInfo> favorites() const;
    void saveFavoriteHost(const HostInfo &host, bool persist = true);
    void removeFavoriteHost(quint32 ip);

    QVector<HostInfo> cachedHosts() const;
    void setCachedHosts(const QVector<HostInfo> &hosts);
    void clearCachedHosts();

    void save();
    void load();

signals:
    void dataChanged();

private:
    CommentStore();

    QHash<QString, QString> m_comments; // key (IP or MAC) -> comment
    QHash<quint32, HostInfo> m_favorites; // IP -> HostInfo
    QVector<HostInfo> m_cachedHosts;
};
