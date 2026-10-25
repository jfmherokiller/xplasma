// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// What a visual style is drawn with beyond its own file: a tint (tint.h) and
// property overrides -- any property of any section of its INI replaced, by
// data, so the plugins draw what XPlasma Properties' Advanced Appearance asks
// without knowing anything of it ("sysmetrics": {"captionbarheight": "25",
// "captionfont": "Tahoma, 9, Bold", "window": "255 255 224"}). Both live in
// xplasmarc (Tint=, Overrides=) and travel in the live preview signal, a map
// whose keys a later build may add to (those it doesn't know are passed over).

#include "core/tint.h"

#include <QHash>
#include <QString>
#include <QVariantMap>

#include <optional>

namespace xpl {

// Section selector (the INI's own syntax: "sysmetrics", "window.caption(active)",
// "start::button") -> property -> value, as the INI would hold it.
class Overrides
{
public:
    static std::optional<Overrides> parse(const QString &json);   // empty text: none
    QString toJson() const;
    bool isEmpty() const;

    QString value(const QString &section, const QString &property) const;
    void set(const QString &section, const QString &property, const QString &value);   // empty value: removed

    QHash<QString, QHash<QString, QString>> sections;   // lower-case keys
    bool operator==(const Overrides &o) const { return sections == o.sections; }
    bool operator!=(const Overrides &o) const { return !(*this == o); }
};

struct Adjustments
{
    TintSpec tint;
    Overrides overrides;

    bool isIdentity() const { return tint.isIdentity() && overrides.isEmpty(); }
    bool operator==(const Adjustments &o) const { return tint == o.tint && overrides == o.overrides; }
    bool operator!=(const Adjustments &o) const { return !(*this == o); }

    // The live preview signal's map: {"tint": TintSpec text, "overrides": JSON}.
    QVariantMap toMap() const;
    static Adjustments fromMap(const QVariantMap &map);
};

} // namespace xpl
