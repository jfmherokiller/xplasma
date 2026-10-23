#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A release onto its download site, a wisp.place site at project.ini's
# UpdatesUrl's address: index.html, latest.json (what the update check
# reads) and XPlasma-Setup-Linux-x64, made by ci/site.cmake -- only when project.ini's
# Version is newer than what the site has, so publishing a build that isn't
# a new release does nothing.
#
#   WISPCTL_APP_PASSWORD=... ci/publish.sh
#
# WISPCTL_APP_PASSWORD: an app password of the account the site belongs to
# (WISP_HANDLE, WISP_SITE: which account and site). wispctl, pinned, is built
# from source once into the SDK's host tools: it has no FreeBSD binary.
set -eu
here="$(cd "$(dirname "$0")/.." && pwd)"
cd "$here"
handle="${WISP_HANDLE:-hotsocket.fyi}"
site="${WISP_SITE:-xplasma}"
wispctl_rev=cd8ee28896039c9bd9390df947ea25dea3600daf   # (wispctl 2.1.2)
wispctl_repo=https://tangled.org/nekomimi.pet/wisp.place-monorepo

cmake -DROOT="$here" -DOUT="$here/build/site" -P ci/site.cmake
[ -d build/site ] || exit 0
: "${WISPCTL_APP_PASSWORD:?no app password for $handle}"

tools="${XPLASMA_SDK_HOME:-$here/build/sdk}/host/wispctl-$wispctl_rev"
if [ ! -x "$tools/bin/wispctl" ]; then
    echo "publish: building wispctl (once)"
    cargo install --locked --git "$wispctl_repo" --rev "$wispctl_rev" wispctl --root "$tools"
fi
# (Every file five minutes in caches: a release replaces all three.)
"$tools/bin/wispctl" deploy "$handle" --path build/site --site "$site" --yes \
    --header 'Cache-Control: public, max-age=300'
echo "published: $(sed -n 's/^UpdatesUrl=//p' project.ini)"
