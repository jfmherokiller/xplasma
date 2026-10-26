// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Theme packs: a theme as one file to share, in Windows 7's .themepack form
// -- a cabinet holding the .theme and what it uses, laid out as Windows'
// own packs are:
//
//   <Name>.theme
//   DesktopBackground/   its background
//   Cursors/             its pointers
//   Sounds/              its sounds
//   VisualStyles/<dir>/  its visual style, when it's a fan style
//
// the .theme naming them as %ThemeDir%DesktopBackground\..., and what
// Windows XP itself has (Luna, Bliss, XP's pointers) as XP does
// (%SystemRoot%\...), never packed: that comes from each user's own XP media.
//
// Opened, a pack goes into the user's themes as a folder of its own
// (XPlasma Files/Themes/<Name>/), as Windows 7 installs one, the .theme
// finding its files beside it.
#include <QString>

#include <optional>

namespace xpl::themepack {

inline constexpr const char *kSuffix = ".themepack";

// The theme at `themePath` packed into `out`.
bool write(const QString &themePath, const QString &out, QString *error = nullptr);

// What a pack holds: the theme's name (its DisplayName, or its file's).
std::optional<QString> name(const QString &pack, QString *error = nullptr);
// Where the pack's theme goes (whether or not it's there yet).
QString installFolder(const QString &name);
// The pack opened into the user's themes, replacing one of that name only
// if told to: the installed .theme's path.
std::optional<QString> install(const QString &pack, bool replace = false, QString *error = nullptr);

} // namespace xpl::themepack
