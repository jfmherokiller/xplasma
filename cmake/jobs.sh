# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by build.sh and build-forks.sh, so that a build leaves the desktop
# it runs on usable:
# - it runs at the lowest priority (NICE overrides): every core when the
#   machine is idle, out of the way when someone is using it.
# - JOBS, unless set already, is one compile per hardware thread, but no
#   more than one per gigabyte of memory free right now (Plasma's sources
#   take about that each; Qt's less). FreeBSD's free memory is its free and
#   inactive pages: ZFS's cache gives memory back too, but slowly.
renice -n "${NICE:-19}" -p $$ >/dev/null 2>&1 || true
if [ -z "${JOBS:-}" ]; then
  JOBS="$(getconf _NPROCESSORS_ONLN)"
  case "$(uname -s)" in
    FreeBSD) pages=$(( $(sysctl -n vm.stats.vm.v_free_count) + $(sysctl -n vm.stats.vm.v_inactive_count) ))
             mem_gb=$(( pages * $(sysctl -n hw.pagesize) / 1073741824 )) ;;
    Linux)   mem_gb=$(( $(awk '/^MemAvailable:/ { print $2 }' /proc/meminfo) / 1048576 )) ;;
    *)       mem_gb="$JOBS" ;;
  esac
  [ "$mem_gb" -ge 1 ] || mem_gb=1
  [ "$JOBS" -le "$mem_gb" ] || JOBS="$mem_gb"
fi
export JOBS
