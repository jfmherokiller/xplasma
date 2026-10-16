#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# XPlasma's builds of Plasma's own widgets, one per Plasma series (see
# src/app/forks.h): the tray, notifications, task manager and panel that Plasma
# 6.5+ builds into its plugins, patched as XPlasma patches the packaged ones.
#
#   ./build-forks.sh SERIES...        e.g. ./build-forks.sh 6.6
#   JOBS=4 ./build-forks.sh 6.8       compiling at most 4 at a time
#
# For each series, under build/plasma/SERIES/:
#   src/       the pinned upstream tarballs, downloaded once, checked against
#              their SHA-256 (src/app/overrides/forks.json) every run
#   pristine/  unpacked once
#   work/      the patched source: xplasma fork-sources writes only the
#              files whose content changed, so the build is incremental
#   build/     the build trees, kept (configured once; ninja rebuilds what
#              changed, ccache/ the rest)
#   out/plasma/applets/  the plugins -- checked here to use no Qt private
#              API and to need no Qt newer than the series' own floor
#
# Needs podman (CONTAINER=docker for Docker), or CONTAINER=native on FreeBSD,
# and the series' image when using a container
# (containers/plasma-SERIES.Containerfile). The matching XPlasma build is
# brought up to date first (./build.sh dev or native), since the patches it
# applies are built into it. XPLASMA names another xplasma to use instead
# (CI: the release build's, in its container -- ci/xplasma.sh), and then no
# dev build is made. FORKS_PREPARE_ONLY=1 stops at the patched source (CI
# works out from it whether a stored build will do).
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
# Compiling Plasma takes about a gigabyte a job: as many as this machine's
# memory allows, never more than its processors (JOBS overrides).
case "$(uname -s)" in FreeBSD) default_container=native ;; *) default_container=podman ;; esac
container="${CONTAINER:-$default_container}"
if [ "$container" = native ]; then
    jobs="${JOBS:-4}"
else
    jobs="${JOBS:-$(awk '/MemAvailable/ { print int($2 / 1100000) }' /proc/meminfo)}"
    [ "$jobs" -le "$(nproc)" ] || jobs=$(nproc)
fi
[ "${jobs:-0}" -ge 1 ] || jobs=1
# (Docker as the user, not root: build/ stays the user's -- see build.sh)
as_user=
[ "$container" = docker ] && as_user="--user $(id -u):$(id -g) -e HOME=/tmp"
xplasma="${XPLASMA:-$here/build/$([ "$container" = native ] && echo native || echo dev)/bin/xplasma}"
[ $# -gt 0 ] || { echo "usage: $0 SERIES..." >&2; exit 2; }
if [ -z "${XPLASMA:-}" ]; then
    if [ "$container" = native ]; then
        QT_MAJORS=6 "$here/build.sh" native >/dev/null || { echo "build-forks: the native build failed" >&2; exit 1; }
    else
        "$here/build.sh" dev >/dev/null || { echo "build-forks: the dev build failed (./build.sh dev)" >&2; exit 1; }
    fi
fi

for series in "$@"; do
    root="$here/build/plasma/$series"
    info="$("$xplasma" fork-info "$series")"
    image="$(printf '%s\n' "$info" | awk '$1 == "image" { print $2 }')"
    floor="$(printf '%s\n' "$info" | awk '$1 == "qtfloor" { print $2 }')"
    mkdir -p "$root/src" "$root/pristine" "$root/work" "$root/build" "$root/ccache" "$root/out/plasma/applets"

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

    # Only XPlasma's targets, per project.
    for project in $(printf '%s\n' "$info" | awk '$1 == "target" { print $2 }' | sort -u); do
        version="$(printf '%s\n' "$info" | awk -v p="$project" '$1 == "source" && $2 == p { print $3 }')"
        targets="$(printf '%s\n' "$info" | awk -v p="$project" '$1 == "target" && $2 == p { print $3 }' | tr '\n' ' ')"
        echo "building $project $version: $targets"
        if [ "$container" = native ]; then
            if [ ! -f "$root/build/$project/build.ninja" ]; then
                cmake -S "$root/work/$project-$version" -B "$root/build/$project" -G Ninja \
                      -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DBUILD_KCM_TABLET=OFF \
                      > "$root/build/$project.configure.log" 2>&1 \
                    || { tail -30 "$root/build/$project.configure.log"; exit 1; }
            fi
            cmake --build "$root/build/$project" --target $targets -- -j"$jobs"
        else
            "$container" run --rm $as_user -v "$root":/w:z -w /w -e CCACHE_DIR=/w/ccache "$image" sh -c "
            set -e
            if [ ! -f build/$project/build.ninja ]; then
                cmake -S work/$project-$version -B build/$project -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
                      -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache > build/$project.configure.log 2>&1 \
                    || { tail -30 build/$project.configure.log; exit 1; }
            fi
            cmake --build build/$project --target $targets -- -j$jobs"
        fi
        for target in $targets; do
            cp -p "$root/build/$project/bin/plasma/applets/$target.so" "$root/out/plasma/applets/"
        done
    done

    # A native build is tied to this host's Qt and KF versions.
    [ "$container" = native ] && continue
    # The portable plugins: public Qt API only, and nothing past the series' floor.
    status=0
    for so in "$root"/out/plasma/applets/*.so; do
        symbols="$(objdump -T "$so")"
        if printf '%s\n' "$symbols" | grep -q 'PRIVATE_API'; then
            echo "FAIL $(basename "$so"): uses Qt's private API" >&2; status=1
        fi
        newest="$(printf '%s\n' "$symbols" | grep -o '(Qt_6\.[0-9]*)' | tr -d '()' | sed 's/Qt_//' | sort -V | tail -1)"
        if [ -n "$newest" ] && [ "$(printf '%s\n%s\n' "$newest" "$floor" | sort -V | tail -1)" != "$floor" ]; then
            echo "FAIL $(basename "$so"): needs Qt $newest (floor $floor)" >&2; status=1
        fi
        echo "ok   $(basename "$so")  (Qt floor ${newest:-6.0} <= $floor)"
    done
    [ $status -eq 0 ] || exit $status
done
