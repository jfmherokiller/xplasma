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
    Adjustments adjustments;
    std::optional<Adjustments> preview;         // while Properties edits them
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
        const auto theme = Theme::adjusted(l.base, l.adjustments);
        look->system = ClassicScheme::fromSysMetrics(*theme);
        look->renderer = std::make_shared<const Renderer>(theme);
    }
    look->layout = decorationLayout(look->system.metrics, look->renderer.get());
    return look;
}

} // namespace

const Look::Cached &Look::cached(const PartRef &ref, QSize size, bool button) const
{
    const QString key = QStringLiteral("%1|%2|%3|%4|%5x%6|%7")
                            .arg(ref.sub, ref.cls)
                            .arg(ref.part)
                            .arg(ref.state)
                            .arg(size.width())
                            .arg(size.height())
                            .arg(button);
    if (const auto it = m_art.constFind(key); it != m_art.cend())
        return *it;
    // (Bounded: resizing a window draws its sides at every height it
    // passes through; those needn't all be kept.)
    if (m_art.size() >= 512)
        m_art.clear();
    Cached c;
    c.image = button ? renderer->overflowing(ref, size, &c.origin) : renderer->background(ref, size);
    return *m_art.insert(key, c);
}

QImage Look::art(const PartRef &ref, QSize size) const
{
    return cached(ref, size, false).image;
}

QImage Look::buttonArt(const PartRef &ref, QSize size, QPoint *origin) const
{
    const Cached &c = cached(ref, size, true);
    *origin = c.origin;
    return c.image;
}

std::shared_ptr<const Look> currentLook()
{
    // (xplasmarc names a frozen copy -- a new look is a new path -- so the
    // path and variant are what's compared.)
    Loaded &l = loaded();
    const auto now = configuredTheme();
    const Adjustments adjustments = l.preview.value_or(configuredAdjustments());
    if (!l.look || now != l.theme) {
        l.theme = now;
        l.adjustments = adjustments;
        loadTheme(l);
        l.look = build(l);
    } else if (adjustments != l.adjustments) {
        l.adjustments = adjustments;
        l.look = build(l);
    }
    return l.look;
}

LookEvents::LookEvents()
{
    QDBusConnection::sessionBus().connect(QString(), QStringLiteral("/fyi/hotsocket/xplasma/Look"),
                                          QStringLiteral("fyi.hotsocket.xplasma.Look"), QStringLiteral("Preview"),
                                          this, SLOT(previewLook(QVariantMap)));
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

void LookEvents::previewLook(const QVariantMap &adjustments)
{
    loaded().preview = Adjustments::fromMap(adjustments);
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
