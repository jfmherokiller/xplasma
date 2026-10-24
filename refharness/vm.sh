#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Start the XP reference VM for the pixel oracle: VirtualBox's VM "xp" (XPVM
# names another), restored to a live snapshot -- "clean" (Luna) unless named
# ("classic": Windows Classic) -- so it comes back at a settled desktop and
# nothing an earlier run did is kept.
#
#   refharness/vm.sh [SNAPSHOT]
#
# XPVM_FRONTEND=headless runs it without a window. Jobs go in on an ISO put
# in the CD drive and results come back over HTTP (xput.exe -> 10.0.2.2,
# the host from inside VirtualBox's NAT); refharness/oracle.py does both.
# (On FreeBSD, bhyve's vmm.ko holds VT-x while it's loaded: unload it first.)
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
exec python3 "$here/vm.py" restore "${1:-clean}"
