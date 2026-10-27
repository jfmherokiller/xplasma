#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-compile the XP-side tools: 32-bit, stock XP SP3, no C runtime
# (today's mingw-w64 links the UCRT, which XP doesn't have). Clang and LLD
# (cmake/llvm.sh finds them, as for ./build.sh linux) against mingw-w64's
# headers and import libraries (cmake/sdk/mingw.cmake).
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
root="$(dirname "$here")"
. "$root/cmake/llvm.sh"
sdk="${XPLASMA_SDK_HOME:-$root/build/sdk}"
cmake -DSDK="$sdk" -DHOST_CC="$XPLASMA_HOST_CC" -P "$root/cmake/sdk/mingw.cmake"
win="$sdk/mingw-i686"
tool() { "$XPLASMA_HOST_CC" -print-prog-name="$1"; }
cc() {
  "$XPLASMA_HOST_CC" --target=i686-w64-windows-gnu -nostdinc -isystem "$("$XPLASMA_HOST_CC" -print-resource-dir)/include" \
    -isystem "$win/include" -fuse-ld=lld -L "$win/lib" \
    -O2 -Wall -ffreestanding -fno-builtin -nostdlib -e _entry@0 -D_WIN32_WINNT=0x0501 \
    -Wl,--major-subsystem-version,5,--minor-subsystem-version,1,--major-os-version,5,--minor-os-version,1 "$@"
}
cd "$here"
mkdir -p build
"$(tool llvm-windres)" --target=pe-i386 -I "$win/include" \
  --preprocessor-arg=-nostdinc --preprocessor-arg=--target=i686-w64-windows-gnu \
  uxdump.rc -O coff -o build/uxdump.res
cc -o build/uxdump.exe uxdump.c build/uxdump.res \
  -luxtheme -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lshell32 -lkernel32
cc -o build/xput.exe xput.c -lws2_32 -luser32 -lshell32 -lkernel32
cc -o build/xpmeasure.exe xpmeasure.c -luxtheme -luser32 -lgdi32 -lshell32 -lkernel32
cc -o build/xptaskbar.exe xptaskbar.c -luxtheme -luser32 -lgdi32 -lshell32 -lkernel32
"$(tool llvm-strip)" build/uxdump.exe build/xput.exe build/xpmeasure.exe build/xptaskbar.exe
echo "built $here/build/{uxdump,xput,xpmeasure,xptaskbar}.exe"
