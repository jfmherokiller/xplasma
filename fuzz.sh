#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fuzz the core's parsers: PE/theme, DIB, INI and .theme/scheme, each under
# ASan + UBSan, natively against this machine's Qt (as ./build.sh native).
#
#   ./fuzz.sh [SECONDS]      default 600 per target, all in parallel
#
# Needs a Clang that has libFuzzer: FreeBSD's base Clang (/usr/bin/clang:
# the ports' llvmNN leave it out), or a Linux distribution's. FUZZ_CXX picks
# one. Seeds come from tests/reference/fuzz_seeds.py (the .venv's Python if
# there is one: Pillow adds synthetic seeds) plus, when the corpus is on this
# machine, real resources extracted from it (seeds stay local: they are
# derived from Microsoft's files); the scheme target starts from XP's stock
# schemes in src/app/data/schemes. Crashes land in build/fuzz/crashes/.
set -eu
root="$(cd "$(dirname "$0")" && pwd)"
seconds="${1:-600}"
work="$root/build/fuzz"
. "$root/cmake/jobs.sh"

# A Clang with libFuzzer: one that links a fuzz target.
probe="$(mktemp -d)"
trap 'rm -rf "$probe"' EXIT
printf 'extern "C" int LLVMFuzzerTestOneInput(const unsigned char *, unsigned long) { return 0; }\n' > "$probe/t.cpp"
cxx=
for c in ${FUZZ_CXX:-} /usr/bin/clang++ clang++ $(seq 40 -1 14 | sed 's/^/clang++-/'); do
  c="$(command -v "$c" 2>/dev/null)" || continue
  if "$c" -fsanitize=fuzzer "$probe/t.cpp" -o "$probe/t" >/dev/null 2>&1; then cxx="$c"; break; fi
done
[ -n "$cxx" ] || { echo "fuzz.sh: no Clang here has libFuzzer (FreeBSD: the base /usr/bin/clang++ has)" >&2; exit 1; }
cc="$(dirname "$cxx")/$(basename "$cxx" | sed 's/clang++/clang/')"
echo "fuzzing with $cxx"

python="$root/.venv/bin/python3"
[ -x "$python" ] || python=python3
rm -rf "$work/seeds"
mkdir -p "$work/seeds/theme" "$work/seeds/dib" "$work/seeds/ini" "$work/seeds/scheme" "$work/seeds/icon" "$work/crashes"
"$python" "$root/tests/reference/fuzz_seeds.py" "$work/seeds"
cp "$root"/src/app/data/schemes/*.theme "$work/seeds/scheme/"
# (icon: the theme seeds' PE files carry no icons; libFuzzer builds them up
# from the DIB seeds.)
cp "$work"/seeds/dib/* "$work/seeds/icon/" 2>/dev/null || true

cmake -S "$root" -B "$work/build" -G Ninja -DQT_MAJOR=6 -DXPLASMA_FUZZ=ON \
      -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=undefined" >/dev/null
cmake --build "$work/build" --target fuzz-theme fuzz-dib fuzz-ini fuzz-scheme fuzz-icon --parallel "$JOBS" >/dev/null
cd "$work"
for t in theme dib ini scheme icon; do
  ( mkdir -p "corpus/$t" && "./build/fuzz-$t" "corpus/$t" "seeds/$t" -max_total_time="$seconds" -max_len=4194304 \
      -rss_limit_mb=4096 -timeout=10 -artifact_prefix="crashes/$t-" -print_final_stats=1 > "log-$t.txt" 2>&1
    echo "$t exit $?" ) &
done
wait
for t in theme dib ini scheme icon; do
  printf '%-6s ' "$t"; grep -E "stat::number_of_executed_units|ERROR|SUMMARY" "log-$t.txt" | head -2 | tr '\n' ' '; echo
done
ls crashes
