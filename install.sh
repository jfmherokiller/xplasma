#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install a native build (./build.sh native) onto this machine. (The Linux
# release installs through its Setup wizard: ./package.sh linux.)
#
#   ./install.sh native [PREFIX]      PREFIX defaults to ~/.local
#   DESTDIR=/pkg ./install.sh native /usr
#                                     stage a system install for a package
#                                     (paths written as PREFIX, files under
#                                     DESTDIR; autostart in /etc/xdg; no
#                                     migration or database updates, which
#                                     the package manager's hooks do)
#
# Copies build/<mode>/ into PREFIX -- bin/xplasma, bin/xplasma-edit, the style
# plugins and the builds of Plasma's widgets under lib/xplasma/, and the
# desktop entries, pointed at the installed editor. (Styling Qt apps is `xplasma apply`'s job: it copies
# the plugin to where the session's Qt looks.)
set -eu
[ "$#" -gt 0 ] || { echo "usage: $0 native [PREFIX]" >&2; exit 2; }
mode="$1"
case "$mode" in
  native) ;;
  *) echo "install.sh requires a build for this host; $mode is not installable" >&2; exit 2 ;;
esac
prefix="${2:-$HOME/.local}"
destdir="${DESTDIR:-}"
dest="$destdir$prefix"   # where files go; $prefix is where they'll be
root="$(cd "$(dirname "$0")" && pwd)"
from="$root/build/$mode"
[ -x "$from/bin/xplasma" ] || { echo "no build in $from: run ./build.sh $mode first" >&2; exit 1; }
for m in 6 5; do
  [ -f "$from/lib/xplasma/qt$m/styles/libxplasma.so" ] || {
    echo "incomplete $mode build: missing Qt $m style plugin (build without QT_MAJORS=6)" >&2; exit 1;
  }
done
# The release being replaced, read as Setup reads it ("xplasma 2"; 0 for none,
# or one from before release numbers): what's on disk is migrated from it.
old=0
if [ -z "$destdir" ] && [ -x "$prefix/bin/xplasma" ]; then
  old=$("$prefix/bin/xplasma" --version 2>/dev/null | awk '{ v = $NF } END { print v }') || old=0
  case "$old" in ''|*[!0-9]*) old=0 ;; esac
fi
mkdir -p "$dest/bin" "$dest/lib/xplasma" "$dest/share/applications"
# (A fresh name, then a rename: a running editor keeps its old binary.)
for f in xplasma xplasma-edit xplasma-power xplasma-service; do
  cp "$from/bin/$f" "$dest/bin/.$f.new" && mv -f "$dest/bin/.$f.new" "$dest/bin/$f"
done
for m in 6 5; do
  d="$dest/lib/xplasma/qt$m/styles"
  mkdir -p "$d"
  cp "$from/lib/xplasma/qt$m/styles/libxplasma.so" "$d/.libxplasma.so.new" && mv -f "$d/.libxplasma.so.new" "$d/libxplasma.so"
done
# KWin's window decoration (apply puts it where KWin looks).
deco=qt6/org.kde.kdecoration3/fyi.hotsocket.xplasma.decoration.so
if [ -f "$from/lib/xplasma/$deco" ]; then
  mkdir -p "$dest/lib/xplasma/${deco%/*}"
  cp "$from/lib/xplasma/$deco" "$dest/lib/xplasma/$deco.new" && mv -f "$dest/lib/xplasma/$deco.new" "$dest/lib/xplasma/$deco"
fi
# The power chooser's Wayland layer-surface plugin, built for this machine
# (when it has LayerShellQt).
if [ -f "$from/lib/xplasma/xplasma-layershell.so" ]; then
  cp "$from/lib/xplasma/xplasma-layershell.so" "$dest/lib/xplasma/.xplasma-layershell.so.new" &&
    mv -f "$dest/lib/xplasma/.xplasma-layershell.so.new" "$dest/lib/xplasma/xplasma-layershell.so"
fi
# XPlasma's builds of Plasma's widgets, per Plasma series (apply picks one).
if [ -d "$from/lib/xplasma/forks" ]; then
  rm -rf "$dest/lib/xplasma/forks.new"
  cp -r "$from/lib/xplasma/forks" "$dest/lib/xplasma/forks.new"
  rm -rf "$dest/lib/xplasma/forks" && mv "$dest/lib/xplasma/forks.new" "$dest/lib/xplasma/forks"
fi
# The desktop entries (XPlasma Properties, Date and Time, the Turn Off
# chooser), pointed at the installed programs.
rm -f "$dest/share/applications/fyi.hotsocket.xplasma.sounds.desktop"   # (retired: now a tab)
for desktop in "$from"/share/applications/*.desktop; do
  sed "s|^Exec=xplasma-|Exec=$prefix/bin/xplasma-|" "$desktop" > "$dest/share/applications/${desktop##*/}"
done
if [ -z "$destdir" ] && command -v update-desktop-database >/dev/null; then
  update-desktop-database -q "$dest/share/applications" || true
fi
# The .themepack file type, so XPlasma Properties opens them.
if [ -f "$from/share/mime/packages/fyi.hotsocket.xplasma.themepack.xml" ]; then
  mkdir -p "$dest/share/mime/packages"
  cp "$from/share/mime/packages/fyi.hotsocket.xplasma.themepack.xml" "$dest/share/mime/packages/"
  [ -n "$destdir" ] || { command -v update-mime-database >/dev/null && update-mime-database "$dest/share/mime"; } || true
fi
# What runs at login: the update check (XP's globe when a newer XPlasma is
# out), and XP's text kept to the display's scale.
autostart="$HOME/.config/autostart"
[ -z "$destdir" ] || autostart="$destdir/etc/xdg/autostart"
mkdir -p "$autostart"
for desktop in "$from"/share/xplasma/autostart/*.desktop; do
  [ -f "$desktop" ] || continue
  sed "s|^Exec=xplasma|Exec=$prefix/bin/xplasma|" "$desktop" > "$autostart/${desktop##*/}"
done
# The licence and the third-party notices.
if [ -d "$from/share/licenses/xplasma" ]; then
  mkdir -p "$dest/share/licenses/xplasma"
  cp "$from"/share/licenses/xplasma/* "$dest/share/licenses/xplasma/"
fi
# What the release replaced left on disk, brought up to this one, as Setup does.
if [ -z "$destdir" ]; then
  "$prefix/bin/xplasma" migrate "$old"
  echo "installed $mode into $prefix"
else
  echo "staged $mode for $prefix in $destdir"
fi
