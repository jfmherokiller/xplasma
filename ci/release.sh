#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The release job, for whatever runs it (a self-hosted runner, cron, a
# person): build, test, package, and with PUBLISH=1 publish (ci/publish.sh).
# The machine needs what ./build.sh linux needs -- LLVM, CMake, Ninja -- on
# FreeBSD or Linux.
#
#   ci/release.sh
#
# Tests are the cross-built Linux programs, so they run where Linux programs
# do: here, on a Linux runner; elsewhere on XPLASMA_TEST_HOST (an ssh
# destination: a Linux machine with Qt 6.8 or newer, like any desktop
# XPlasma runs on). Without either, they're skipped, and the job says so.
set -eu
here="$(cd "$(dirname "$0")/.." && pwd)"
cd "$here"

./build.sh linux

tests="$(find build/linux-qt6 -maxdepth 3 -type f -name 'test-*' -perm -u+x | sort)"
run_tests() {   # (sh -s where they run: the tests, at their paths under $1)
  cat <<EOF
set -u
status=0
for t in $(printf '%s\n' "$tests" | tr '\n' ' '); do
  HOME="\$(mktemp -d)" QT_QPA_PLATFORM=offscreen LC_ALL=C.UTF-8 "$1/\$t" || status=1
done
exit \$status
EOF
}
if [ "$(uname -s)" = Linux ]; then
  run_tests "$here" | sh -s
elif [ -n "${XPLASMA_TEST_HOST:-}" ]; then
  # (in the checkout's layout, with the data some find beside it:
  # test-core's vectors, at ../../tests/core/vectors from itself)
  remote="/tmp/xplasma-tests.$$"
  echo "tests on $XPLASMA_TEST_HOST"
  # shellcheck disable=SC2086
  tar -cf - $tests tests/core/vectors | ssh "$XPLASMA_TEST_HOST" "rm -rf $remote && mkdir -p $remote && tar -xf - -C $remote"
  status=0
  run_tests "$remote" | ssh "$XPLASMA_TEST_HOST" sh -s || status=$?
  ssh "$XPLASMA_TEST_HOST" "rm -rf $remote"
  [ "$status" = 0 ] || exit "$status"
else
  echo "tests skipped: Linux programs don't run on $(uname -s), and no XPLASMA_TEST_HOST" >&2
fi

./package.sh linux
if [ "${PUBLISH:-0}" = 1 ]; then
  ci/publish.sh
else
  echo "not published (PUBLISH=${PUBLISH:-0})"
fi
