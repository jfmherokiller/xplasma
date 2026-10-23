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
# Qt's test library goes along (the SDK's, 6.8.3) for machines without one
# (Debian installs it apart, libqt6test6); a machine's own is used where it
# has one, since QtTest uses Qt Core's private API, which only its own Qt
# 6.x matches.
set -eu
here="$(cd "$(dirname "$0")/.." && pwd)"
cd "$here"

./build.sh linux

tests="$(find build/linux-qt6 -maxdepth 3 -type f -name 'test-*' -perm -u+x | sort)"
# (Only it: the rest of the SDK's Qt would stand in for the machine's own.)
rm -rf build/linux-tests-lib
mkdir -p build/linux-tests-lib
cp "${XPLASMA_SDK_HOME:-build/sdk}/sysroot/opt/qt/6.8.3/gcc_64/lib/libQt6Test.so.6" build/linux-tests-lib/
run_tests() {   # (sh -s where they run: the tests, at their paths under $1)
  cat <<EOF
set -u
status=0
lib="$1/build/linux-tests-lib"
if /sbin/ldconfig -p 2>/dev/null | grep -q 'libQt6Test\.so\.6 '; then lib=; fi
for t in $(printf '%s\n' "$tests" | tr '\n' ' '); do
  LD_LIBRARY_PATH="\$lib" HOME="\$(mktemp -d)" QT_QPA_PLATFORM=offscreen LC_ALL=C.UTF-8 "$1/\$t" || status=1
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
  # (and test-style's plugin, two above it: build/linux-qt6/libxplasma.so)
  # shellcheck disable=SC2086
  tar -cf - $tests tests/core/vectors build/linux-tests-lib build/linux-qt6/libxplasma.so | ssh "$XPLASMA_TEST_HOST" "rm -rf $remote && mkdir -p $remote && tar -xf - -C $remote"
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
