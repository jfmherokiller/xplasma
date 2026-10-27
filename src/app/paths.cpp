// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace xpl::paths {

QString home()
{
    return QDir::homePath();
}

QString localShare()
{
    return home() + QLatin1String("/.local/share");
}

QString config()
{
    return home() + QLatin1String("/.config");
}

QStringList systemData()
{
    QStringList out;
    const QString dirs = qEnvironmentVariable("XDG_DATA_DIRS");
    const QString own = QDir::cleanPath(localShare());
    for (const QString &dir : (dirs.isEmpty() ? QStringLiteral("/usr/local/share:/usr/share") : dirs).split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
        const QString clean = QDir::cleanPath(dir);
        if (clean != own && !out.contains(clean))
            out << clean;
    }
    return out;
}

QString findSystemData(const QString &relative)
{
    for (const QString &dir : systemData())
        if (QFileInfo::exists(dir + QLatin1Char('/') + relative))
            return dir + QLatin1Char('/') + relative;
    return QString();
}

QString data()
{
    return localShare() + QLatin1String("/xplasma");
}

QString assets()
{
    return data() + QLatin1String("/assets");
}

QString windowsFiles()
{
    return data() + QLatin1String("/Windows");
}

QString themes()
{
    return windowsFiles() + QLatin1String("/Themes");
}

QString windowsCursors()
{
    return windowsFiles() + QLatin1String("/Cursors");
}

QString windowsSounds()
{
    return windowsFiles() + QLatin1String("/Sounds");
}

QString documents()
{
    // Where the user's Documents folder is: user-dirs.dirs' XDG_DOCUMENTS_DIR
    // ("$HOME/Dokumente"), read from the file, as the session has it.
    QFile f(config() + QLatin1String("/user-dirs.dirs"));
    if (f.open(QIODevice::ReadOnly)) {
        const QString text = QString::fromUtf8(f.readAll());
        for (const QString &raw : text.split(QLatin1Char('\n'))) {
            const QString line = raw.trimmed();
            if (!line.startsWith(QLatin1String("XDG_DOCUMENTS_DIR=")))
                continue;
            QString value = line.mid(int(qstrlen("XDG_DOCUMENTS_DIR="))).trimmed();
            if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
                value = value.mid(1, value.size() - 2);
            value.replace(QLatin1String("$HOME"), home());
            // (Pointing at home itself means "no Documents folder".)
            if (QDir::isAbsolutePath(value) && QDir(value) != QDir(home()))
                return QDir::cleanPath(value);
        }
    }
    return home() + QLatin1String("/Documents");
}

QString userFiles()
{
    return documents() + QLatin1String("/XPlasma Files");
}

QString userThemes()
{
    return userFiles() + QLatin1String("/Themes");
}

QString userWallpapers()
{
    return userFiles() + QLatin1String("/Wallpapers");
}

QString userCursors()
{
    return userFiles() + QLatin1String("/Cursors");
}

QString userSounds()
{
    return userFiles() + QLatin1String("/Sounds");
}

QString xpFonts()
{
    return windowsFiles() + QLatin1String("/Fonts");
}

QString oldXpFonts()
{
    return localShare() + QLatin1String("/fonts/xp");
}

QString userFonts()
{
    return userFiles() + QLatin1String("/Fonts");
}

void makeUserFolders()
{
    for (const QString &folder : {userThemes(), userWallpapers(), userCursors(), userSounds(), userFonts()})
        QDir().mkpath(folder);
}

QString wallpapers()
{
    return windowsFiles() + QLatin1String("/Wallpapers");
}

QString schemes()
{
    return userThemes() + QLatin1String("/Color Schemes");
}

QString extracted()
{
    return data() + QLatin1String("/extracted");
}

QString statePath()
{
    return data() + QLatin1String("/state.json");
}

QString staging()
{
    return data() + QLatin1String("/staging");
}

QString cache()
{
    return home() + QLatin1String("/.cache/xplasma");
}

QString downloads()
{
    return cache() + QLatin1String("/downloads");
}

QString build()
{
    return cache() + QLatin1String("/build");
}

QString legacyData()
{
    return localShare() + QLatin1String("/xp2plasma");
}

QString legacyCache()
{
    return home() + QLatin1String("/.cache/xp2plasma");
}

// Something this copy of XPlasma ships under <prefix>/lib/xplasma, beside
// bin/ -- in a checkout, build.sh's build/<mode>; empty if it isn't there.
static QString shipped(const QString &relative)
{
    const QDir exe(QCoreApplication::applicationDirPath());
    QStringList candidates{exe.absoluteFilePath(QLatin1String("../lib/xplasma/") + relative)};
    // A checkout: this is build/<mode>-qt6/..., and build.sh installed into
    // build/<mode>.
    for (QDir dir = exe; !dir.isRoot(); dir.cdUp()) {
        const QString name = dir.dirName();
        const int dash = name.lastIndexOf(QLatin1String("-qt"));
        QDir build = dir;
        if (dash > 0 && build.cdUp() && build.dirName() == QLatin1String("build")) {
            candidates << build.filePath(name.left(dash) + QLatin1String("/lib/xplasma/") + relative);
            break;
        }
    }
    for (const QString &c : std::as_const(candidates))
        if (QFileInfo::exists(c))
            return QFileInfo(c).absoluteFilePath();
    return QString();
}

QString shippedStylePlugin(int qtMajor)
{
    return shipped(QStringLiteral("qt%1/styles/libxplasma.so").arg(qtMajor));
}

QString shippedDecoration()
{
    return shipped(QStringLiteral("qt6/org.kde.kdecoration3/fyi.hotsocket.xplasma.decoration.so"));
}

QString shippedForks()
{
    return shipped(QStringLiteral("forks"));
}

QString shippedLayerShell(const QString &series)
{
    return series.isEmpty() ? shipped(QStringLiteral("xplasma-layershell.so"))
                            : shipped(QStringLiteral("forks/%1/plasma/xplasma-layershell.so").arg(series));
}

void removeEmptyDirs(const QString &dir, const QString &top)
{
    const QString stop = QDir::cleanPath(top);
    for (QString d = QDir::cleanPath(dir); d.startsWith(stop + QLatin1Char('/')); d = QFileInfo(d).absolutePath())
        if (!QDir().rmdir(d))
            break;
}

QString stylePluginRoot(int qtMajor)
{
    return home() + QStringLiteral("/.local/lib/qt%1/plugins").arg(qtMajor);
}

} // namespace xpl::paths
