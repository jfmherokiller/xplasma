# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by the cross-builds (build.sh linux, refharness/build.sh): sets and
# exports XPLASMA_HOST_CC and _CXX -- a host Clang that can target another
# system -- and OBJDUMP and CXXFILT, LLVM's tools from beside it.
#
# One Clang serves every target, but it must bring its own freestanding
# headers (stddef.h & co.), which glibc and mingw-w64 expect from the
# compiler. FreeBSD's base Clang leaves them out (its libc has them), so
# there it's a ports LLVM (llvmNN). LLD comes from beside it.
# XPLASMA_HOST_CC (and _CXX) pick one instead.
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
export XPLASMA_HOST_CC XPLASMA_HOST_CXX OBJDUMP CXXFILT
echo "host compiler: $XPLASMA_HOST_CC"
