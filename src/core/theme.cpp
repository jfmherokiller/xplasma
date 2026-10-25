// SPDX-License-Identifier: GPL-3.0-or-later
#include "theme.h"

#include <QFile>

namespace xpl {
namespace {

QStringList utf16List(const QByteArray &data)
{
    const QString text = QString::fromUtf16(reinterpret_cast<const char16_t *>(data.constData()), int(data.size() / 2));
    QStringList out;
    for (const QString &s : text.split(QChar(0)))
        if (!s.isEmpty())
            out.append(s);
    return out;
}

} // namespace

std::shared_ptr<const Theme> Theme::load(const QString &path, const QString &variant, QString *error)
{
    QFile file(path);
    // Read into memory, never map: the file may be replaced while we run.
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return nullptr;
    }
    return fromData(file.readAll(), variant, error);
}

std::shared_ptr<const Theme> Theme::fromData(const QByteArray &file, const QString &variant, QString *error)
{
    const auto pe = PeResources::parse(file, error);
    if (!pe)
        return nullptr;
    std::shared_ptr<Theme> theme(new Theme);
    QHash<QString, QByteArray> inis;
    for (const Resource &r : pe->all()) {
        const QString type = r.type.toUpper();
        if (type == QLatin1String("TEXTFILE")) {
            inis.insert(r.name.toUpper(), r.data);
        } else if (type == QLatin1String("2")) {
            theme->m_bitmapData.insert(r.name.toUpper(), r.data);
        } else if (type == QLatin1String("COLORNAMES")) {
            theme->m_variants.colourNames = utf16List(r.data);
        } else if (type == QLatin1String("SIZENAMES")) {
            theme->m_variants.sizeNames = utf16List(r.data);
        } else if (type == QLatin1String("FILERESNAMES")) {
            for (const QString &name : utf16List(r.data))
                theme->m_variants.fileNames.append(name.toUpper());
        }
    }
    if (inis.isEmpty()) {
        if (error)
            *error = QStringLiteral("no TEXTFILE resources: not a classic (XP-era) visual style");
        return nullptr;
    }
    theme->m_variants.iniNames = inis.keys();
    theme->m_variants.iniNames.sort();
    if (inis.contains(QStringLiteral("THEMES_INI")))
        theme->m_variants.themesIni = decodeText(inis.value(QStringLiteral("THEMES_INI")));

    QString chosen = variant.toUpper();
    if (chosen.isEmpty()) {
        // XP's default: the first colour at the first size, FILERESNAMES[0];
        // then any NORMAL* variant; then the largest INI (layout dwarfs
        // THEMES_INI). Same order as msstyles_parse.MsStyle.load.
        for (const QString &n : theme->m_variants.fileNames) {
            if (inis.contains(n)) {
                chosen = n;
                break;
            }
        }
        if (chosen.isEmpty()) {
            for (const QString &n : theme->m_variants.iniNames) {
                if (n.startsWith(QLatin1String("NORMAL"))) {
                    chosen = n;
                    break;
                }
            }
        }
        if (chosen.isEmpty()) {
            qsizetype largest = -1;
            for (auto it = inis.cbegin(); it != inis.cend(); ++it) {
                if (it.value().size() > largest) {
                    largest = it.value().size();
                    chosen = it.key();
                }
            }
        }
    }
    if (!inis.contains(chosen)) {
        if (error)
            *error = QStringLiteral("no layout INI named %1").arg(chosen);
        return nullptr;
    }
    theme->m_variant = chosen;
    theme->m_ini = Ini::parse(inis.value(chosen));
    return theme;
}

namespace {

bool isColourKey(const QString &property)
{
    return property == QLatin1String("transparentcolor") || property == QLatin1String("glyphtransparentcolor");
}

bool isImageProperty(const QString &property)
{
    return property.startsWith(QLatin1String("imagefile")) || property == QLatin1String("glyphimagefile");
}

// An "R G B" value: three numbers and nothing else (not a font's "Tahoma, 8").
std::optional<QRgb> colourValue(const QString &value)
{
    QList<int> n;
    QString digits;
    const QString text = value + QLatin1Char(' ');
    for (const QChar c : text) {
        if (c.isDigit()) {
            digits += c;
        } else if (c.isLetter()) {
            return std::nullopt;
        } else if (!digits.isEmpty()) {
            n.append(digits.toInt());
            digits.clear();
        }
    }
    if (n.size() != 3)
        return std::nullopt;
    return qRgb(qBound(0, n[0], 255), qBound(0, n[1], 255), qBound(0, n[2], 255));
}

} // namespace

std::shared_ptr<const Theme> Theme::tinted(const std::shared_ptr<const Theme> &base, const TintSpec &spec)
{
    if (!base || spec.isIdentity())
        return base;
    std::shared_ptr<Theme> theme(new Theme);
    theme->m_variants = base->m_variants;
    theme->m_variant = base->m_variant;
    theme->m_bitmapData = base->m_bitmapData;   // (implicitly shared)
    theme->m_spec = spec;
    // One mapping per distinct tint (each memoises its colours).
    QHash<QString, std::shared_ptr<const Tinter>> tinters;
    auto tinterFor = [&](const Tint &t) -> std::shared_ptr<const Tinter> {
        if (t.isIdentity())
            return nullptr;
        auto &slot = tinters[t.toString()];
        if (!slot)
            slot = std::make_shared<Tinter>(t);
        return slot;
    };
    theme->m_otherBitmaps = tinterFor(spec.forSection(u"", u"", u"", u"").first);
    QHash<QString, int> bitmapScore;   // resource -> how specifically its tint was chosen
    QHash<SectionKey, Properties> sections = base->m_ini.sections();
    for (auto it = sections.begin(); it != sections.end(); ++it) {
        const SectionKey &key = it.key();
        const bool sysMetrics = key.cls == QLatin1String("sysmetrics");
        const auto [sectionTint, sectionScore] = spec.forSection(key.sub, key.cls, key.part, key.state);
        for (auto p = it.value().begin(); p != it.value().end(); ++p) {
            if (isColourKey(p.key())) {
                if (const auto c = colourValue(p.value()))
                    theme->m_colourKeys.insert(*c & 0x00ffffffu);
            } else if (isImageProperty(p.key())) {
                // (A bitmap two sections draw with: the more specific one's tint.)
                const QString name = resourceName(p.value());
                if (sectionScore > bitmapScore.value(name, -2)) {
                    bitmapScore.insert(name, sectionScore);
                    theme->m_bitmapTints.insert(name, tinterFor(sectionTint));
                }
            } else if (sysMetrics || p.key().endsWith(QLatin1String("color"))) {
                // ([SysMetrics] colours one by one: "sysmetrics.activecaption".)
                const Tint t = sysMetrics ? spec.forSection(u"", key.cls, p.key(), u"").first : sectionTint;
                if (const auto c = colourValue(p.value()); c && !t.isIdentity()) {
                    const QRgb out = tinterFor(t)->apply(*c);
                    p.value() = QStringLiteral("%1 %2 %3").arg(qRed(out)).arg(qGreen(out)).arg(qBlue(out));
                }
            }
        }
    }
    // (Magenta keys a part even where no TransparentColor says so: the default.)
    theme->m_colourKeys.insert(0x00ff00ffu);
    theme->m_ini = Ini::fromSections(std::move(sections));
    return theme;
}

QString Theme::resourceName(const QString &imageFile)
{
    QString out = imageFile.toUpper();
    for (QChar &c : out) {
        const ushort u = c.unicode();
        if (!((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9')))
            c = QLatin1Char('_');
    }
    return out;
}

QStringList Theme::bitmapNames() const
{
    QStringList names = m_bitmapData.keys();
    names.sort();
    return names;
}

Dib Theme::bitmap(const QString &imageFile) const
{
    const QString key = resourceName(imageFile);
    QMutexLocker lock(&m_cacheLock);
    auto cached = m_bitmaps.constFind(key);
    if (cached != m_bitmaps.cend())
        return cached.value();
    Dib dib = decodeDib(m_bitmapData.value(key));
    if (!m_spec.rules.isEmpty()) {
        const auto named = m_bitmapTints.constFind(key);
        if (const auto &tinter = named != m_bitmapTints.cend() ? named.value() : m_otherBitmaps)
            tinter->apply(dib.image, m_colourKeys);
    }
    m_bitmaps.insert(key, dib);
    return dib;
}

} // namespace xpl
