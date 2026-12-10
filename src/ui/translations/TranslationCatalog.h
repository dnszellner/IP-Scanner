// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

using TranslationMap = QHash<QByteArray, QString>;

namespace Translations {

const TranslationMap &germanCatalog();
const TranslationMap &dutchCatalog();

} // namespace Translations
