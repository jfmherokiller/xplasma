#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install a native build (./build.sh native) onto this machine. (The Linux
# release installs through its Setup wizard: ./package.sh linux.)
#
#   ./install.sh native [PREFIX]      PREFIX defaults to ~/.local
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
if [ -x "$prefix/bin/xplasma" ]; then
  old=$("$prefix/bin/xplasma" --version 2>/dev/null | awk '{ v = $NF } END { print v }') || old=0
  case "$old" in ''|*[!0-9]*) old=0 ;; esac
fi
mkdir -p "$prefix/bin" "$prefix/lib/xplasma" "$prefix/share/applications"
# (A fresh name, then a rename: a running editor keeps its old binary.)
for f in xplasma xplasma-edit xplasma-power xplasma-service; do
  cp "$from/bin/$f" "$prefix/bin/.$f.new" && mv -f "$prefix/bin/.$f.new" "$prefix/bin/$f"
done
for m in 6 5; do
  d="$prefix/lib/xplasma/qt$m/styles"
  mkdir -p "$d"
  cp "$from/lib/xplasma/qt$m/styles/libxplasma.so" "$d/.libxplasma.so.new" && mv -f "$d/.libxplasma.so.new" "$d/libxplasma.so"
done
# KWin's window decoration (apply puts it where KWin looks).
deco=qt6/org.kde.kdecoration3/fyi.hotsocket.xplasma.decoration.so
if [ -f "$from/lib/xplasma/$deco" ]; then
  mkdir -p "$prefix/lib/xplasma/${deco%/*}"
  cp "$from/lib/xplasma/$deco" "$prefix/lib/xplasma/$deco.new" && mv -f "$prefix/lib/xplasma/$deco.new" "$prefix/lib/xplasma/$deco"
fi
# The power chooser's Wayland layer-surface plugin, built for this machine
# (when it has LayerShellQt).
if [ -f "$from/lib/xplasma/xplasma-layershell.so" ]; then
  cp "$from/lib/xplasma/xplasma-layershell.so" "$prefix/lib/xplasma/.xplasma-layershell.so.new" &&
    mv -f "$prefix/lib/xplasma/.xplasma-layershell.so.new" "$prefix/lib/xplasma/xplasma-layershell.so"
fi
# XPlasma's builds of Plasma's widgets, per Plasma series (apply picks one).
if [ -d "$from/lib/xplasma/forks" ]; then
  rm -rf "$prefix/lib/xplasma/forks.new"
  cp -r "$from/lib/xplasma/forks" "$prefix/lib/xplasma/forks.new"
  rm -rf "$prefix/lib/xplasma/forks" && mv "$prefix/lib/xplasma/forks.new" "$prefix/lib/xplasma/forks"
fi
# The desktop entries (XPlasma Properties, Date and Time, the Turn Off
# chooser), pointed at the installed programs.
rm -f "$prefix/share/applications/fyi.hotsocket.xplasma.sounds.desktop"   # (retired: now a tab)
for desktop in "$from"/share/applications/*.desktop; do
  sed "s|^Exec=xplasma-|Exec=$prefix/bin/xplasma-|" "$desktop" > "$prefix/share/applications/${desktop##*/}"
done
command -v update-desktop-database >/dev/null && update-desktop-database -q "$prefix/share/applications" || true
# The .themepack file type, so XPlasma Properties opens them.
if [ -f "$from/share/mime/packages/fyi.hotsocket.xplasma.themepack.xml" ]; then
  mkdir -p "$prefix/share/mime/packages"
  cp "$from/share/mime/packages/fyi.hotsocket.xplasma.themepack.xml" "$prefix/share/mime/packages/"
  command -v update-mime-database >/dev/null && update-mime-database "$prefix/share/mime" || true
fi
# What runs at login: the update check (XP's globe when a newer XPlasma is
# out), and XP's text kept to the display's scale.
mkdir -p "$HOME/.config/autostart"
for desktop in "$from"/share/xplasma/autostart/*.desktop; do
  [ -f "$desktop" ] || continue
  sed "s|^Exec=xplasma|Exec=$prefix/bin/xplasma|" "$desktop" > "$HOME/.config/autostart/${desktop##*/}"
done
# The licence and the third-party notices.
if [ -d "$from/share/licenses/xplasma" ]; then
  mkdir -p "$prefix/share/licenses/xplasma"
  cp "$from"/share/licenses/xplasma/* "$prefix/share/licenses/xplasma/"
fi
# What the release replaced left on disk, brought up to this one, as Setup does.
"$prefix/bin/xplasma" migrate "$old"
echo "installed $mode into $prefix"
