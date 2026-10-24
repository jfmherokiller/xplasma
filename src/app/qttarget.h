// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Qt apps' widgets: XPlasma's style plugin, drawing the look itself.
//
// The plugin ships prebuilt for Qt 6 and Qt 5 (each against the oldest Qt of
// its major, so it loads into every newer one) and goes into
// ~/.local/lib/qt<N>/plugins, which the session's QT_PLUGIN_PATH names. The
// look it draws is a frozen, content-addressed copy under
// ~/.local/share/xplasma/active -- every running app reads it, so it never
// changes under them -- named by ~/.config/xplasmarc, which the plugin
// watches: a new apply reaches running apps. Flatpak's Qt 6 apps get the
// same plugin as a runtime extension (flatpak.h).
#include "app/look.h"
#include "app/session.h"
#include "app/state.h"

#include <QStringList>

namespace xpl::qtstyle {

constexpr const char *kStyleKey = "XPlasma";

bool apply(Session &session, const Look &look, State &state, QStringList *log, QString *error = nullptr);
// The look frozen and named by xplasmarc, and the plugin path set: what both
// plugins -- the style, and KWin's window decoration -- read. (apply does
// this too.)
bool publishLook(Session &session, const Look &look, QString *error = nullptr);

// KWin's window decoration (src/decoration), in XPlasma's Qt 6 plugin root
// beside the style: where KWin, through the same QT_PLUGIN_PATH, finds it.
QString installedDecoration();
bool installDecoration(QString *error = nullptr);
// At login, before KWin starts: the installed copy caught up with the one
// this XPlasma ships, and what KWin will load this session remembered
// (decorationChangedSinceLogin).
void refreshDecoration();
// Whether the installed decoration isn't the one KWin loaded at login: a
// running KWin keeps the code it loaded until the next one.
bool decorationChangedSinceLogin();

// The session's QT_PLUGIN_PATH, now and at every login, naming XPlasma's
// plugin roots ahead of the system's: the style's, and where Plasma's
// widgets as XPlasma builds them go (forks.h).
bool ensurePluginPath(Session &session, QString *error = nullptr);
// At login: the Flatpak style extension caught up with the runtimes
// installed (one added since, or gone), while XPlasma's style is applied.
// *what says what changed, if anything.
void refreshFlatpak(Session &session, QString *what);
// Back to the widget style the user had; the plugins, the frozen looks and
// the environment hook gone.
void revert(Session &session, State &state, QStringList *log);

// The frozen copy the plugin reads: the style itself, or the Classic scheme
// as a .theme.
QString freeze(const Look &look, QString *error = nullptr);

} // namespace xpl::qtstyle
