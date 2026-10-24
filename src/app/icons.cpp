// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/icons.h"

#include "app/media.h"
#include "app/package.h"
#include "app/paths.h"
#include "app/project.h"
#include "app/state.h"
#include "core/icons.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QPainter>
#include <QRegularExpression>
#include <QSettings>
#include <QThreadPool>

#include <memory>
#include <optional>

namespace xpl {

namespace {

// XP resource -> freedesktop names, one row per icon, by resource id as the
// catalogue verified them (ids, not icon indexes). Nothing of today's
// application branding is replaced.
struct Mapping
{
    const char *file;
    int group;
    const char *context;
    const char *names;
};
const Mapping kMap[] = {
    {"shell32.dll", 4, "Places", "folder inode-directory folder-yellow"},
    {"shell32.dll", 5, "Places", "folder-open"},
    {"shell32.dll", 37, "Places", "folder-programs"},
    {"shell32.dll", 21, "Places", "folder-recent-files"},
    {"shell32.dll", 235, "Places", "user-home folder-home folder-documents"},
    {"shell32.dll", 236, "Places", "folder-pictures"},
    {"shell32.dll", 237, "Places", "folder-music"},
    {"shell32.dll", 238, "Places", "folder-videos"},
    {"shell32.dll", 35, "Places", "user-desktop folder-desktop"},
    {"shell32.dll", 257, "Places", "folder-remote folder-network"},
    {"shell32.dll", 44, "Places", "user-bookmarks favorites"},
    {"shell32.dll", 32, "Places", "user-trash user-trash-empty"},
    {"shell32.dll", 33, "Places", "user-trash-full"},
    {"shell32.dll", 16, "Devices", "computer computer-desktop"},
    {"shell32.dll", 8, "Devices", "drive-harddisk drive-harddisk-root drive-harddisk-system"},
    {"shell32.dll", 9, "Devices", "drive-network"},
    {"shell32.dll", 12, "Devices", "drive-optical media-optical"},
    {"shell32.dll", 7, "Devices", "media-floppy drive-removable-media-floppy"},
    {"shell32.dll", 306, "Devices", "drive-removable-media drive-removable-media-usb drive-harddisk-usb"},
    {"shell32.dll", 314, "Devices", "media-flash media-flash-sd"},
    {"shell32.dll", 17, "Devices", "printer printer-network"},
    {"shell32.dll", 248, "Devices", "camera-photo"},
    {"shell32.dll", 317, "Devices", "camera-video"},
    {"shell32.dll", 316, "Devices", "scanner"},
    {"shell32.dll", 302, "Devices", "media-optical-audio"},
    {"shell32.dll", 18, "Places", "network-server network-workgroup network-network"},
    {"shell32.dll", 19, "Categories", "applications-internet"},
    {"shell32.dll", 22, "Categories", "preferences-system systemsettings"},
    {"shell32.dll", 274, "Categories", "applications-system preferences-other"},
    {"shell32.dll", 270, "Categories", "applications-graphics preferences-desktop-theme"},
    {"shell32.dll", 268, "Categories", "preferences-desktop-accessibility"},
    {"shell32.dll", 269, "Categories", "system-users preferences-system-users"},
    {"shell32.dll", 250, "Categories", "preferences-desktop-display"},
    {"shell32.dll", 39, "Categories", "preferences-desktop-font"},
    {"timedate.cpl", 200, "Categories", "preferences-system-time"},
    {"mmsys.cpl", 3004, "Categories", "preferences-desktop-sound"},   // (Sounds and Audio Devices' own)   // (Date and Time's own; shell32 275 is the pie of Performance and Maintenance)
    {"shell32.dll", 4, "Applications", "system-file-manager"},
    {"shell32.dll", 152, "MimeTypes", "text-plain text-x-generic"},
    // XP's .bat icon, also for Unix shell scripts: both are command files.
    {"shell32.dll", 153, "MimeTypes", "application-x-bat application-x-shellscript text-x-script text-x-shellscript"},
    {"shell32.dll", 1, "MimeTypes", "application-x-executable application-octet-stream unknown"},
    {"shell32.dll", 224, "MimeTypes", "video-x-generic"},
    {"shell32.dll", 225, "MimeTypes", "audio-x-generic"},
    {"shell32.dll", 226, "MimeTypes", "image-x-generic"},
    {"shell32.dll", 155, "MimeTypes", "font-x-generic"},
    {"shell32.dll", 156, "MimeTypes", "application-x-font-ttf"},
    {"shell32.dll", 154, "MimeTypes", "application-x-sharedlib"},
    {"shell32.dll", 319, "Actions", "folder-new"},
    {"shell32.dll", 23, "Actions", "edit-find system-search"},
    {"shell32.dll", 160, "Actions", "system-run"},
    {"shell32.dll", 240, "Actions", "edit-delete"},
    {"shell32.dll", 133, "Actions", "edit-copy"},
    {"shell32.dll", 133, "Status", "klipper clipboard"},
    {"shell32.dll", 137, "Actions", "document-properties"},
    {"shell32.dll", 17, "Actions", "document-print"},
    {"shell32.dll", 24, "Actions", "help-contents help-browser"},
    {"user32.dll", 101, "Status", "dialog-warning"},
    {"user32.dll", 102, "Status", "dialog-question"},
    {"user32.dll", 103, "Status", "dialog-error"},
    {"user32.dll", 104, "Status", "dialog-information"},
    {"main.cpl", 100, "Devices", "input-mouse"},
    {"main.cpl", 200, "Devices", "input-keyboard"},
    {"mmsys.cpl", 4361, "Devices", "input-gaming"},
    {"mmsys.cpl", 4378, "Devices", "audio-input-microphone"},
    {"sndvol32.exe", 304, "Devices", "audio-card audio-speakers"},
    {"sndvol32.exe", 304, "Status", "audio-volume-high audio-volume-medium audio-volume-low"},
    {"sndvol32.exe", 303, "Status", "audio-volume-muted"},
    {"hotplug.dll", 100, "Status", "device-notifier"},
    // XP SP2 moved Bluetooth's art into xpsp2res.dll: the glossy glyph, with
    // its own 16px tray image. Off and blocked states inherit, rather than
    // show a disabled radio as on.
    {"xpsp2res.dll", 300, "Status", "network-bluetooth network-bluetooth-activated bluetooth-active"},
    {"xpsp2res.dll", 300, "Categories", "preferences-system-bluetooth preferences-system-bluetooth-symbolic"},
    {"xpsp2res.dll", 300, "Devices", "bluetooth"},
    {"netshell.dll", 190, "Status", "network-wired network-wired-activated network-wireless-connected network-wireless-available"},
    {"netshell.dll", 195, "Status", "network-wired-unavailable network-wireless-disconnected network-wireless-off"},
    {"netshell.dll", 196, "Status", "network-wired-activated-limited"},
    // Discover's update notifier: Automatic Updates' shields -- green with
    // nothing to do, yellow with updates waiting or a restart to finish them.
    // (XP's globe, wuauclt's, is kept for XPlasma's own updates.)
    {"wuaucpl.cpl", 3, "Status", "update-none"},
    {"wuaucpl.cpl", 4, "Status", "update-low update-medium update-high system-reboot-update"},
    // Brightness, which XP had no icon for: Power Options' monitor with a
    // moon. (Night Light's own states inherit.) 32px only -- see below.
    {"powercfg.cpl", 203, "Status", "brightness-high brightness-medium brightness-low video-display-brightness"},
};

struct Source
{
    QString file;
    int group = 0;           // an icon group, or...
    int batteryFrame = -1;   // ...batmeter.dll's image list frame
    bool charging = false;
    QString context;
};

QHash<QString, Source> mappings()
{
    QHash<QString, Source> out;
    for (const Mapping &m : kMap)
        for (const QString &name : QString::fromLatin1(m.names).split(QLatin1Char(' '))) {
            const Source s{QLatin1String(m.file), m.group, -1, false, QLatin1String(m.context)};
            out.insert(name, s);
            if (s.context == QLatin1String("Status"))
                out.insert(name + QLatin1String("-symbolic"), s);
        }
    // SP2's signal strengths (xpsp2res 2010..2015); limited stays a warning.
    for (const int level : {0, 20, 25, 40, 50, 60, 75, 80, 100})
        for (const QString &base : {QStringLiteral("network-wireless-%1").arg(level),
                                    QStringLiteral("network-wireless-connected-%1").arg(level, 2, 10, QLatin1Char('0'))})
            for (const char *suffix : {"", "-locked", "-limited"})
                for (const char *symbolic : {"", "-symbolic"}) {
                    const bool limited = QLatin1String(suffix) == QLatin1String("-limited");
                    out.insert(base + QLatin1String(suffix) + QLatin1String(symbolic),
                               {limited ? QStringLiteral("netshell.dll") : QStringLiteral("xpsp2res.dll"),
                                limited ? 196 : 2010 + (level + 10) / 20, -1, false, QStringLiteral("Status")});
                }
    // Batteries: Plasma asks by tenths, XP shows >66%, >33%, >9%, critical.
    for (int level = 0; level <= 100; level += 10) {
        const int frame = level > 66 ? 0 : level > 33 ? 1 : level > 9 ? 2 : 3;
        for (const bool charging : {false, true})
            for (const char *symbolic : {"", "-symbolic"})
                out.insert(QStringLiteral("battery-%1%2%3").arg(level, 3, 10, QLatin1Char('0')).arg(charging ? "-charging" : "").arg(QLatin1String(symbolic)),
                           {QStringLiteral("batmeter.dll"), 0, frame, charging, QStringLiteral("Status")});
    }
    const struct { const char *name; int frame; } states[] = {
        {"battery-missing", 5}, {"battery-caution", 3}, {"battery-low", 2}, {"battery-good", 1},
        {"battery-full", 0}, {"battery-empty", 3}, {"battery-unknown", 4}, {"ac-adapter", 6},
    };
    for (const auto &st : states)
        for (const char *symbolic : {"", "-symbolic"})
            out.insert(QLatin1String(st.name) + QLatin1String(symbolic),
                       {QStringLiteral("batmeter.dll"), 0, st.frame, false, QStringLiteral("Status")});
    return out;
}

// batmeter.dll's image lists: bitmap 301 is ten 16px frames, 300 ten 32px,
// magenta the transparent colour. Charging, the battery keeps its level and
// gets XP's plug (Power Options' icon, `plug` by size) in its bottom-right
// corner: the plug's head, unscaled, in place of batmeter's own charging bolt
// (frame 7), which covers the level.
QMap<int, QImage> batteryFrame(const QString &file, int frame, bool charging, const QMap<int, QImage> &plug, QString *error)
{
    QMap<int, QImage> out;
    for (const auto &[size, id] : {std::pair(16, 301), std::pair(32, 300)}) {
        const auto strip = media::bitmap(file, id, error);
        if (!strip || strip->width() != 10 * size + 1 || strip->height() != size)
            return {};
        auto cell = [&](int f) {
            QImage img = strip->copy(f * size, 0, size, size).convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    if ((img.pixel(x, y) & 0xffffff) == 0xff00ff)
                        img.setPixel(x, y, 0);
            return img;
        };
        QImage img = cell(frame);
        if (charging && plug.contains(size)) {
            const QRect head(size / 2, size * 9 / 16, size / 2, size * 7 / 16);
            QPainter p(&img);
            p.drawImage(head.topLeft(), plug.value(size).copy(head));
        } else if (charging) {
            QPainter p(&img);
            p.drawImage(0, 0, cell(7));
        }
        out.insert(size, img);
    }
    return out;
}

// A bitmap as an SVG of it, scaled unsmoothed. KDE resizes a PNG icon
// smoothly to the size asked for, but draws an SVG at it; and it takes any
// PNG over an SVG (a theme's file types are tried in turn, each at every
// size), so the theme's KDE-Extensions are SVG alone: KDE's copy of every
// bitmap. (GTK and plain Qt keep the PNGs.) From the bitmap encoded once,
// for its PNG too.
QByteArray bitmapSvg(const QString &name, QSize size, const QByteArray &png)
{
    SvgSheet svg;
    svg.image(name, size, png);
    return svg.document();
}

} // namespace

QByteArray recolouredSvg(const QByteArray &svg, const QColor &text)
{
    QString s = QString::fromUtf8(svg);
    QHash<QString, QString> colours;
    static const QRegularExpression styleBlock(QStringLiteral("<style[^>]*id=\"current-color-scheme\"[^>]*>(.*?)</style>"),
                                               QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression rule(QStringLiteral("\\.ColorScheme-(\\w+)\\s*\\{\\s*color\\s*:\\s*(#[0-9a-fA-F]{3,8})"));
    if (const auto block = styleBlock.match(s); block.hasMatch()) {
        for (auto it = rule.globalMatch(block.captured(1)); it.hasNext();) {
            const auto m = it.next();
            colours.insert(m.captured(1), m.captured(2));
        }
        s.remove(block.capturedStart(), block.capturedLength());
    }
    colours.insert(QStringLiteral("Text"), text.name());
    static const QRegularExpression tag(QStringLiteral("<[^>]*class=\"[^\"]*ColorScheme-(\\w+)[^\"]*\"[^>]*>"));
    QString out;
    qsizetype at = 0;
    for (auto it = tag.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        out += s.mid(at, m.capturedStart() - at);
        QString element = m.captured(0);
        element.replace(QLatin1String("currentColor"), colours.value(m.captured(1), text.name()));
        out += element;
        at = m.capturedEnd();
    }
    out += s.mid(at);
    out.replace(QLatin1String("currentColor"), text.name());
    return out.toUtf8();
}

// writeIconTheme's output: one more whenever what it writes changes (a
// release's number alone wouldn't tell builds between releases apart).
constexpr int kIconThemeFormat = 1;

QString iconThemeKey(const QString &inherit, const QColor &trayGlyphs, const QHash<QString, QMap<int, QImage>> &drawn)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    auto add = [&](const QString &text) { hash.addData((text + QLatin1Char('\n')).toUtf8()); };
    auto addFile = [&](const QString &path) {
        const QFileInfo f(path);
        add(f.exists() ? QStringLiteral("%1 %2 %3").arg(path).arg(f.size()).arg(f.lastModified().toMSecsSinceEpoch()) : path);
    };
    add(QStringLiteral("format %1 release %2").arg(kIconThemeFormat).arg(project::kVersion));
    add(inherit);
    add(trayGlyphs.isValid() ? trayGlyphs.name(QColor::HexArgb) : QStringLiteral("no tray glyphs"));
    // (The inherited themes' own files are copied in: when they were last
    // updated, by their index.)
    for (const QString &theme : {inherit, QStringLiteral("breeze")})
        for (const QString &base : QStringList{paths::localShare()} + paths::systemData())
            if (QFileInfo::exists(base + QLatin1String("/icons/") + theme + QLatin1String("/index.theme")))
                addFile(base + QLatin1String("/icons/") + theme + QLatin1String("/index.theme"));
    QStringList names = drawn.keys();
    names.sort();
    for (const QString &name : std::as_const(names))
        for (const auto &[size, image] : drawn.value(name).asKeyValueRange()) {
            add(QStringLiteral("%1 %2").arg(name).arg(size));
            const QImage argb = image.convertToFormat(QImage::Format_ARGB32);
            hash.addData(QByteArrayView(reinterpret_cast<const char *>(argb.constBits()), argb.sizeInBytes()));
        }
    // XP's media: the files taken from it, or the media itself.
    addFile(State::load().media);
    for (const QString &file : iconSourceFiles())
        addFile(paths::extracted() + QLatin1Char('/') + file.toLower());
    return QString::fromLatin1(hash.result().toHex());
}

QString writtenIconThemeKey(const QString &themeDir)
{
    QFile f(themeDir + QLatin1String("/xplasma-icons.json"));
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    return QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("key")).toString();
}

QStringList iconSourceFiles()
{
    QStringList files;
    for (const Mapping &m : kMap)
        if (!files.contains(QLatin1String(m.file)))
            files << QLatin1String(m.file);
    files << QStringLiteral("batmeter.dll") << QStringLiteral("powercfg.cpl");   // (and its plug, for charging)
    return files;
}

QString writeIconTheme(const QString &directory, const QString &inheritFrom, const QColor &trayGlyphs, QString *error,
                       const QHash<QString, QMap<int, QImage>> &drawn)
{
    const QString inherit = (inheritFrom.isEmpty() || inheritFrom == QLatin1String(kIconThemeId)
                             || inheritFrom.contains(QRegularExpression(QStringLiteral("[\\n\\r,/]"))))
                                ? QStringLiteral("breeze")
                                : inheritFrom;
    Package pkg(QDir(directory).filePath(QLatin1String(kIconThemeId)));
    QHash<QString, std::shared_ptr<PeResources>> files;
    struct Directory { int size; QString context; int scale = 1; int maxSize = 0; };   // (maxSize: scalable, from size)
    QMap<QString, Directory> directories;   // "16x16/places" -> (16, "Places", 1)
    struct Largest { int size; QString context; QImage image; };
    QHash<QString, Largest> largest;   // each icon's
    // The bitmaps to write, as <folder>/<name>.png and .svg (or the SVG
    // alone): encoded and written together at the end, on every core.
    struct Bitmap { QString folder, name; QImage image; bool png = true; };
    QList<Bitmap> bitmaps;
    // An icon's bitmaps, at each size XP drew; and for a 200% screen, where
    // XP drew none twice the size, the size's pixels doubled. (KDE asks a
    // theme for "16 at scale 2" first, then for a 32 -- XP's own, where it
    // drew one -- and failing that, a 48 shrunk to 44 or blown up to 96:
    // blurred.)
    auto writeBitmaps = [&](const QString &context, const QString &name, const QMap<int, QImage> &images) {
        for (const auto &[size, image] : images.asKeyValueRange()) {
            for (const int scale : {1, 2}) {
                if (scale > 1 && images.contains(size * scale))
                    continue;
                const QString folder = QStringLiteral("%1x%1%2/%3").arg(size).arg(scale > 1 ? QStringLiteral("@%1").arg(scale) : QString(), context.toLower());
                directories.insert(folder, {size, context, scale});
                bitmaps.append({folder, name, scale > 1 ? image.scaled(image.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation) : image});
            }
        }
        if (!images.isEmpty())
            largest.insert(name, {images.lastKey(), context, images.last()});
    };
    QJsonObject provenance;
    const auto map = mappings();
    // XP's plug (powercfg.cpl's 200), for charging batteries: loaded once.
    std::optional<QMap<int, QImage>> plugImages;
    auto plug = [&]() {
        if (!plugImages) {
            plugImages.emplace();
            QString why;
            if (const auto bytes = media::systemFile(QStringLiteral("powercfg.cpl"), &why))
                if (const auto pe = PeResources::parse(*bytes, &why))
                    for (const auto &[size, icon] : iconGroup(*pe, QStringLiteral("200"), &why).asKeyValueRange())
                        plugImages->insert(size, icon.image.convertToFormat(QImage::Format_ARGB32));
        }
        return *plugImages;
    };
    QStringList names = map.keys();
    names.sort();
    for (const QString &name : std::as_const(names)) {
        const Source &src = map.value(name);
        QMap<int, QImage> images;
        if (src.batteryFrame >= 0) {
            images = batteryFrame(src.file, src.batteryFrame, src.charging, plug(), error);
        } else {
            if (!files.contains(src.file)) {
                const auto bytes = media::systemFile(src.file, error);
                if (!bytes)
                    return QString();
                auto pe = PeResources::parse(*bytes, error);
                if (!pe)
                    return QString();
                files.insert(src.file, std::make_shared<PeResources>(*pe));
            }
            for (const auto &[size, icon] : iconGroup(*files.value(src.file), QString::number(src.group), error).asKeyValueRange())
                images.insert(size, icon.image);
        }
        // (shell32's 96px folder is a thumbnail backplate, not the folder.)
        images.removeIf([](auto it) { return it.key() > 48; });
        // The tray's size, where XP drew only 32px (the brightness monitor):
        // scaled down, smoothly, since nothing else stands in.
        if (!images.isEmpty() && !images.contains(16) && images.contains(32))
            images.insert(16, images.value(32).scaled(16, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        if (images.isEmpty()) {
            if (error && error->isEmpty())
                *error = QStringLiteral("%1 has nothing for %2").arg(src.file, name);
            return QString();
        }
        writeBitmaps(src.context, name, images);
        QJsonArray sizes;
        for (const int size : images.keys())
            sizes.append(size);
        provenance.insert(name, QJsonObject{{QStringLiteral("file"), src.file},
                                            {src.batteryFrame >= 0 ? QStringLiteral("frame") : QStringLiteral("group"),
                                             src.batteryFrame >= 0 ? src.batteryFrame : src.group},
                                            {QStringLiteral("sizes"), sizes}});
    }

    // XP Explorer's Back, Forward and Up aren't icon groups: they're cells
    // 0, 1 and 28 in shell32's toolbar strips, with native 16/24px art.
    const auto smallStrip = media::bitmap(QStringLiteral("shell32.dll"), 216, error);
    const auto largeStrip = media::bitmap(QStringLiteral("shell32.dll"), 214, error);
    if (!smallStrip || !largeStrip || smallStrip->height() != 16 || largeStrip->height() != 24
        || smallStrip->width() < 29 * 16 || largeStrip->width() < 29 * 24) {
        if (error && error->isEmpty())
            *error = QStringLiteral("shell32.dll has no Explorer navigation toolbar strip");
        return QString();
    }
    for (const auto &[name, cell] : {std::pair("go-previous", 0), std::pair("go-next", 1), std::pair("go-up", 28)}) {
        QMap<int, QImage> images;
        for (const auto &[size, strip] : {std::pair(16, &*smallStrip), std::pair(24, &*largeStrip)})
            images.insert(size, strip->copy(cell * size, 0, size, size));
        writeBitmaps(QStringLiteral("Actions"), QLatin1String(name), images);
        provenance.insert(QLatin1String(name), QJsonObject{{QStringLiteral("file"), QStringLiteral("shell32.dll")},
                                                      {QStringLiteral("bitmaps"), QJsonArray{216, 214}},
                                                      {QStringLiteral("cell"), cell},
                                                      {QStringLiteral("sizes"), QJsonArray{16, 24}}});
    }

    // The shortcut arrow (shell32's overlay, 30). XP lays the whole overlay
    // over the icon, the arrow in its bottom-left corner: 7px on 16px icons,
    // 11px on 32px ones. KDE paints an emblem in a square of its own in the
    // icon's bottom-right corner -- 8px for icons under 32, 16 to 48, 22 to
    // 96, then 32 and 64 -- so each square gets XP's arrow at XP's size (the
    // 11px one doubled and more for big icons), in that corner.
    {
        if (!files.contains(QStringLiteral("shell32.dll"))) {
            const auto bytes = media::systemFile(QStringLiteral("shell32.dll"), error);
            auto pe = bytes ? PeResources::parse(*bytes, error) : std::nullopt;
            if (!pe)
                return QString();
            files.insert(QStringLiteral("shell32.dll"), std::make_shared<PeResources>(*pe));
        }
        QMap<int, QImage> arrows;   // XP's overlay size -> the arrow alone
        for (const auto &[size, icon] : iconGroup(*files.value(QStringLiteral("shell32.dll")), QStringLiteral("30"), error).asKeyValueRange()) {
            QImage img = icon.image.convertToFormat(QImage::Format_ARGB32);
            QRect box;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (qAlpha(img.pixel(x, y)) > 0)
                        box |= QRect(x, y, 1, 1);
            if (!box.isEmpty())
                arrows.insert(size, img.copy(box));
        }
        if (!arrows.contains(16) || !arrows.contains(32)) {
            if (error)
                *error = QStringLiteral("shell32.dll has no 16 and 32px shortcut overlay");
            return QString();
        }
        QJsonArray sizes;
        QMap<int, QImage> squares;
        for (const int square : {8, 16, 22, 32, 64}) {
            const QImage arrow = square < 16 ? arrows.value(16) : arrows.value(32);
            const int scale = square < 16 ? 1 : qMax(1, square / arrow.width());
            QImage img(square, square, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            QPainter p(&img);
            const QSize size = arrow.size() * scale;
            p.drawImage(QRect(QPoint(square - size.width(), square - size.height()), size), arrow);
            p.end();
            squares.insert(square, img);
            sizes.append(square);
        }
        for (const char *name : {"emblem-symbolic-link", "emblem-symbolic-link-symbolic"})
            writeBitmaps(QStringLiteral("Emblems"), QLatin1String(name), squares);
        for (const char *name : {"emblem-symbolic-link", "emblem-symbolic-link-symbolic"})
            provenance.insert(QLatin1String(name), QJsonObject{{QStringLiteral("file"), QStringLiteral("shell32.dll")},
                                                            {QStringLiteral("group"), 30}, {QStringLiteral("sizes"), sizes}});
    }

    for (const auto &[name, images] : drawn.asKeyValueRange()) {
        writeBitmaps(QStringLiteral("Actions"), name, images);
        QJsonArray sizes;
        for (const int size : images.keys())
            sizes.append(size);
        provenance.insert(name, QJsonObject{{QStringLiteral("drawn"), true}, {QStringLiteral("sizes"), sizes}});
    }

    // Names XP has nothing for would be shortened ("...-inactive-symbolic"
    // to one of ours) before inheritance reaches them: the states XP can't
    // show are pinned to the inherited theme's own art.
    QStringList pinned{QStringLiteral("network-bluetooth-inactive-symbolic")};
    for (int level = 0; level <= 100; level += 10)
        for (const char *charging : {"", "-charging"})
            for (const char *profile : {"powersave", "balanced", "performance"})
                pinned << QStringLiteral("battery-%1%2-profile-%3").arg(level, 3, 10, QLatin1Char('0')).arg(QLatin1String(charging), QLatin1String(profile));
    // The tray's icons XP has nothing for (the panel asks for "-symbolic"
    // ones; Discover's are plain) come in one colour, the desktop's text
    // colour -- black on Luna's blue. They're taken from the inherited theme
    // in the tray's own text colour instead.
    static const QRegularExpression trayName(QStringLiteral(
        "^((brightness|redshift-status|video-display-brightness|input-keyboard-brightness|notification|notifications"
        "|media-playback|audio-input-microphone|microphone-sensitivity|camera|network|bluetooth|kdeconnect|plasmavault"
        "|preferences-desktop-display-randr|input-touchpad|system-suspend-inhibited|airplane-mode|klipper|state"
        "|input-keyboard-virtual|battery)[a-z0-9-]*-symbolic"
        "|update-(none|low|medium|high)|system-software-update|system-reboot-update)$"));
    // The file for each: from the nearest theme along the inheritance
    // (breeze last), in the size nearest 16 (16, larger, then smaller). A
    // theme's own full-colour copy at 32 and up (Breeze's update icon, an
    // app's) is kept too, for those sizes: the glyph is the tray's alone.
    struct Found { int theme; int distance; QString path; };
    QMap<QString, Found> found, large;
    QStringList themes{inherit};
    for (int t = 0; t < themes.size(); ++t) {
        const QString theme = themes.at(t);
        QStringList bases{QDir::homePath() + QLatin1String("/.local/share/icons")};
        for (const QString &dir : paths::systemData())
            bases << dir + QLatin1String("/icons");
        for (const QString &base : std::as_const(bases)) {
            const QString root = base + QLatin1Char('/') + theme;
            QSettings index(root + QLatin1String("/index.theme"), QSettings::IniFormat);
            for (QString parent : index.value(QStringLiteral("Icon Theme/Inherits")).toStringList())
                if (parent = parent.trimmed(); !themes.contains(parent) && parent != QLatin1String("hicolor"))
                    themes << parent;
            for (const QString &dir : index.value(QStringLiteral("Icon Theme/Directories")).toStringList()) {
                const int size = index.value(dir + QLatin1String("/Size"), 0).toInt();
                const int distance = size >= 16 ? size - 16 : 1000 + 16 - size;
                for (const QFileInfo &file : QDir(root + QLatin1Char('/') + dir).entryInfoList({QStringLiteral("*.svg")}, QDir::Files)) {
                    const QString name = file.completeBaseName();
                    if (!pinned.contains(name) && !(trayGlyphs.isValid() && !map.contains(name) && trayName.match(name).hasMatch()))
                        continue;
                    auto keep = [&](QMap<QString, Found> &into, int d) {
                        const auto have = into.constFind(name);
                        if (have == into.cend() || have->theme > t || (have->theme == t && have->distance > d))
                            into.insert(name, {t, d, file.filePath()});
                    };
                    keep(found, distance);
                    if (size >= 32 && trayGlyphs.isValid())
                        keep(large, qAbs(size - 48));
                }
            }
        }
        if (t == themes.size() - 1 && !themes.contains(QStringLiteral("breeze")))
            themes << QStringLiteral("breeze");
    }
    QJsonObject fallbacks;
    for (const auto &[name, entry] : found.asKeyValueRange()) {
        QFile f(entry.path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QByteArray bytes = trayGlyphs.isValid() ? recolouredSvg(f.readAll(), trayGlyphs) : f.readAll();
        QByteArray big = bytes;
        if (const auto l = large.constFind(name); l != large.cend() && l->theme <= entry.theme)
            if (QFile b(l->path); b.open(QIODevice::ReadOnly))
                big = b.readAll();
        for (const int size : {16, 22, 24, 32, 48}) {
            const QString folder = QStringLiteral("%1x%1/status").arg(size);
            directories.insert(folder, {size, QStringLiteral("Status")});
            pkg.write(folder + QLatin1Char('/') + name + QLatin1String(".svg"), size >= 32 ? big : bytes);
        }
        fallbacks.insert(name, entry.path);
    }

    // Larger than XP drew it (Dolphin zoomed in): its largest, the pixels
    // blown up rather than smoothed -- in a scalable directory from the next
    // size up (XP's own sizes still found first, exactly).
    for (const auto &[name, l] : largest.asKeyValueRange()) {
        const QString folder = QStringLiteral("%1x%1-up/%2").arg(l.size).arg(l.context.toLower());
        directories.insert(folder, {l.size + 1, l.context, 1, 1024});
        bitmaps.append({folder, name, l.image, false});
    }

    // Every bitmap encoded -- once, for its PNG and its SVG -- and written,
    // on every core: PNG's compression is most of what a look takes to make.
    {
        QThreadPool pool;
        for (const Bitmap &b : std::as_const(bitmaps))
            pool.start([&pkg, b] {
                const QByteArray png = encodePng(b.image);
                const QString base = b.folder + QLatin1Char('/') + b.name;
                if (b.png)
                    pkg.write(base + QLatin1String(".png"), png);
                pkg.write(base + QLatin1String(".svg"), bitmapSvg(b.name, b.image.size(), png));
            });
        pool.waitForDone();
    }

    QString index =QStringLiteral("[Icon Theme]\nName=Windows XP\nComment=Windows XP's own icons, taken from your XP media by XPlasma\n"
                                   "Inherits=%1,hicolor\nKDE-Extensions=.svg\nDirectories=%2\n")
                        .arg(inherit, QStringList(directories.keys()).join(QLatin1Char(',')));
    for (const auto &[folder, spec] : directories.asKeyValueRange()) {
        index += QStringLiteral("\n[%1]\nSize=%2\nScale=%3\nContext=%4\n").arg(folder).arg(spec.size).arg(spec.scale).arg(spec.context);
        index += spec.maxSize ? QStringLiteral("Type=Scalable\nMinSize=%1\nMaxSize=%2\n").arg(spec.size).arg(spec.maxSize) : QStringLiteral("Type=Fixed\n");
    }
    pkg.write(QStringLiteral("index.theme"), index.toUtf8());
    pkg.writeJson(QStringLiteral("xplasma-icons.json"),
                  QJsonObject{{QLatin1String(kGeneratedKey), true}, {QStringLiteral("icons"), provenance},
                              {QStringLiteral("pinned"), fallbacks},
                              {QStringLiteral("key"), iconThemeKey(inheritFrom, trayGlyphs, drawn)}});
    if (!pkg.ok()) {
        if (error)
            *error = pkg.error();
        return QString();
    }
    return pkg.directory();
}

} // namespace xpl
