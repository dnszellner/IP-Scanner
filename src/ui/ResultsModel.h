// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QAbstractItemModel>
#include <QHash>
#include <QVector>

enum class ModelItemType { Host, Service, Share, ShareGroup };

class ResultsModel : public QAbstractItemModel
{
    Q_OBJECT
public:
    enum Column {
        ColStatus = 0,
        ColName = 1,
        ColIp = 2,
        ColManufacturer = 3,
        ColMac = 4,
        ColIpv6 = 5,
        ColComments = 6,
        ColCount = 7
    };

    enum CustomRole {
        RawIpRole = Qt::UserRole + 1,
        ItemTypeRole = Qt::UserRole + 2,
        HostInfoRole = Qt::UserRole + 3,
        ServicePortRole = Qt::UserRole + 4,
        ShareNameRole = Qt::UserRole + 5,
        IsAliveRole = Qt::UserRole + 6,
        ShareListRole = Qt::UserRole + 7,
        ShareProtocolRole = Qt::UserRole + 8
    };

    explicit ResultsModel(QObject *parent = nullptr);
    ~ResultsModel() override;

    // QAbstractItemModel interface
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    // Mutators
    void addOrUpdateHost(const HostInfo &host);
    bool updateHostComment(quint32 ip, const QString &comment);
    void setHosts(const QVector<HostInfo> &hosts);
    void clear();

    QVector<HostInfo> allHosts() const;
    HostInfo hostAt(const QModelIndex &idx) const;
    const HostInfo *hostPointerAt(const QModelIndex &idx) const;
    bool containsHost(quint32 ip) const { return m_ipToIndex.contains(ip); }
    int rowForIp(quint32 ip) const { return m_ipToIndex.value(ip, -1); }
    int hostCount() const { return m_hosts.size(); }
    int aliveCount() const { return m_aliveCount; }

    static QString formatDeadStatus(const QDateTime &lastSeen);

    void retranslate();

private:
    QVector<HostInfo> m_hosts;
    QHash<quint32, int> m_ipToIndex;
    int m_aliveCount = 0;
};
