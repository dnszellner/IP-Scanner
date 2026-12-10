// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"

#include <QString>
#include <QVector>

class Exporter
{
public:
    static bool exportCsv(const QString &filePath, const QVector<HostInfo> &hosts);
    static bool exportHtml(const QString &filePath, const QVector<HostInfo> &hosts);
    static bool exportXml(const QString &filePath, const QVector<HostInfo> &hosts);
    static bool exportJson(const QString &filePath, const QVector<HostInfo> &hosts);
};
