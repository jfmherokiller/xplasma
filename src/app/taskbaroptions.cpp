// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/taskbaroptions.h"

#include "app/apply.h"
#include "app/look.h"
#include "app/paths.h"
#include "app/session.h"
#include "app/startmenu.h"
#include "app/state.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

namespace xpl {

TaskbarOptions TaskbarOptions::fromJson(const QJsonObject &o)
{
    TaskbarOptions t;
    t.balloons = o.value(QLatin1String("balloons")).toBool(true);
    t.groupSimilar = o.value(QLatin1String("groupSimilar")).toBool(false);
    t.hideInactive = o.value(QLatin1String("hideInactive")).toBool(false);
    for (const QJsonValue &v : o.value(QLatin1String("hiddenItems")).toArray())
        if (const QString id = v.toString(); !id.isEmpty())
            t.hiddenItems << id;
    t.startSearch = o.value(QLatin1String("startSearch")).toBool(false);
    t.showPower = o.value(QLatin1String("showPower")).toBool(false);
    return t;
}

QJsonObject TaskbarOptions::toJson() const
{
    return {{QStringLiteral("balloons"), balloons},
            {QStringLiteral("groupSimilar"), groupSimilar},
            {QStringLiteral("hideInactive"), hideInactive},
            {QStringLiteral("hiddenItems"), QJsonArray::fromStringList(hiddenItems)},
            {QStringLiteral("startSearch"), startSearch},
            {QStringLiteral("showPower"), showPower}};
}

TaskbarOptions TaskbarOptions::saved()
{
    return fromJson(State::load().settings.value(QLatin1String(kTaskbarOptionsKey)).toObject());
}

namespace taskbaroptions {

namespace {
const QString kBalloonArt = QStringLiteral("widgets/xp-notify.svg");
const QString kBalloonArtOff = QStringLiteral("widgets/xp-notify.svg.off");   // (not a name KSvg looks for)
} // namespace

QString panelThemeDir(const Look &look)
{
    return paths::localShare() + QLatin1String("/plasma/desktoptheme/") + look.id + QLatin1String("-taskbar");
}

bool setBalloonArt(const QString &dir, bool balloons)
{
    const QString on = QDir(dir).filePath(kBalloonArt), off = QDir(dir).filePath(kBalloonArtOff);
    const QString from = balloons ? off : on, to = balloons ? on : off;
    if (!QFileInfo::exists(from))
        return false;   // (already so, or a look without balloon art)
    QFile::remove(to);
    return QFile::rename(from, to);
}

bool applyWidgets(Session &session, const TaskbarOptions &o, QString *error)
{
    const QVariantMap values{{QStringLiteral("GROUP"), o.groupSimilar},
                             {QStringLiteral("HIDDEN"), o.hideInactive ? o.hiddenItems : QStringList()},
                             {QStringLiteral("SEARCH"), o.startSearch},
                             {QStringLiteral("BALLOONS"), o.balloons},
                             {QStringLiteral("POWER"), o.showPower},
                             {QStringLiteral("START"), QLatin1String(kStartPlasmoidId)}};
    return session.script(scriptFrom(QStringLiteral("taskbar-options"), values), error).has_value();
}

bool apply(Session &session, const Look &look, const TaskbarOptions &o, QString *error)
{
    if (!applyWidgets(session, o, error))
        return false;
    const QString dir = panelThemeDir(look);
    const bool wants = o.balloons;
    const bool has = QFileInfo::exists(QDir(dir).filePath(kBalloonArt));
    const bool hasOff = QFileInfo::exists(QDir(dir).filePath(kBalloonArtOff));
    if ((wants && hasOff) || (!wants && has)) {
        // KSvg caches the theme by name in a running shell: switched while
        // it's down, its caches gone (as apply does for the taskbar theme).
        session.restartPlasmaShell([&] {
            setBalloonArt(dir, wants);
            const QString cache = paths::home() + QLatin1String("/.cache/");
            QFile::remove(cache + QLatin1String("plasma_theme_") + look.id + QLatin1String("-taskbar.kcache"));
            QFile::remove(cache + QLatin1String("ksvg-elements"));
        });
        // (The widgets again, through the new shell: it read its config anew.)
        applyWidgets(session, o, nullptr);
    }
    return true;
}

static QString pluginName(const QString &id)
{
    const QString meta = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                QLatin1String("plasma/plasmoids/") + id + QLatin1String("/metadata.json"));
    QFile f(meta);
    if (!meta.isEmpty() && f.open(QIODevice::ReadOnly)) {
        const QString name = QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("KPlugin")).toObject()
                                 .value(QLatin1String("Name")).toString();
        if (!name.isEmpty())
            return name;
    }
    // Plasma's own tray widgets are built in (6.5+): their known names.
    static const QHash<QString, QString> known{
        {QStringLiteral("org.kde.plasma.volume"), QStringLiteral("Volume")},
        {QStringLiteral("org.kde.plasma.networkmanagement"), QStringLiteral("Network")},
        {QStringLiteral("org.kde.plasma.bluetooth"), QStringLiteral("Bluetooth")},
        {QStringLiteral("org.kde.plasma.battery"), QStringLiteral("Power and Battery")},
        {QStringLiteral("org.kde.plasma.brightness"), QStringLiteral("Brightness and Color")},
        {QStringLiteral("org.kde.plasma.clipboard"), QStringLiteral("Clipboard")},
        {QStringLiteral("org.kde.plasma.devicenotifier"), QStringLiteral("Disks & Devices")},
        {QStringLiteral("org.kde.plasma.notifications"), QStringLiteral("Notifications")},
        {QStringLiteral("org.kde.plasma.mediacontroller"), QStringLiteral("Media Player")},
        {QStringLiteral("org.kde.plasma.keyboardlayout"), QStringLiteral("Keyboard Layout")},
        {QStringLiteral("org.kde.plasma.keyboardindicator"), QStringLiteral("Keyboard Indicator")},
        {QStringLiteral("org.kde.plasma.cameraindicator"), QStringLiteral("Camera Indicator")},
        {QStringLiteral("org.kde.plasma.manage-inputmethod"), QStringLiteral("Input Method")},
        {QStringLiteral("org.kde.plasma.weather"), QStringLiteral("Weather Report")},
        {QStringLiteral("org.kde.plasma.dwellclicker"), QStringLiteral("Dwell Click")},
        {QStringLiteral("org.kde.plasma.printmanager"), QStringLiteral("Printers")},
        {QStringLiteral("org.kde.kdeconnect"), QStringLiteral("KDE Connect")},
        {QStringLiteral("org.kde.kscreen"), QStringLiteral("Display Configuration")},
    };
    return known.value(id, id.section(QLatin1Char('.'), -1));
}

QList<TrayEntry> trayEntries()
{
    QList<TrayEntry> out;
    QSet<QString> seen;
    // The tray's widgets, as its config knows them.
    const QString rc = paths::config() + QLatin1String("/plasma-org.kde.plasma.desktop-appletsrc");
    QFile f(rc);
    if (f.open(QIODevice::ReadOnly)) {
        for (const QString &line : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'))) {
            if (!line.startsWith(QLatin1String("knownItems=")) && !line.startsWith(QLatin1String("extraItems=")))
                continue;
            for (const QString &id : line.section(QLatin1Char('='), 1).split(QLatin1Char(','), Qt::SkipEmptyParts))
                if (!seen.contains(id) && id != QLatin1String("org.kde.plasma.notifications")) {
                    seen.insert(id);
                    out.append({id, pluginName(id)});
                }
        }
    }
    // The programs' icons there now (StatusNotifierItem), by the id the
    // tray hides them by.
    QDBusInterface watcher(QStringLiteral("org.kde.StatusNotifierWatcher"), QStringLiteral("/StatusNotifierWatcher"),
                           QStringLiteral("org.kde.StatusNotifierWatcher"));
    const QStringList items = watcher.property("RegisteredStatusNotifierItems").toStringList();
    for (const QString &item : items) {
        const int slash = item.indexOf(QLatin1Char('/'));
        const QString service = slash > 0 ? item.left(slash) : item;
        const QString path = slash > 0 ? item.mid(slash) : QStringLiteral("/StatusNotifierItem");
        QDBusInterface sni(service, path, QStringLiteral("org.kde.StatusNotifierItem"));
        const QString id = sni.property("Id").toString();
        if (id.isEmpty() || seen.contains(id))
            continue;
        seen.insert(id);
        const QString title = sni.property("Title").toString();
        out.append({id, title.isEmpty() ? id : title});
    }
    std::sort(out.begin(), out.end(), [](const TrayEntry &a, const TrayEntry &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return out;
}

} // namespace taskbaroptions
} // namespace xpl
