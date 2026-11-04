// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/xptext.h"

#include "app/host.h"
#include "app/paths.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRawFont>
#include <QSaveFile>
#include <QtEndian>

#include <climits>
#include <cmath>

namespace xpl::xptext {

namespace {

constexpr const char *kRulesName = "xplasma-xp-text.conf";
constexpr const char *kThemeFontsName = "xplasma-theme-fonts.conf";
constexpr const char *kLibraryFontsName = "xplasma-fonts.conf";
const char *const kXftKeys[] = {"XftHintStyle", "XftSubPixel", "XftAntialias"};

QString fontconfigDir()
{
    return paths::config() + QLatin1String("/fontconfig");
}

QString include(const char *name = kRulesName)
{
    return QStringLiteral("<include ignore_missing=\"yes\" prefix=\"xdg\">fontconfig/%1</include>").arg(QLatin1String(name));
}

bool write(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}

QString escape(const QString &text)
{
    return text.toHtmlEscaped();
}

// A size's test: ppem as GDI rounds it (10.67 px -> 11), on a display at
// `scale` (fontconfig's pixelsize the unscaled one).
QString ppemTests(int from, int to, double scale)
{
    QString out;
    if (from > 0)
        out += QStringLiteral("  <test name=\"pixelsize\" compare=\"more_eq\"><double>%1</double></test>\n").arg((from - 0.5) / scale, 0, 'f', 4);
    if (to < 0xFFFF)
        out += QStringLiteral("  <test name=\"pixelsize\" compare=\"less\"><double>%1</double></test>\n").arg((to + 0.5) / scale, 0, 'f', 4);
    return out;
}

QString userConf()
{
    return fontconfigDir() + QLatin1String("/fonts.conf");
}

// fonts.conf's text; an empty one when there's none (or no <fontconfig>).
QString userConfText()
{
    QFile f(userConf());
    const QString text = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    return text.contains(QLatin1String("</fontconfig>"))
               ? text
               : QStringLiteral("<?xml version='1.0'?>\n<!DOCTYPE fontconfig SYSTEM 'urn:fontconfig:fonts.dtd'>\n<fontconfig>\n</fontconfig>\n");
}

} // namespace

QByteArray rules(const QString &fontsDir, double scale)
{
    if (!(scale > 0))
        scale = 1.0;
    // Each family's gasp ranges (its regular face's, found first).
    QMap<QString, QList<std::pair<int, int>>> families;
    QDir dir(fontsDir);
    for (const QString &name : dir.entryList({QStringLiteral("*.ttf"), QStringLiteral("*.TTF")}, QDir::Files, QDir::Name)) {
        const QRawFont font(dir.filePath(name), 11);
        if (!font.isValid() || families.contains(font.familyName()))
            continue;
        const QByteArray gasp = font.fontTable("gasp");
        QList<std::pair<int, int>> ranges;
        const auto *p = reinterpret_cast<const uchar *>(gasp.constData());
        const int count = gasp.size() >= 4 ? qFromBigEndian<quint16>(p + 2) : 0;
        for (int i = 0; i < count && 4 + 4 * i + 4 <= gasp.size(); ++i)
            ranges.append({qFromBigEndian<quint16>(p + 4 + 4 * i), qFromBigEndian<quint16>(p + 6 + 4 * i)});
        families.insert(font.familyName(), ranges);
    }

    QString out = QStringLiteral(
        "<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">\n"
        "<!-- Written by XPlasma: text as Windows XP's \"Standard\" font smoothing drew it.\n"
        "     Every font hinted, without colour; XP's own fully hinted and unkerned, and smoothed\n"
        "     only where their gasp tables allow, at the sizes drawn on a display at %1x.\n"
        "     `xplasma reset` takes it away. -->\n"
        "<fontconfig>\n"
        " <match target=\"font\">\n"
        "  <edit mode=\"assign\" name=\"hinting\"><bool>true</bool></edit>\n"
        "  <edit mode=\"assign\" name=\"hintstyle\"><const>hintslight</const></edit>\n"
        "  <edit mode=\"assign\" name=\"autohint\"><bool>false</bool></edit>\n"
        "  <edit mode=\"assign\" name=\"rgba\"><const>none</const></edit>\n"
        "  <edit mode=\"assign\" name=\"lcdfilter\"><const>lcdnone</const></edit>\n"
        " </match>\n").arg(scale);
    // (Other fonts slightly hinted: fully, a browser rounds every letter's
    // advance to a pixel and the spacing gaps -- "dif ferent".)
    for (auto it = families.cbegin(); it != families.cend(); ++it) {
        const QString family = QStringLiteral("  <test name=\"family\"><string>%1</string></test>\n").arg(escape(it.key()));
        out += QStringLiteral(" <match target=\"font\">\n") + family
               + QStringLiteral("  <edit mode=\"assign\" name=\"hintstyle\"><const>hintfull</const></edit>\n"
                                "  <edit mode=\"append\" name=\"fontfeatures\"><string>kern off</string></edit>\n </match>\n");
        int from = 0;
        for (const auto &[maxPpem, behaviour] : it.value()) {
            if (!(behaviour & 0x2))   // GASP_DOGRAY
                out += QStringLiteral(" <match target=\"font\">\n") + family + ppemTests(from, maxPpem, scale)
                       + QStringLiteral("  <edit mode=\"assign\" name=\"antialias\"><bool>false</bool></edit>\n </match>\n");
            from = maxPpem + 1;
        }
    }
    out += QStringLiteral("</fontconfig>\n");
    return out.toUtf8();
}

bool apply(Session &session, State &state, QString *error)
{
    const QString dir = fontconfigDir();
    double scale = displayScale();
    if (!(scale > 0))
        scale = 1.0;   // (not known: as a 1x display)
    if (!write(dir + QLatin1Char('/') + QLatin1String(kRulesName), rules(paths::xpFonts(), scale))) {
        if (error)
            *error = QStringLiteral("can't write %1/%2").arg(dir, QLatin1String(kRulesName));
        return false;
    }
    if (!keepLast(error))
        return false;
    // KDE's (and, through it, GTK's) own record, the user's kept for reset.
    const QStringList general{QStringLiteral("General")};
    if (!state.settings.contains(QStringLiteral("previousXft"))) {
        QJsonObject previous;
        for (const char *key : kXftKeys)
            previous.insert(QLatin1String(key), session.readConfig(QStringLiteral("kdeglobals"), general, QLatin1String(key)));
        state.settings.insert(QStringLiteral("previousXft"), previous);
    }
    // (Slight, as the rules give every font but XP's own.)
    session.writeConfig(QStringLiteral("kdeglobals"), general, QStringLiteral("XftHintStyle"), QStringLiteral("hintslight"));
    session.writeConfig(QStringLiteral("kdeglobals"), general, QStringLiteral("XftSubPixel"), QStringLiteral("none"));
    session.writeConfig(QStringLiteral("kdeglobals"), general, QStringLiteral("XftAntialias"), QStringLiteral("true"));
    state.settings.insert(QStringLiteral("xpTextScale"), scale);
    setGtk4Rendering(session, state, scale);
    return true;
}

bool keepLast(QString *error)
{
    if (!QFileInfo::exists(fontconfigDir() + QLatin1Char('/') + QLatin1String(kRulesName)))
        return true;   // (not applied)
    const QString was = userConfText();
    QStringList lines = was.split(QLatin1Char('\n'));
    lines.removeIf([](const QString &line) { return line.contains(QLatin1String(kRulesName)); });
    QString text = lines.join(QLatin1Char('\n'));
    text.insert(text.lastIndexOf(QLatin1String("</fontconfig>")), QLatin1Char(' ') + include() + QLatin1Char('\n'));
    if (text == was || write(userConf(), text.toUtf8()))
        return true;
    if (error)
        *error = QStringLiteral("can't write %1").arg(userConf());
    return false;
}

bool refresh(Session &session, State &state)
{
    const QString file = fontconfigDir() + QLatin1Char('/') + QLatin1String(kRulesName);
    if (!QFileInfo::exists(file))
        return false;   // (not applied)
    const double scale = displayScale();
    // (Not known now: the rules stay for the scale they were written for.)
    if (!(scale > 0) || qFuzzyCompare(state.settings.value(QStringLiteral("xpTextScale")).toDouble(1.0), scale))
        return false;
    if (!write(file, rules(paths::xpFonts(), scale)))
        return false;
    state.settings.insert(QStringLiteral("xpTextScale"), scale);
    setGtk4Rendering(session, state, scale);
    return true;
}

void setGtk4Rendering(Session &session, State &state, double scale)
{
    const QStringList key{QStringLiteral("org.gnome.desktop.interface"), QStringLiteral("font-rendering")};
    const QString previousKey = QStringLiteral("previousGtkFontRendering");
    const bool fractional = std::abs(scale - std::round(scale)) > 0.01;
    if (fractional) {
        if (!state.settings.contains(previousKey)) {
            const host::Result was = session.run(QStringList{QStringLiteral("gsettings"), QStringLiteral("get")} + key);
            if (!was.ok())
                return;   // (no GSettings, or a GTK older than the key: nothing to do)
            state.settings.insert(previousKey, QString::fromUtf8(was.out).trimmed().remove(QLatin1Char('\'')));
        }
        session.run(QStringList{QStringLiteral("gsettings"), QStringLiteral("set")} + key + QStringList{QStringLiteral("manual")});
    } else if (state.settings.contains(previousKey)) {
        const QString previous = state.settings.value(previousKey).toString();
        session.run(QStringList{QStringLiteral("gsettings"), QStringLiteral("set")} + key
                    + QStringList{previous.isEmpty() ? QStringLiteral("automatic") : previous});
        state.settings.remove(previousKey);
    }
}

double displayScale(const QJsonObject &screens)
{
    // {"outputs": [{name, connected, enabled, priority, scale...}]}: the
    // main screen -- connected, enabled, first in priority -- and its scale.
    QJsonObject main;
    int bestPriority = INT_MAX;
    for (const QJsonValue &output : screens.value(QLatin1String("outputs")).toArray()) {
        const QJsonObject o = output.toObject();
        const int priority = o.value(QLatin1String("priority")).toInt(INT_MAX);
        if (o.value(QLatin1String("connected")).toBool() && o.value(QLatin1String("enabled")).toBool() && priority < bestPriority) {
            main = o;
            bestPriority = priority;
        }
    }
    if (main.isEmpty())
        return 0.0;
    const double scale = main.value(QLatin1String("scale")).toDouble(1.0);
    return scale > 0 ? scale : 1.0;
}

double displayScale()
{
    host::Options options;
    options.timeoutMs = 3000;
    // (The CLI uses Qt's offscreen platform; KScreen needs the desktop's to
    // reach KWin and exit normally.)
    return displayScale(QJsonDocument::fromJson(host::run({QStringLiteral("env"), QStringLiteral("-u"), QStringLiteral("QT_QPA_PLATFORM"),
                                                           QStringLiteral("kscreen-doctor"), QStringLiteral("-j")},
                                                          options)
                                                    .out)
                            .object());
}

void revert(Session &session, State &state)
{
    const QString dir = fontconfigDir();
    QFile::remove(dir + QLatin1Char('/') + QLatin1String(kRulesName));
    const QString user = dir + QLatin1String("/fonts.conf");
    QFile f(user);
    if (f.open(QIODevice::ReadOnly)) {
        QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        f.close();
        const qsizetype before = lines.size();
        lines.removeIf([](const QString &line) { return line.contains(QLatin1String(kRulesName)); });
        if (lines.size() != before)
            write(user, lines.join(QLatin1Char('\n')).toUtf8());
    }
    if (state.settings.contains(QStringLiteral("previousXft"))) {
        const QJsonObject previous = state.settings.value(QStringLiteral("previousXft")).toObject();
        const QStringList general{QStringLiteral("General")};
        for (const char *key : kXftKeys) {
            const QString value = previous.value(QLatin1String(key)).toString();
            if (value.isEmpty())
                session.deleteConfig(QStringLiteral("kdeglobals"), general, QLatin1String(key));
            else
                session.writeConfig(QStringLiteral("kdeglobals"), general, QLatin1String(key), value);
        }
        state.settings.remove(QStringLiteral("previousXft"));
    }
    setGtk4Rendering(session, state, 1.0);   // (the user's own back)
    state.settings.remove(QStringLiteral("xpTextScale"));
    setThemeFonts({});
}

QStringList fontFolders(const QString &stylePath)
{
    if (stylePath.isEmpty())
        return {};
    // The style's theme folder: the one it's in, right under a Themes
    // folder (Capriccio/, whose style is Capriccio/Capriccio.msstyles or
    // deeper); a style elsewhere, its own folder.
    QDir root = QFileInfo(stylePath).absoluteDir();
    for (const QString &themes : {paths::userThemes(), paths::themes()}) {
        const QString base = QDir(themes).absolutePath() + QLatin1Char('/');
        if (root.absolutePath().startsWith(base)) {
            root = QDir(base + root.absolutePath().mid(base.size()).section(QLatin1Char('/'), 0, 0));
            break;
        }
    }
    QStringList out;
    QDirIterator it(root.absolutePath(), {QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc"),
                                          QStringLiteral("*.fon"), QStringLiteral("*.fnt"), QStringLiteral("*.TTF"),
                                          QStringLiteral("*.OTF"), QStringLiteral("*.TTC"), QStringLiteral("*.FON"), QStringLiteral("*.FNT")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString folder = QFileInfo(it.next()).absolutePath();
        if (!out.contains(folder))
            out << folder;
    }
    out.sort();
    return out;
}

namespace {

// fontconfig/<name>: font folders as <dir>s, included from the user's
// fonts.conf; with none, the file and its include gone, as if never there.
bool writeFolders(const char *name, const QStringList &folders, const QString &about, QString *error)
{
    const QString dir = fontconfigDir();
    const QString file = dir + QLatin1Char('/') + QLatin1String(name);
    const QString user = userConf();
    QString text = userConfText();
    if (folders.isEmpty()) {
        QFile::remove(file);
        if (text.contains(QLatin1String(name))) {
            QStringList lines = text.split(QLatin1Char('\n'));
            lines.removeIf([name](const QString &line) { return line.contains(QLatin1String(name)); });
            write(user, lines.join(QLatin1Char('\n')).toUtf8());
        }
        return true;
    }
    QString out = QStringLiteral("<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">\n"
                                 "<!-- XPlasma: %1 -->\n<fontconfig>\n").arg(about);
    for (const QString &folder : folders)
        out += QStringLiteral(" <dir>%1</dir>\n").arg(escape(folder));
    out += QStringLiteral("</fontconfig>\n");
    if (!write(file, out.toUtf8())) {
        if (error)
            *error = QStringLiteral("can't write %1").arg(file);
        return false;
    }
    if (!text.contains(QLatin1String(name))) {
        text.insert(text.lastIndexOf(QLatin1String("</fontconfig>")), QLatin1Char(' ') + include(name) + QLatin1Char('\n'));
        if (!write(user, text.toUtf8())) {
            if (error)
                *error = QStringLiteral("can't write %1").arg(user);
            return false;
        }
        // (XP's text rules still after it, if they're applied.)
        if (!keepLast(error))
            return false;
    }
    // (Indexed now, so the next app to start finds them at once.)
    QStringList existing;
    for (const QString &folder : folders)
        if (QFileInfo(folder).isDir())
            existing << folder;
    if (!existing.isEmpty())
        host::run(QStringList{QStringLiteral("fc-cache")} + existing);
    return true;
}

} // namespace

bool setThemeFonts(const QStringList &folders, QString *error)
{
    return writeFolders(kThemeFontsName, folders, QStringLiteral("the applied visual style's own fonts, rewritten as it changes."), error);
}

bool setLibraryFonts(QString *error)
{
    // XP's from where they were before release 6, if they're still there.
    const QString old = paths::oldXpFonts(), xp = paths::xpFonts();
    if (QFileInfo(old).isDir() && !QFileInfo(old).isSymLink()) {
        QDir().mkpath(xp);
        for (const QString &name : QDir(old).entryList(QDir::Files)) {
            const QString to = xp + QLatin1Char('/') + name;
            if (QFileInfo::exists(to))
                QFile::remove(old + QLatin1Char('/') + name);   // (the media's again already)
            else
                QFile::rename(old + QLatin1Char('/') + name, to);
        }
        QDir().rmdir(old);
    }
    // (The user's folder made, so there's a place to put them.)
    QDir().mkpath(paths::userFonts());
    return writeFolders(kLibraryFontsName, {xp, paths::userFonts()},
                        QStringLiteral("XP's fonts (from its media) and the user's own (XPlasma Files/Fonts)."), error);
}

void removeLibraryFonts()
{
    writeFolders(kLibraryFontsName, {}, QString(), nullptr);
}

} // namespace xpl::xptext
