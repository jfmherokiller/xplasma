#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build/stage the app, the style plugins and Plasma's widgets as XPlasma
# builds them. The target is always named: there is no default.
#   ./build.sh native [PLASMA_SERIES...]   host libraries, Qt 6 + Qt 5
#   ./build.sh linux                       the Linux release: app, both styles
#                                          and every series' widgets, cross-built
#                                          against pinned SDKs (cmake/sdk/)
# QT_MAJORS=6 shortens an iteration, but leaves the stage non-installable
# (linux: unstaged, since a release is all or nothing).
set -eu
usage="usage: $0 native [PLASMA_SERIES...] | linux"
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
mode="$1"
shift
root="$(cd "$(dirname "$0")" && pwd)"
. "$root/cmake/jobs.sh"
case "$mode" in
  native|linux) ;;
  *) echo "$usage" >&2; exit 2 ;;
esac

stage_begin() {
  stage_dest="$root/build/$mode"
  previous="$root/build/.$mode-previous.$$"
  [ ! -e "$previous" ] || { echo "old staging backup still exists: $previous" >&2; exit 1; }
  stage="$(mktemp -d "$root/build/.$mode-stage.XXXXXX")"
  trap 'rm -rf "$stage"; if [ -d "$previous" ]; then
    if [ -e "$stage_dest" ]; then rm -rf "$previous"; else mv "$previous" "$stage_dest"; fi
  fi' EXIT
  trap 'exit 1' HUP INT TERM
}
stage_commit() {
  [ ! -e "$stage_dest" ] || mv "$stage_dest" "$previous"
  mv "$stage" "$stage_dest"
  rm -rf "$previous"
  trap - EXIT HUP INT TERM
}
if [ "$mode" = native ]; then
  for m in ${QT_MAJORS:-6 5}; do
    case "$m" in 6|5) ;; *) echo "unknown Qt major: $m" >&2; exit 2 ;; esac
    cmake -S "$root" -B "$root/build/native-qt$m" -G Ninja -DQT_MAJOR="$m" \
          -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX="$root/build/native"
    cmake --build "$root/build/native-qt$m" --parallel "$JOBS"
  done
  stage_begin
  for m in ${QT_MAJORS:-6 5}; do
    cmake --install "$root/build/native-qt$m" --prefix "$stage"
  done
  if [ "$#" -gt 0 ]; then
    XPLASMA_FORKTOOL="$root/build/native-qt6/src/app/xplasma-forktool" "$root/build-forks.sh" "$@"
    for series in "$@"; do
      out="$root/build/plasma/$series/out/plasma"
      [ -d "$out/applets" ] || { echo "missing Plasma $series build: $out" >&2; exit 1; }
      mkdir -p "$stage/lib/xplasma/forks/$series"
      cp -a "$out" "$stage/lib/xplasma/forks/$series/"
    done
  fi
  stage_commit
elif [ "$mode" = linux ]; then
  [ "$#" -eq 0 ] || { echo "linux builds every Plasma series; it takes none" >&2; exit 2; }
  . "$root/cmake/llvm.sh"
  sdk="${XPLASMA_SDK_HOME:-$root/build/sdk}"
  set -- -DSDK="$sdk" -DHOST_CC="$XPLASMA_HOST_CC" -DHOST_CXX="$XPLASMA_HOST_CXX" -DOBJDUMP="$OBJDUMP" -DJOBS="$JOBS"
  cmake "$@" -P "$root/cmake/sdk/linux.cmake"
  # Every Plasma series' SDK, for its widget forks (forks.json's series are
  # its top-level keys, one per line: ` "6.6": {`).
  for series in $(sed -n 's/^ "\([0-9.]*\)": {$/\1/p' "$root/src/app/overrides/forks.json"); do
    cmake "$@" -DSERIES="$series" -P "$root/cmake/sdk/plasma.cmake"
  done
  set --
  sysroot="$sdk/sysroot"
  qt6="$sysroot/opt/qt/6.8.3/gcc_64"
  qt5="$sysroot/opt/qt/5.15.2/gcc_64"
  export PKG_CONFIG_SYSROOT_DIR="$sysroot"
  export PKG_CONFIG_LIBDIR="$sysroot/usr/lib64/pkgconfig:$qt6/lib/pkgconfig:$qt5/lib/pkgconfig"
  unset PKG_CONFIG_PATH
  for m in ${QT_MAJORS:-6 5}; do
    case "$m" in
      6) qt="$qt6"; set -- "-DQT_HOST_PATH=$sdk/host/qt-6.8.3" ;;
      5) qt="$qt5"; set -- "-DXPLASMA_QT5_MOC=$sdk/host/build/qt5-moc/moc" ;;
      *) echo "unknown Qt major: $m" >&2; exit 2 ;;
    esac
    # (From scratch only when the SDK or the compiler changed: the cache
    # holds paths into both.)
    id="$(cat "$sysroot/.xplasma-sdk-id") $XPLASMA_HOST_CC"
    fresh=
    [ "$(cat "$root/build/linux-qt$m/.xplasma-sdk-id" 2>/dev/null)" = "$id" ] || fresh=--fresh
    cmake $fresh -S "$root" -B "$root/build/linux-qt$m" -G Ninja -DQT_MAJOR="$m" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_TOOLCHAIN_FILE="$root/cmake/toolchains/linux-x86_64-clang.cmake" \
          -DXPLASMA_LINUX_SYSROOT="$sysroot" -DXPLASMA_HOST_CC="$XPLASMA_HOST_CC" \
          -DXPLASMA_HOST_CXX="$XPLASMA_HOST_CXX" -DCMAKE_PREFIX_PATH="$qt" \
          "$@" -DCMAKE_INSTALL_PREFIX="$root/build/linux"
    printf '%s\n' "$id" > "$root/build/linux-qt$m/.xplasma-sdk-id"
    cmake --build "$root/build/linux-qt$m" --parallel "$JOBS"
    "$root/check-abi.sh" "$root/build/linux-qt$m/libxplasma.so"
    # (and the window decoration, Qt 6's: one build for every Plasma)
    if [ "$m" = 6 ]; then
      "$root/check-abi.sh" "$root/build/linux-qt6/src/decoration/fyi.hotsocket.xplasma.decoration.so"
    fi
  done
  # Every series' widget forks, each against its own SDK.
  for series in $(sed -n 's/^ "\([0-9.]*\)": {$/\1/p' "$root/src/app/overrides/forks.json"); do
    cmake -DROOT="$root" -DSDK="$sdk" -DSERIES="$series" -DHOST_QT=6.8.3 -DHOST_CC="$XPLASMA_HOST_CC" \
          -DHOST_CXX="$XPLASMA_HOST_CXX" -DOBJDUMP="$OBJDUMP" -DJOBS="$JOBS" -P "$root/cmake/forks.cmake"
  done
  # The release: the app, both styles, every series' forks -- all or nothing.
  for m in 6 5; do
    case " ${QT_MAJORS:-6 5} " in
      *" $m "*) ;;
      *) echo "QT_MAJORS=${QT_MAJORS:-}: build/linux not staged (a release has both styles)" >&2; exit 1 ;;
    esac
  done
  stage_begin
  for m in 6 5; do
    cmake --install "$root/build/linux-qt$m" --prefix "$stage" >/dev/null
  done
  for series in $(sed -n 's/^ "\([0-9.]*\)": {$/\1/p' "$root/src/app/overrides/forks.json"); do
    out="$root/build/linux-forks/$series/out/plasma"
    [ -d "$out/applets" ] || { echo "missing Plasma $series forks: $out" >&2; exit 1; }
    mkdir -p "$stage/lib/xplasma/forks/$series"
    cp -a "$out" "$stage/lib/xplasma/forks/$series/"
  done
  stage_commit
fi
echo "installed into build/$mode"
