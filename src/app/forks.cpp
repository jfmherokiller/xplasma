// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/forks.h"

#include "app/overrides.h"
#include "app/paths.h"
#include "app/qttarget.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLibraryInfo>
#include <QPluginLoader>
#include <QRegularExpression>
#include <QVersionNumber>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

namespace xpl::forks {

// (The catalogue and the patched sources: forksources.cpp.)

namespace {

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

} // namespace

QString runningPlasma(Session &session)
{
    // libPlasma's file name first -- libPlasma.so.6.7.5, released with
    // Plasma, the same version -- as it needs nothing started: at login,
    // before the session's display is up, plasmashell can't start even to
    // say its version, and aborts (a "crash" the user would be told of).
    // (Where Qt's libraries are, and the usual places.)
    QStringList dirs{QLibraryInfo::path(QLibraryInfo::LibrariesPath)};
    for (const char *d : {"/usr/lib64", "/usr/lib", "/usr/lib/x86_64-linux-gnu", "/usr/local/lib64", "/usr/local/lib"})
        dirs << QLatin1String(d);
    static const QRegularExpression library(QStringLiteral("^libPlasma\\.so\\.(\\d+\\.\\d+\\.\\d+)$"));
    for (const QString &dir : std::as_const(dirs))
        for (const QString &name : QDir(dir).entryList({QStringLiteral("libPlasma.so.*")}, QDir::Files))
            if (const auto m = library.match(name); m.hasMatch())
                return m.captured(1);
    // Failing that, plasmashell's own word -- started as the session starts
    // it, not in this program's offscreen platform, which Plasma 6.6's
    // crashes in.
    static const QRegularExpression version(QStringLiteral("(\\d+\\.\\d+(\\.\\d+)?)"));
    const host::Result r = session.run({QStringLiteral("env"), QStringLiteral("-u"), QStringLiteral("QT_QPA_PLATFORM"),
                                        QStringLiteral("plasmashell"), QStringLiteral("--version")});
    if (const auto m = version.match(QString::fromUtf8(r.out)); m.hasMatch())
        return m.captured(1);
    return QString();
}

QVersionNumber seriesOf(const QString &version)
{
    const QVersionNumber v = QVersionNumber::fromString(version);
    if (v.segmentCount() < 2)
        return v;
    if (v.segmentCount() >= 3 && v.microVersion() >= 90)
        return QVersionNumber(v.majorVersion(), v.minorVersion() + 1);
    return QVersionNumber(v.majorVersion(), v.minorVersion());
}

std::optional<Choice> choose(const QString &plasma, const QStringList &ids, QString *error)
{
    const QVersionNumber running = seriesOf(plasma);
    if (running.isNull()) {
        fail(error, QStringLiteral("can't tell which Plasma this is (plasmashell --version)"));
        return std::nullopt;
    }
    const QString shipped = paths::shippedForks();
    QStringList series = shipped.isEmpty() ? QStringList() : QDir(shipped).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    std::sort(series.begin(), series.end(), [](const QString &a, const QString &b) {
        return QVersionNumber::fromString(b) < QVersionNumber::fromString(a);
    });
    QStringList why;
    for (const QString &name : std::as_const(series)) {
        if (running < QVersionNumber::fromString(name))
            continue;   // (for a newer Plasma)
        Choice choice{name, {}};
        QString problem;
        for (const QString &id : ids) {
            const QString path = QStringLiteral("%1/%2/plasma/applets/%3.so").arg(shipped, name, id);
            if (!QFileInfo::exists(path)) {
                problem = QStringLiteral("no %1").arg(id);
                break;
            }
            // Loaded here -- its Qt, its KDE libraries, its libPlasma
            // version all this system's. (And left loaded: unloading leaves
            // Qt's type registries pointing into code that's gone.)
            QPluginLoader loader(path);
            if (!loader.load()) {
                problem = loader.errorString();
                break;
            }
            choice.plugins.insert(id, path);
        }
        if (problem.isEmpty())
            return choice;
        why << QStringLiteral("the %1 build: %2").arg(name, problem);
    }
    fail(error, why.isEmpty() ? QStringLiteral("XPlasma has no build of Plasma's %1 for Plasma %2").arg(ids.join(QStringLiteral(", ")), plasma)
                              : QStringLiteral("none of XPlasma's builds of Plasma's widgets loads in Plasma %1 (%2)").arg(plasma, why.join(QStringLiteral("; "))));
    return std::nullopt;
}

bool install(Session &session, const Choice &choice, State &state, QString *error)
{
    // In the style plugin's root, which the session's QT_PLUGIN_PATH names
    // ahead of the system's.
    if (!qtstyle::ensurePluginPath(session, error))
        return false;
    remove(state);
    const QString applets = paths::stylePluginRoot(6) + QLatin1String("/plasma/applets/");
    QDir().mkpath(applets);
    QJsonArray installed;
    for (auto it = choice.plugins.cbegin(); it != choice.plugins.cend(); ++it) {
        const QString to = applets + it.key() + QLatin1String(".so");
        // (A new file renamed over the old, never written into: a running
        // shell has the old one mapped.)
        const QString staged = to + QLatin1String(".new");
        QFile::remove(staged);
        if (!QFile::copy(it.value(), staged))
            return fail(error, QStringLiteral("can't install %1").arg(to));
        // (QFile::rename won't replace a file: the old one is unlinked first,
        // which a process that has it mapped keeps.)
        if (!QFile::rename(staged, to) && !(QFile::remove(to) && QFile::rename(staged, to)))
            return fail(error, QStringLiteral("can't install %1").arg(to));
        installed.append(to);
    }
    state.settings.insert(QStringLiteral("forkPlugins"), installed);
    state.settings.insert(QStringLiteral("forkSeries"), choice.series);
    state.settings.insert(QStringLiteral("forkPlasma"), runningPlasma(session));
    state.settings.remove(QStringLiteral("forkLost"));
    return true;
}

bool installed(const State &state)
{
    return !state.settings.value(QStringLiteral("forkPlugins")).toArray().isEmpty();
}

Checked check(Session &session, State &state, QString *what)
{
    if (!installed(state))
        return Checked::Fine;
    const QString plasma = runningPlasma(session);
    if (plasma.isEmpty())
        return Checked::Fine;   // (can't tell: left as it is)
    // (the same series as when chosen: nothing to do -- the usual login)
    if (seriesOf(plasma) == seriesOf(state.settings.value(QStringLiteral("forkPlasma")).toString()))
        return Checked::Fine;
    QStringList ids;
    for (const QJsonValue &v : state.settings.value(QStringLiteral("forkPlugins")).toArray())
        ids << QFileInfo(v.toString()).completeBaseName();
    QString why;
    if (const auto choice = choose(plasma, ids, &why)) {
        if (choice->series == state.settings.value(QStringLiteral("forkSeries")).toString()) {
            state.settings.insert(QStringLiteral("forkPlasma"), plasma);
            return Checked::Fine;
        }
        if (install(session, *choice, state, &why)) {
            if (what)
                *what = QStringLiteral("Plasma %1: XPlasma's %2 build of its widgets installed").arg(plasma, choice->series);
            return Checked::Replaced;
        }
    }
    remove(state);
    state.settings.insert(QStringLiteral("forkLost"), plasma);
    if (what)
        *what = QStringLiteral("Plasma %1: XPlasma's builds of its widgets taken off, Plasma's own back (%2)").arg(plasma, why);
    return Checked::Removed;
}

void remove(State &state)
{
    const QString local = QFileInfo(paths::localShare()).absolutePath();   // ~/.local (its folders, as they empty)
    for (const QJsonValue &v : state.settings.value(QStringLiteral("forkPlugins")).toArray()) {
        QFile::remove(v.toString());
        paths::removeEmptyDirs(QFileInfo(v.toString()).absolutePath(), local);
    }
    state.settings.remove(QStringLiteral("forkPlugins"));
    state.settings.remove(QStringLiteral("forkSeries"));
    state.settings.remove(QStringLiteral("forkPlasma"));
}

} // namespace xpl::forks
