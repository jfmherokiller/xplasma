// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration/look.h"

#include "core/config.h"
#include "core/schema.h"
#include "core/theme.h"

#include <QDBusConnection>
#include <QFileInfo>

#include <optional>

namespace xpl::decoration {

namespace {

// What's loaded, shared by every window: the style untinted, so a new tint
// is a new wrapping of it, nothing read again.
struct Loaded
{
    std::pair<QString, QString> theme;          // (path, variant)
    std::optional<ClassicScheme> scheme;        // Windows Classic's
    std::shared_ptr<const Theme> base;          // a visual style's
    Tint tint;
    std::optional<Tint> preview;                // while Properties' sliders move
    std::shared_ptr<const Look> look;
};

Loaded &loaded()
{
    static Loaded l;
    return l;
}

void loadTheme(Loaded &l)
{
    const auto &[path, variant] = l.theme;
    l.scheme.reset();
    l.base.reset();
    if (path.endsWith(QLatin1String(".theme"), Qt::CaseInsensitive)) {
        l.scheme = loadScheme(path);
    } else if (!path.isEmpty()) {
        QString error;
        l.base = Theme::load(path, variant, &error);
        if (!l.base)
            qWarning("XPlasma decoration: can't load %s (%s); drawing classic", qPrintable(path), qPrintable(error));
    }
}

std::shared_ptr<const Look> build(const Loaded &l)
{
    auto look = std::make_shared<Look>();
    if (l.scheme) {
        look->system = *l.scheme;
    } else if (l.base) {
        const auto theme = Theme::tinted(l.base, l.tint);
        look->system = ClassicScheme::fromSysMetrics(*theme);
        look->renderer = std::make_shared<const Renderer>(theme);
    }
    look->layout = decorationLayout(look->system.metrics, look->classic());
    return look;
}

} // namespace

std::shared_ptr<const Look> currentLook()
{
    // (xplasmarc names a frozen copy -- a new look is a new path -- so the
    // path and variant are what's compared.)
    Loaded &l = loaded();
    const auto now = configuredTheme();
    const Tint tint = l.preview.value_or(configuredTint());
    if (!l.look || now != l.theme) {
        l.theme = now;
        l.tint = tint;
        loadTheme(l);
        l.look = build(l);
    } else if (tint != l.tint) {
        l.tint = tint;
        l.look = build(l);
    }
    return l.look;
}

LookEvents::LookEvents()
{
    QDBusConnection::sessionBus().connect(QString(), QStringLiteral("/fyi/hotsocket/xplasma/Look"),
                                          QStringLiteral("fyi.hotsocket.xplasma.Look"), QStringLiteral("TintPreview"),
                                          this, SLOT(previewTint(double, double, double)));
}

LookEvents *LookEvents::instance()
{
    static LookEvents *events = new LookEvents;   // (KWin's lifetime: never deleted)
    return events;
}

void LookEvents::endPreview()
{
    loaded().preview.reset();
}

void LookEvents::previewTint(double hue, double chroma, double lightness)
{
    Tint t;
    t.hue = std::clamp(hue, -180.0, 180.0);
    t.chroma = std::clamp(chroma, 0.0, 2.0);
    t.lightness = std::clamp(lightness, -50.0, 50.0);
    loaded().preview = t;
    Q_EMIT changed();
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
