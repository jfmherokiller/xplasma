// SPDX-License-Identifier: GPL-3.0-or-later
#include "adjust.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace xpl {

std::optional<Overrides> Overrides::parse(const QString &json)
{
    Overrides o;
    if (json.trimmed().isEmpty())
        return o;
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;
    const QJsonObject root = doc.object();
    for (auto s = root.begin(); s != root.end(); ++s) {
        if (!s.value().isObject())
            continue;   // (a form a later build may use)
        const QJsonObject props = s.value().toObject();
        for (auto p = props.begin(); p != props.end(); ++p)
            if (p.value().isString() && !p.value().toString().isEmpty())
                o.sections[s.key().toLower()][p.key().toLower()] = p.value().toString();
    }
    return o;
}

QString Overrides::toJson() const
{
    if (isEmpty())
        return QString();
    QJsonObject root;
    for (auto s = sections.cbegin(); s != sections.cend(); ++s) {
        QJsonObject props;
        for (auto p = s.value().cbegin(); p != s.value().cend(); ++p)
            props.insert(p.key(), p.value());
        if (!props.isEmpty())
            root.insert(s.key(), props);
    }
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

bool Overrides::isEmpty() const
{
    for (const auto &props : sections)
        if (!props.isEmpty())
            return false;
    return true;
}

QString Overrides::value(const QString &section, const QString &property) const
{
    return sections.value(section.toLower()).value(property.toLower());
}

void Overrides::set(const QString &section, const QString &property, const QString &value)
{
    if (value.isEmpty()) {
        auto it = sections.find(section.toLower());
        if (it != sections.end()) {
            it->remove(property.toLower());
            if (it->isEmpty())
                sections.erase(it);
        }
        return;
    }
    sections[section.toLower()][property.toLower()] = value;
}

QVariantMap Adjustments::toMap() const
{
    return {{QStringLiteral("tint"), tint.toString()}, {QStringLiteral("overrides"), overrides.toJson()}};
}

Adjustments Adjustments::fromMap(const QVariantMap &map)
{
    Adjustments a;
    a.tint = TintSpec::parse(map.value(QStringLiteral("tint")).toString()).value_or(TintSpec());
    a.overrides = Overrides::parse(map.value(QStringLiteral("overrides")).toString()).value_or(Overrides());
    return a;
}

} // namespace xpl
