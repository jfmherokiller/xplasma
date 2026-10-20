#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build/stage the app and style plugins, and optionally native Plasma widgets.
# The target is always named: there is no default.
#   ./build.sh native [PLASMA_SERIES...]   host libraries, Qt 6 + Qt 5
#   ./build.sh linux                       Linux Qt 6 + Qt 5 with isolated SDK
#   ./build.sh dev|release                 legacy container builds (release CI)
# QT_MAJORS=6 shortens an iteration, but leaves the stage non-installable.
# linux builds and checks the app and styles, but stages nothing until it can
# also cross-build every Plasma series' widgets: a release is all or nothing.
set -eu
usage="usage: $0 native [PLASMA_SERIES...] | linux | dev | release"
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
mode="$1"
shift
root="$(cd "$(dirname "$0")" && pwd)"
case "$mode" in
  native|linux) ;;
  dev)     image=localhost/xplasma-dev:3.8.1x; prefix6=; prefix5= ;;
  release) image=localhost/xplasma-release:2;  prefix6='$QT6_DIR'; prefix5='$QT5_DIR' ;;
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
    cmake --build "$root/build/native-qt$m"
  done
  stage_begin
  for m in ${QT_MAJORS:-6 5}; do
    cmake --install "$root/build/native-qt$m" --prefix "$stage"
  done
  if [ "$#" -gt 0 ]; then
    XPLASMA="$stage/bin/xplasma" CONTAINER=native "$root/build-forks.sh" "$@"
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
  : "${XPLASMA_HOST_CC:?set the absolute path to native Clang}"
  : "${XPLASMA_HOST_CXX:?set the absolute path to native Clang++}"
  "$root/sdk-linux.sh"
  sdk="${XPLASMA_SDK_HOME:-$root/build/sdk}"
  sysroot="$sdk/rocky9/sysroot"
  qt6="$sysroot/opt/qt/6.6.3/gcc_64"
  qt5="$sysroot/opt/qt/5.15.2/gcc_64"
  export PKG_CONFIG_SYSROOT_DIR="$sysroot"
  export PKG_CONFIG_LIBDIR="$sysroot/usr/lib64/pkgconfig:$sysroot/usr/share/pkgconfig:$qt6/lib/pkgconfig:$qt5/lib/pkgconfig"
  unset PKG_CONFIG_PATH
  for m in ${QT_MAJORS:-6 5}; do
    case "$m" in
      6) qt="$qt6"; set -- "-DQT_HOST_PATH=$sdk/host-qt-6.6.3-build" ;;
      5) qt="$qt5"
         if [ -z "${XPLASMA_QT5_HOST_BIN:-}" ]; then
           command -v moc-qt5 >/dev/null 2>&1 || { echo "Install native Qt 5 build tools or set XPLASMA_QT5_HOST_BIN" >&2; exit 1; }
           XPLASMA_QT5_HOST_BIN="$(dirname "$(realpath "$(command -v moc-qt5)")")"
         fi
         set -- "-DXPLASMA_QT5_HOST_BIN=$XPLASMA_QT5_HOST_BIN" ;;
      *) echo "unknown Qt major: $m" >&2; exit 2 ;;
    esac
    cmake --fresh -S "$root" -B "$root/build/linux-qt$m" -G Ninja -DQT_MAJOR="$m" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_TOOLCHAIN_FILE="$root/cmake/toolchains/linux-x86_64-clang.cmake" \
          -DXPLASMA_LINUX_SYSROOT="$sysroot" -DXPLASMA_HOST_CC="$XPLASMA_HOST_CC" \
          -DXPLASMA_HOST_CXX="$XPLASMA_HOST_CXX" -DCMAKE_PREFIX_PATH="$qt" \
          "$@" -DCMAKE_INSTALL_PREFIX="$root/build/linux"
    cmake --build "$root/build/linux-qt$m" --parallel "${JOBS:-3}"
    "$root/check-abi.sh" "$root/build/linux-qt$m/libxplasma.so"
  done
  echo "build/linux-qt{6,5} built and checked; build/linux not staged:" >&2
  echo "Plasma's widgets can't be cross-built yet, and a release is all or nothing" >&2
  exit 1
else
  [ "$#" -eq 0 ] || { echo "Plasma series are supported only for native builds" >&2; exit 2; }
  # The old container path is kept for the existing release CI until its
  # cross-toolchain replacement is ready. Docker writes as the invoking user.
  container="${CONTAINER:-podman}"
  as_user=
  [ "$container" = docker ] && as_user="--user $(id -u):$(id -g) -e HOME=/tmp"
  "$container" run --rm $as_user -v "$root:/src" -w /src "$image" sh -ec "
for m in 6 5; do
  if [ \$m = 6 ]; then qt=$prefix6; else qt=$prefix5; fi
  cmake -S . -B build/$mode-qt\$m -G Ninja -DQT_MAJOR=\$m \
        -DCMAKE_BUILD_TYPE=$( [ "$mode" = release ] && echo Release || echo RelWithDebInfo ) \
        \${qt:+-DCMAKE_PREFIX_PATH=\$qt} -DCMAKE_INSTALL_PREFIX=/src/build/$mode >/dev/null
  cmake --build build/$mode-qt\$m
  cmake --install build/$mode-qt\$m >/dev/null
done"
  # Legacy release CI builds the forks separately and then stages them here.
  rm -rf "$root/build/$mode/lib/xplasma/forks"
  for out in "$root"/build/plasma/*/out; do
    [ -d "$out/plasma/applets" ] || continue
    series="$(basename "$(dirname "$out")")"
    mkdir -p "$root/build/$mode/lib/xplasma/forks/$series"
    cp -a "$out/plasma" "$root/build/$mode/lib/xplasma/forks/$series/"
  done
  if [ "$mode" = release ]; then
    for m in 6 5; do "$root/check-abi.sh" "$root/build/$mode/lib/xplasma/qt$m/styles/libxplasma.so"; done
  fi
fi
echo "installed into build/$mode"
