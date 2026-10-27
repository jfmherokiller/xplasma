// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Where XPlasma keeps its files, and where the session looks for what it
// writes.
//
// Every path is built from the home directory, never from XDG_* variables:
// what matters is where the *running Plasma session* reads (~/.local/share,
// ~/.config), and it doesn't consult the environment XPlasma was started
// with. Tests move HOME to a scratch directory.
#include <QString>
#include <QStringList>

namespace xpl::paths {

QString home();

// XPlasma's own files.
QString data();          // ~/.local/share/xplasma
// What Setup takes out of Windows XP and Microsoft's packs: Remove's "delete
// what XPlasma took out" clears it, Repair puts it back.
QString windowsFiles();  // data()/Windows
QString themes();        //   .../Themes: Microsoft's .msstyles and .theme files
QString wallpapers();    //   .../Wallpapers
QString windowsCursors();//   .../Cursors
QString windowsSounds(); //   .../Sounds
QString assets();        // data()/assets: release 5's library, before Windows/ (migrated)
QString xpFonts();       //   .../Fonts: XP's fonts, from its media (fontconfig told: xptext)
QString oldXpFonts();    // ~/.local/share/fonts/xp: where they were before (migrated)
// The user's own, kept where their documents are (and backed up): saved
// themes, fan styles, wallpapers, pointer and sound schemes. Never removed.
// (XDG_DOCUMENTS_DIR as ~/.config/user-dirs.dirs has it, else ~/Documents.)
QString documents();
QString userFiles();     // documents()/XPlasma Files
QString userThemes();    //   .../Themes: saved .theme files, fan styles a folder each
QString userWallpapers();//   .../Wallpapers
QString userCursors();   //   .../Cursors: pointer schemes, a folder each with XP's install.inf
QString userSounds();    //   .../Sounds
QString userFonts();     //   .../Fonts: the user's own, visible to every app (fontconfig)
void makeUserFolders();  // each of the above made, empty or not, so it's there to drop things into
QString schemes();       // userThemes()/Color Schemes: saved Classic schemes (.theme)
QString extracted();     // data()/extracted: files taken out of XP's media once (the Start flag...)
QString statePath();     // data()/state.json
QString staging();       // data()/staging: a look's packages, written once, then
                         // renamed into place (beside them, on their filesystem)

// Regenerable, apart from the XP media download.
QString cache();         // ~/.cache/xplasma
QString downloads();     //   .../downloads: the XP ISO and theme packs
QString build();         //   .../build: `xplasma generate`'s packages, to look at

// What the session reads.
QString config();        // ~/.config
QString localShare();    // ~/.local/share

// The system's shared data folders, where Plasma's own packages are:
// XDG_DATA_DIRS (/usr/local/share:/usr/share by default; NixOS's profiles,
// Flatpak's exports...), in order, without the user's own.
QStringList systemData();
// The first of them holding `relative` ("plasma/plasmoids/<id>",
// "icons/breeze"), as a full path; empty if none does.
QString findSystemData(const QString &relative);

// The prebuilt XPlasma style plugin for a Qt major, as this copy of XPlasma
// ships it: <prefix>/lib/xplasma, beside bin/ (in a checkout, build.sh's
// build/<mode>); empty if there isn't one.
QString shippedStylePlugin(int qtMajor);
// The window decoration, likewise (qt6/org.kde.kdecoration3/).
QString shippedDecoration();
// Plasma's widgets as XPlasma builds them for the Plasmas that build them in
// (build-forks.sh): <prefix>/lib/xplasma/forks/<series>/plasma/applets/
// <id>.so; empty if this copy has none.
QString shippedForks();
// The power chooser's Wayland layer-surface plugin (layershell/): the one
// built for a Plasma series (forks/<series>/plasma/xplasma-layershell.so),
// or, series empty, the one built for this machine (xplasma-layershell.so);
// empty if this copy has none.
QString shippedLayerShell(const QString &series);
// Where Qt apps find it: ~/.local/lib/qt<N>/plugins.
QString stylePluginRoot(int qtMajor);

// `dir` and the folders it's in, as long as each is empty, up to (not
// including) `top` -- what's left of a tree once XPlasma's files are out.
void removeEmptyDirs(const QString &dir, const QString &top);

// xp2plasma's, adopted once (see adopt.h).
QString legacyData();    // ~/.local/share/xp2plasma
QString legacyCache();   // ~/.cache/xp2plasma

} // namespace xpl::paths
