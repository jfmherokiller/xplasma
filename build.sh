#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build/stage the app, the style plugins and Plasma's widgets as XPlasma
# builds them. The target is always named: there is no default.
#   ./build.sh native [PLASMA_SERIES...]   host libraries, Qt 6 + Qt 5
#   ./build.sh linux                       the Linux release: app, both styles
#                                          and every series' widgets, cross-built
#                                          against pinned SDKs (cmake/sdk/)
#   ./build.sh dev|release                 legacy container builds (release CI)
# QT_MAJORS=6 shortens an iteration, but leaves the stage non-installable
# (linux: unstaged, since a release is all or nothing).
set -eu
usage="usage: $0 native [PLASMA_SERIES...] | linux | dev | release"
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
mode="$1"
shift
root="$(cd "$(dirname "$0")" && pwd)"
. "$root/cmake/jobs.sh"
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
    cmake --build "$root/build/native-qt$m" --parallel "$JOBS"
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
  # A host Clang that can target Linux: one Clang serves every target, but it
  # must bring its own freestanding headers (stddef.h & co.), which glibc
  # expects from the compiler. FreeBSD's base Clang leaves them out (its libc
  # has them), so there it's a ports LLVM (llvmNN). LLD and the LLVM binary
  # tools come from beside it. XPLASMA_HOST_CC (and _CXX) pick one instead.
  usable_clang() {
    [ -x "$1" ] && [ -f "$("$1" -print-resource-dir)/include/stddef.h" ] &&
      [ -x "$("$1" -print-prog-name=ld.lld)" ]
  }
  if [ -n "${XPLASMA_HOST_CC:-}" ]; then
    usable_clang "$XPLASMA_HOST_CC" || { echo "XPLASMA_HOST_CC=$XPLASMA_HOST_CC lacks its stddef.h or ld.lld" >&2; exit 1; }
  else
    for name in clang $(seq 40 -1 14 | sed 's/^/clang-/') $(seq 40 -1 14 | sed 's/^/clang/'); do
      cc="$(command -v "$name" 2>/dev/null)" || continue
      usable_clang "$cc" && { XPLASMA_HOST_CC="$cc"; break; }
    done
    [ -n "${XPLASMA_HOST_CC:-}" ] || {
      echo "no Clang with its own stddef.h and ld.lld (FreeBSD: pkg install llvm19)" >&2; exit 1;
    }
  fi
  : "${XPLASMA_HOST_CXX:=$(dirname "$XPLASMA_HOST_CC")/$(basename "$XPLASMA_HOST_CC" | sed 's/clang/clang++/')}"
  [ -x "$XPLASMA_HOST_CXX" ] || { echo "no $XPLASMA_HOST_CXX beside $XPLASMA_HOST_CC" >&2; exit 1; }
  OBJDUMP="$("$XPLASMA_HOST_CC" -print-prog-name=llvm-objdump)"
  CXXFILT="$("$XPLASMA_HOST_CC" -print-prog-name=llvm-cxxfilt)"
  # (A distribution may package these apart from Clang: openSUSE's llvm.)
  for tool in "$OBJDUMP" "$CXXFILT"; do
    command -v "$tool" >/dev/null 2>&1 || { echo "no $tool beside $XPLASMA_HOST_CC: install LLVM's tools" >&2; exit 1; }
  done
  OBJDUMP="$(command -v "$OBJDUMP")" CXXFILT="$(command -v "$CXXFILT")"
  export OBJDUMP CXXFILT
  echo "host compiler: $XPLASMA_HOST_CC"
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
