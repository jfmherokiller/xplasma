// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The look XPlasma's plugins draw (the widget style, the window
// decoration): what xplasmarc names, as apply writes it.
#include "core/classic.h"
#include "core/adjust.h"

#include <QString>

#include <optional>
#include <utility>

namespace xpl {

// xplasmarc: in the config folder -- or, in a Flatpak sandbox, whose config
// folder is the app's own, the copy XPlasma keeps beside the frozen look
// (HOST_XDG_DATA_HOME, else ~/.local/share, /xplasma/active), the folder its
// Flatpak permission shows every app, live. That one first there: an
// xplasmarc in the app's own folder is at most a stand-in Flatpak left.
QString xplasmarcPath();

// Where it says the style to draw is: (path, variant). XPLASMA_THEME
// ("/path/Luna.msstyles" or "/path/Luna.msstyles:NORMALMETALLIC_INI")
// overrides it per process, for tests and previews.
std::pair<QString, QString> configuredTheme();

// What it says to draw the style with beyond its file (adjust.h): [Theme]
// Tint= (a TintSpec's text) and Overrides= (JSON); none when it has none.
// XPLASMA_TINT and XPLASMA_OVERRIDES stand in for them per process.
Adjustments configuredAdjustments();

// Windows Classic: the colour scheme a .theme holds. [XPlasma] ScrollWidth
// overrides NonclientMetrics' scroll bar size (what the Python app writes).
std::optional<ClassicScheme> loadScheme(const QString &path);

} // namespace xpl
