#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# XPlasma's builds of Plasma's own widgets, one per Plasma series (see
# src/app/forks.h): the tray, notifications, task manager and panel that Plasma
# 6.5+ builds into its plugins, patched as XPlasma patches the packaged ones.
# Native: against this machine's Qt and KDE, for this machine. (The Linux
# release cross-builds them itself, against pinned SDKs: cmake/forks.cmake.)
#
#   ./build-forks.sh SERIES...        e.g. ./build-forks.sh 6.6
#   JOBS=4 ./build-forks.sh 6.8       compiling at most 4 at a time
#
# For each series, under build/plasma/SERIES/:
#   src/       the pinned upstream tarballs, downloaded once, checked against
#              their SHA-256 (src/app/overrides/forks.json) every run
#   pristine/  unpacked once
#   work/      the patched source: xplasma-forktool fork-sources writes only the
#              files whose content changed, so the build is incremental
#   build/     incremental build trees (configured once per pinned source)
#   out/plasma/applets/  only the current targets, replaced after success
#
# XPLASMA_FORKTOOL names a built xplasma-forktool to use; without it, a native
# one is built in build/native-qt6. FORKS_PREPARE_ONLY=1 stops at the patched
# source.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
# (Every hardware thread, a gigabyte of memory each: cmake/jobs.sh.)
. "$here/cmake/jobs.sh"
xplasma="${XPLASMA_FORKTOOL:-$here/build/native-qt6/src/app/xplasma-forktool}"
[ $# -gt 0 ] || { echo "usage: $0 SERIES..." >&2; exit 2; }
if [ -z "${XPLASMA_FORKTOOL:-}" ]; then
    cmake -S "$here" -B "$here/build/native-qt6" -G Ninja -DQT_MAJOR=6 -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build "$here/build/native-qt6" --target xplasma-forktool
fi

for series in "$@"; do
    root="$here/build/plasma/$series"
    info="$("$xplasma" fork-info "$series")"
    mkdir -p "$root/src" "$root/pristine" "$root/work" "$root/build"

    # The sources: fetched once, checked every time, unpacked once.
    printf '%s\n' "$info" | awk '$1 == "source" { print $2, $3, $4 }' | while read -r project version sha; do
        tarball="$root/src/$project-$version.tar.xz"
        if [ ! -f "$tarball" ]; then
            echo "fetching $project $version"
            # (KDE's betas, x.y.90 and up, are under unstable/)
            case "$version" in *.9[0-9]) where=unstable ;; *) where=stable ;; esac
            curl -fsSL -o "$tarball.part" "https://download.kde.org/$where/plasma/$version/$project-$version.tar.xz"
            mv "$tarball.part" "$tarball"
        fi
        if command -v sha256sum >/dev/null 2>&1; then
            echo "$sha  $tarball" | sha256sum -c --quiet - || { echo "build-forks: $tarball doesn't match its checksum" >&2; exit 1; }
        else
            [ "$(sha256 -q "$tarball")" = "$sha" ] || { echo "build-forks: $tarball doesn't match its checksum" >&2; exit 1; }
        fi
        [ -d "$root/pristine/$project-$version" ] || tar xJf "$tarball" -C "$root/pristine"
    done

    # The patched source.
    "$xplasma" fork-sources "$series" "$root/pristine" "$root/work"
    [ "${FORKS_PREPARE_ONLY:-0}" = 1 ] && continue
    fresh="$(mktemp -d "$root/.out.XXXXXX")"
    previous="$root/.out.previous.$$"
    mkdir -p "$fresh/plasma/applets"
    trap 'rm -rf "$fresh"; if [ -d "$previous" ]; then
        if [ -e "$root/out" ]; then rm -rf "$previous"; else mv "$previous" "$root/out"; fi
    fi' EXIT
    trap 'exit 1' HUP INT TERM

    # Only XPlasma's targets, per project.
    for project in $(printf '%s\n' "$info" | awk '$1 == "target" { print $2 }' | sort -u); do
        version="$(printf '%s\n' "$info" | awk -v p="$project" '$1 == "source" && $2 == p { print $3 }')"
        targets="$(printf '%s\n' "$info" | awk -v p="$project" '$1 == "target" && $2 == p { print $3 }' | tr '\n' ' ')"
        echo "building $project $version: $targets"
        # (Configured once per pinned source: Ninja reruns CMake itself if the
        # project's CMake files change, and a tree keeps the source it was
        # made from, so a new pin starts it afresh.)
        build="$root/build/$project"
        source="$root/work/$project-$version"
        if [ ! -f "$build/build.ninja" ] || [ "$(cat "$build/.xplasma-id" 2>/dev/null)" != "$source" ]; then
            restart=
            [ ! -f "$build/CMakeCache.txt" ] || restart=--fresh
            cmake $restart -S "$source" -B "$build" -G Ninja \
                  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DBUILD_KCM_TABLET=OFF \
                  > "$build.configure.log" 2>&1 \
                || { tail -30 "$build.configure.log"; exit 1; }
            printf '%s\n' "$source" > "$build/.xplasma-id"
        fi
        cmake --build "$root/build/$project" --target $targets -- -j"$JOBS"
        for target in $targets; do
            cp -p "$root/build/$project/bin/plasma/applets/$target.so" "$fresh/plasma/applets/"
        done
    done

    [ ! -e "$previous" ] || { echo "old fork output backup still exists: $previous" >&2; exit 1; }
    [ ! -e "$root/out" ] || mv "$root/out" "$previous"
    mv "$fresh" "$root/out"
    rm -rf "$previous"
    trap - EXIT HUP INT TERM
done
