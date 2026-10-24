#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# XPlasma-Setup-Linux-x64: the wizard with a tar payload, its offset (8
# bytes, little-endian), and "XPLSETUP" appended (src/app/wizard/main.cpp).
#
#   ./package.sh linux   writes build/XPlasma-Setup-Linux-x64
#
# All or nothing: the payload must hold both styles and the widgets of every
# Plasma series in forks.json.
set -eu
usage="usage: $0 linux"
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
mode="$1"
root="$(cd "$(dirname "$0")" && pwd)"
case "$mode" in
  linux) from="$root/build/$mode"; out="$root/build/XPlasma-Setup-Linux-x64" ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
for f in bin/xplasma bin/xplasma-edit bin/xplasma-power bin/xplasma-service bin/xplasma-setup \
         lib/xplasma/qt6/styles/libxplasma.so lib/xplasma/qt5/styles/libxplasma.so \
         lib/xplasma/qt6/org.kde.kdecoration3/fyi.hotsocket.xplasma.decoration.so; do
  [ -f "$from/$f" ] || { echo "no $f in $from: run ./build.sh $mode first" >&2; exit 1; }
done
# (forks.json's series are its top-level keys, one per line: ` "6.6": {`.)
all_series="$(sed -n 's/^ "\([0-9.]*\)": {$/\1/p' "$root/src/app/overrides/forks.json")"
[ -n "$all_series" ] || { echo "package: no Plasma series found in forks.json" >&2; exit 1; }
for series in $all_series; do
  [ -d "$from/lib/xplasma/forks/$series/plasma/applets" ] || {
    echo "no Plasma $series widgets in $from: a release carries every series" >&2; exit 1;
  }
done
tar="$(mktemp)"
trap 'rm -f "$tar" "$out.new"' EXIT
tar -C "$from" -cf "$tar" bin/xplasma bin/xplasma-edit bin/xplasma-power bin/xplasma-service lib share
cp "$from/bin/xplasma-setup" "$out.new"
offset=$(wc -c < "$out.new" | tr -d '[:space:]')
cat "$tar" >> "$out.new"
# The offset, a byte at a time, lowest first.
n=$offset
i=0
while [ $i -lt 8 ]; do
  printf "\\$(printf %03o $((n % 256)))" >> "$out.new"
  n=$((n / 256))
  i=$((i + 1))
done
printf 'XPLSETUP' >> "$out.new"
chmod +x "$out.new"
mv "$out.new" "$out"
echo "$out ($(wc -c < "$out" | awk '{ printf "%.1f MB", $1 / 1048576 }')), XPlasma from $from"
