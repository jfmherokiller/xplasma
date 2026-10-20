#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Provision a pinned Linux x86_64 / Qt 6.6.3 + Qt 5.15.2 SDK as inert data,
# and build version-matched Qt 6 code generators for the *host*.
# No container, Linux executable, RPM script, or Linuxulator is run here.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
sdk="${XPLASMA_SDK_HOME:-$here/build/sdk}"
manifest="$here/cmake/sdk/linux-x86_64-qt6.6.3.sources"
for tool in curl bsdtar cmake ninja; do
  command -v "$tool" >/dev/null 2>&1 || { echo "sdk-linux: missing host tool: $tool" >&2; exit 1; }
done
hash_file() {
  if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1
  else sha256 -q "$1"
  fi
}
mkdir -p "$sdk/downloads" "$sdk/sources" "$sdk/rocky9/rpms"
while read -r expected url; do
  case "$expected" in ''|\#*) continue ;; esac
  case "$url" in
    *.rpm) dir="$sdk/rocky9/rpms" ;;
    *.tar.xz) dir="$sdk/sources" ;;
    *.7z) dir="$sdk/downloads" ;;
    *) echo "sdk-linux: unknown archive: $url" >&2; exit 1 ;;
  esac
  file="$dir/${url##*/}"
  if [ ! -f "$file" ] || [ "$(hash_file "$file")" != "$expected" ]; then
    echo "fetching ${url##*/}"
    curl -fsSL --retry 2 -o "$file.part" "$url"
    [ "$(hash_file "$file.part")" = "$expected" ] || {
      echo "sdk-linux: checksum mismatch for $url" >&2; exit 1;
    }
    mv "$file.part" "$file"
  fi
done < "$manifest"

source="$sdk/sources/qtbase-everywhere-src-6.6.3"
if [ ! -f "$source/CMakeLists.txt" ]; then
  scratch="$(mktemp -d "$sdk/sources/.qtbase.XXXXXX")"
  bsdtar -xf "$sdk/sources/qtbase-everywhere-src-6.6.3.tar.xz" -C "$scratch"
  mv "$scratch/qtbase-everywhere-src-6.6.3" "$source"
  rmdir "$scratch"
fi
# Qt 6.6 detects FreeBSD 15's inotify shim, but its FreeBSD watcher uses
# kqueue. Disable that false-positive feature on FreeBSD host builds.
set -- -DCMAKE_BUILD_TYPE=Release -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_BENCHMARKS=OFF
[ "$(uname -s)" != FreeBSD ] || set -- "$@" -DFEATURE_inotify=OFF
host_qt="$sdk/host-qt-6.6.3-build"
cmake -S "$source" -B "$host_qt" -G Ninja "$@"
cmake --build "$host_qt" --target host_tools --parallel "${JOBS:-3}"

sysroot="$sdk/rocky9/sysroot"
id="$(hash_file "$manifest")"
if [ ! -f "$sysroot/.xplasma-sdk-id" ] || [ "$(cat "$sysroot/.xplasma-sdk-id")" != "$id" ]; then
  stage="$(mktemp -d "$sdk/rocky9/.sysroot.XXXXXX")"
  previous="$sdk/rocky9/.sysroot.previous.$$"
  trap 'rm -rf "$stage"; if [ -d "$previous" ]; then
    if [ -e "$sysroot" ]; then rm -rf "$previous"; else mv "$previous" "$sysroot"; fi
  fi' EXIT
  trap 'exit 1' HUP INT TERM
  while read -r expected url; do
    case "$url" in *.rpm) bsdtar -xf "$sdk/rocky9/rpms/${url##*/}" -C "$stage" ;; esac
  done < "$manifest"
  # Rocky's filesystem package would supply these merged-/usr links. It is
  # intentionally absent: this sysroot is headers and libraries, not an OS.
  if [ -d "$stage/lib64" ]; then
    cp -a "$stage/lib64/." "$stage/usr/lib64/"
    rm -rf "$stage/lib64"
  fi
  ln -s usr/lib64 "$stage/lib64"
  [ -e "$stage/lib" ] || ln -s usr/lib "$stage/lib"
  mkdir -p "$stage/opt/qt"
  while read -r expected url; do
    case "$url" in *.7z) bsdtar -xf "$sdk/downloads/${url##*/}" -C "$stage/opt/qt" ;; esac
  done < "$manifest"
  qt6="$stage/opt/qt/6.6.3/gcc_64"
  qt5="$stage/opt/qt/5.15.2/gcc_64"
  [ -f "$qt6/lib/cmake/Qt6/Qt6Config.cmake" ] || { echo "sdk-linux: target Qt 6 is incomplete" >&2; exit 1; }
  [ -f "$qt5/lib/cmake/Qt5Core/Qt5CoreConfig.cmake" ] || { echo "sdk-linux: target Qt 5 is incomplete" >&2; exit 1; }
  # The entire target sysroot is inert data: not even the GCC binaries from
  # the development RPMs may accidentally run through the Linuxulator. Host
  # generators and LLVM live outside it; linker inputs need only read access.
  find "$stage" -type f -exec chmod a-x {} +
  touch "$stage/.xplasma-inert"
  printf '%s\n' "$id" > "$stage/.xplasma-sdk-id"
  [ ! -e "$previous" ] || { echo "sdk-linux: old SDK backup exists: $previous" >&2; exit 1; }
  [ ! -e "$sysroot" ] || mv "$sysroot" "$previous"
  mv "$stage" "$sysroot"
  rm -rf "$previous"
  trap - EXIT HUP INT TERM
fi
# Existing SDKs created before whole-tree sanitization must be made inert too.
if [ ! -f "$sysroot/.xplasma-inert" ]; then
  find "$sysroot" -type f -exec chmod a-x {} +
  touch "$sysroot/.xplasma-inert"
fi
printf 'Linux target SDK: %s\nNative Qt tools: %s\n' "$sysroot" "$host_qt"
