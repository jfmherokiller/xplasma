// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration/look.h"

#include "core/config.h"
#include "core/schema.h"
#include "core/theme.h"

#include <QFileInfo>

namespace xpl::decoration {

namespace {

std::shared_ptr<const Look> load(const QString &path, const QString &variant)
{
    auto look = std::make_shared<Look>();
    if (path.endsWith(QLatin1String(".theme"), Qt::CaseInsensitive)) {
        if (auto scheme = loadScheme(path))
            look->system = *scheme;
    } else if (!path.isEmpty()) {
        QString error;
        if (auto theme = Theme::load(path, variant, &error)) {
            look->system = ClassicScheme::fromSysMetrics(*theme);
            look->renderer = std::make_shared<const Renderer>(theme);
        } else {
            qWarning("XPlasma decoration: can't load %s (%s); drawing classic", qPrintable(path), qPrintable(error));
        }
    }
    look->layout = decorationLayout(look->system.metrics, look->classic());
    return look;
}

} // namespace

std::shared_ptr<const Look> currentLook()
{
    // (xplasmarc names a frozen copy -- a new look is a new path -- so the
    // path and variant are what's compared.)
    static std::pair<QString, QString> loaded;
    static std::shared_ptr<const Look> look;
    const auto now = configuredTheme();
    if (!look || now != loaded) {
        loaded = now;
        look = load(now.first, now.second);
    }
    return look;
}

TextShadow textShadow(const Look &look, bool active)
{
    TextShadow s;
    if (!look.renderer)
        return s;
    const PartRef caption{QStringLiteral("window"), schema::partId(u"window", u"caption"), active ? 1 : 2, {}};
    const Renderer &r = *look.renderer;
    if (r.property(caption, u"textshadowtype").value_or(QString()).compare(QLatin1String("single"), Qt::CaseInsensitive) != 0)
        return s;
    QRgb c = qRgb(0, 0, 0);
    parseColour(r.property(caption, u"textshadowcolor").value_or(QString()), &c);
    s.colour = QColor(c);
    const QStringList xy = r.property(caption, u"textshadowoffset").value_or(QStringLiteral("1, 1")).split(QLatin1Char(','));
    s.offset = QPoint(xy.value(0).trimmed().toInt(), xy.value(1, xy.value(0)).trimmed().toInt());
    return s;
}

} // namespace xpl::decoration
