// SPDX-License-Identifier: GPL-3.0-or-later
#include "CommentStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

CommentStore &CommentStore::instance()
{
    static CommentStore s_instance;
    return s_instance;
}

CommentStore::CommentStore()
{
    load();
}

static QString storageFilePath()
{
    const QString genericData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString dir = !genericData.isEmpty()
        ? (genericData + QStringLiteral("/OpenIPScanner"))
        : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    const QString targetPath = dir + QStringLiteral("/user_data.json");
    if (!QFile::exists(targetPath)) {
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        const QStringList legacyCandidates = {
            appData + QStringLiteral("/user_data.json"),
            genericData + QStringLiteral("/Open IP Scanner Contributors/OpenIPScanner/user_data.json"),
            genericData + QStringLiteral("/OpenIPScanner/OpenIPScanner/user_data.json")
        };
        for (const QString &legacy : legacyCandidates) {
            if (legacy != targetPath && QFile::exists(legacy)) {
                if (QFile::copy(legacy, targetPath)) {
                    QFile::setPermissions(targetPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
                }
                break;
            }
        }
    }
    return targetPath;
}

QString CommentStore::getComment(const QString &key) const
{
    return m_comments.value(key);
}

void CommentStore::setComment(const QString &key, const QString &comment, bool persist)
{
    const QString safeKey = sanitizeNetworkText(key, 64);
    const QString safeComment = sanitizeNetworkText(comment, 512);
    if (safeKey.isEmpty())
        return;

    if (safeComment.isEmpty())
        m_comments.remove(safeKey);
    else
        m_comments.insert(safeKey, safeComment);
    if (persist)
        save();
    emit dataChanged();
}

bool CommentStore::isFavorite(quint32 ip) const
{
    return m_favorites.contains(ip);
}

void CommentStore::saveFavoriteHost(const HostInfo &host, bool persist)
{
    m_favorites.insert(host.ip, host);
    if (persist)
        save();
    emit dataChanged();
}

void CommentStore::removeFavoriteHost(quint32 ip)
{
    m_favorites.remove(ip);
    save();
    emit dataChanged();
}

QVector<HostInfo> CommentStore::favorites() const
{
    QVector<HostInfo> list;
    list.reserve(m_favorites.size());
    for (const HostInfo &h : m_favorites)
        list.append(h);
    return list;
}

QVector<HostInfo> CommentStore::cachedHosts() const
{
    return m_cachedHosts;
}

void CommentStore::setCachedHosts(const QVector<HostInfo> &hosts)
{
    m_cachedHosts.clear();
    const int maxCached = qMin<int>(hosts.size(), 4096);
    m_cachedHosts.reserve(maxCached);
    for (int i = 0; i < maxCached; ++i) {
        if (hosts.at(i).ip != 0)
            m_cachedHosts.append(hosts.at(i));
    }
    save();
}

void CommentStore::clearCachedHosts()
{
    m_cachedHosts.clear();
    save();
}

void CommentStore::save()
{
    QJsonObject root;

    // Comments
    QJsonObject commentsObj;
    for (auto it = m_comments.constBegin(); it != m_comments.constEnd(); ++it) {
        commentsObj.insert(it.key(), it.value());
    }
    root.insert(QStringLiteral("comments"), commentsObj);

    // Favorites
    QJsonArray favArray;
    for (const HostInfo &h : m_favorites) {
        favArray.append(h.toJson());
    }
    root.insert(QStringLiteral("favorites"), favArray);

    // Cached device list
    QJsonArray cachedArray;
    for (const HostInfo &h : m_cachedHosts) {
        cachedArray.append(h.toJson());
    }
    root.insert(QStringLiteral("cachedHosts"), cachedArray);

    QSaveFile file(storageFilePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        file.commit();
    }
}

void CommentStore::load()
{
    QFile file(storageFilePath());
    if (!file.exists() || file.size() > 10 * 1024 * 1024)
        return;
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(file.read(10 * 1024 * 1024));
    if (!doc.isObject())
        return;

    const QJsonObject root = doc.object();

    m_comments.clear();
    const QJsonObject commentsObj = root.value(QStringLiteral("comments")).toObject();
    for (auto it = commentsObj.constBegin(); it != commentsObj.constEnd(); ++it) {
        if (m_comments.size() >= 10000)
            break;
        const QString k = sanitizeNetworkText(it.key(), 64);
        const QString v = sanitizeNetworkText(it.value().toString(), 512);
        if (!k.isEmpty() && !v.isEmpty())
            m_comments.insert(k, v);
    }

    m_favorites.clear();
    const QJsonArray favArray = root.value(QStringLiteral("favorites")).toArray();
    const int maxFavs = qMin<int>(favArray.size(), 4096);
    for (int i = 0; i < maxFavs; ++i) {
        const HostInfo h = HostInfo::fromJson(favArray.at(i).toObject());
        if (h.ip != 0)
            m_favorites.insert(h.ip, h);
    }

    m_cachedHosts.clear();
    const QJsonArray cachedArray = root.value(QStringLiteral("cachedHosts")).toArray();
    const int maxCached = qMin<int>(cachedArray.size(), 4096);
    m_cachedHosts.reserve(maxCached);
    for (int i = 0; i < maxCached; ++i) {
        const HostInfo h = HostInfo::fromJson(cachedArray.at(i).toObject());
        if (h.ip != 0)
            m_cachedHosts.append(h);
    }
}
