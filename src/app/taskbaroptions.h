// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The Taskbar and Start Menu options (XPlasma Properties' tab of that name):
// what this fork lets a user take from Plasma's own desktop, each off by
// default so the desktop stays XP's. Kept in State's settings
// (kTaskbarOptionsKey) and put on the taskbar by every apply, so a look
// applied again keeps them.
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace xpl {

class Session;
struct Look;

struct TaskbarOptions
{
    // Notifications as XP's balloons from the tray, one at a time (XP), or
    // as Plasma's popups, stacked above the taskbar.
    bool balloons = true;
    // XP's "Group similar taskbar buttons": a program's windows share one
    // button once the taskbar is full. (XPlasma's default never groups.)
    bool groupSimilar = false;
    // XP's "Hide inactive icons": these tray entries (Plasma's widget ids
    // and status notifier ids) go behind the tray's arrow.
    bool hideInactive = false;
    QStringList hiddenItems;
    // A search box at the foot of the Start menu's program list: type to
    // find programs (Plasma's launcher search; Vista's place for it).
    bool startSearch = false;
    // XP's Power Options "Always show icon on the taskbar": the power meter
    // (Plasma's battery widget, XP's batmeter art) in the tray even on a
    // desktop, for a UPS or a wireless device's battery. Plasma hides it
    // when there's no laptop battery.
    bool showPower = false;

    bool isDefault() const { return *this == TaskbarOptions(); }
    bool operator==(const TaskbarOptions &o) const
    {
        return balloons == o.balloons && groupSimilar == o.groupSimilar && hideInactive == o.hideInactive
               && hiddenItems == o.hiddenItems && startSearch == o.startSearch && showPower == o.showPower;
    }
    bool operator!=(const TaskbarOptions &o) const { return !(*this == o); }
    static TaskbarOptions fromJson(const QJsonObject &object);
    QJsonObject toJson() const;
    // The ones State's settings have (the defaults when it has none).
    static TaskbarOptions saved();
};
constexpr const char *kTaskbarOptionsKey = "taskbarOptions";

namespace taskbaroptions {

// The look's taskbar theme with XP's balloon art, or without it (Plasma's
// popups): the notifications widget draws balloons when the art is there.
// True when that changed anything (Plasma's shell then needs a restart to
// see it).
bool setBalloonArt(const QString &panelThemeDir, bool balloons);
// The installed taskbar theme of `look`.
QString panelThemeDir(const Look &look);

// The options onto the running taskbar's widgets, through Plasma's
// scripting (live, no restart): grouping, hidden tray entries, the Start
// menu's search box.
bool applyWidgets(Session &session, const TaskbarOptions &options, QString *error = nullptr);
// All of it for the applied look, on its own (Properties' Apply when only
// these changed): the widgets, and the balloon art with a shell restart if
// it changed.
bool apply(Session &session, const Look &look, const TaskbarOptions &options, QString *error = nullptr);

// Tray entries a user can hide: the tray's own widgets (Plasma's ids) and
// the programs' icons there now (status notifier ids), each {id, name}.
struct TrayEntry
{
    QString id;
    QString name;
};
QList<TrayEntry> trayEntries();

} // namespace taskbaroptions
} // namespace xpl
