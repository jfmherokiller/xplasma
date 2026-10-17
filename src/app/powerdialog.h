// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "app/look.h"
#include <QJsonObject>

namespace xpl {
// XP's msgina dialog art, extracted from the user's media, plus the current
// visual style's Cancel button. No Windows artwork ships in the package.
QJsonObject writePowerDialog(const Look &look, const QString &directory, QString *error = nullptr);
}
