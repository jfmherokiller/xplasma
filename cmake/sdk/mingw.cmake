# SPDX-License-Identifier: GPL-3.0-or-later
# Provision a 32-bit Windows SDK for the reference harness's XP-side tools
# (refharness/build.sh): mingw-w64's headers and import libraries, no C
# runtime and no GCC -- Clang and LLD compile and link against them.
#
#   cmake -DSDK=build/sdk -DHOST_CC=/abs/clang [-DLIBS="uxtheme;gdi32;..."] -P cmake/sdk/mingw.cmake
#
# Into mingw-i686/: include/ (mingw-w64-headers' include/ and crt/, with
# _mingw.h made from its template as mingw's configure would) and lib/,
# lib<name>.a for each of LIBS, made by llvm-dlltool from mingw-w64-crt's
# 32-bit definitions (-k: the stdcall names' @N dropped, as mingw does).
cmake_minimum_required(VERSION 3.24)
foreach(var SDK HOST_CC)
  if(NOT ${var})
    message(FATAL_ERROR "sdk: set -D${var}")
  endif()
endforeach()
if(NOT LIBS)
  set(LIBS uxtheme comctl32 comdlg32 gdi32 user32 shell32 kernel32 ws2_32)
endif()
get_filename_component(SDK "${SDK}" ABSOLUTE)
set(here "${CMAKE_CURRENT_LIST_DIR}")
include("${here}/common.cmake")
sdk_fetch("${here}/mingw.sources" archives)
sdk_unpack("${archives}" mingw)
set(out "${SDK}/mingw-i686")
file(SHA256 "${here}/mingw.sources" manifest_id)
file(SHA256 "${CMAKE_CURRENT_LIST_FILE}" script_id)
string(SHA256 id "${manifest_id};${script_id};${LIBS}")
if(EXISTS "${out}/.xplasma-sdk-id")
  file(READ "${out}/.xplasma-sdk-id" old)
  if(old STREQUAL id)
    message(STATUS "sdk: ready: ${out}")
    return()
  endif()
endif()
message(STATUS "sdk: assembling the 32-bit Windows SDK")
set(stage "${SDK}/.mingw-i686-stage")
file(REMOVE_RECURSE "${stage}")
file(MAKE_DIRECTORY "${stage}/include" "${stage}/lib")

file(COPY "${mingw}/mingw-w64-headers/include/" "${mingw}/mingw-w64-headers/crt/"
     DESTINATION "${stage}/include" PATTERN "*.in" EXCLUDE)
# (The C runtime's version, which nothing here links: msvcrt's.)
file(READ "${mingw}/mingw-w64-headers/crt/_mingw.h.in" text)
string(REPLACE "@DEFAULT_MSVCRT_VERSION@" "0x700" text "${text}")
file(WRITE "${stage}/include/_mingw.h" "${text}")

execute_process(COMMAND "${HOST_CC}" -print-prog-name=llvm-dlltool OUTPUT_VARIABLE dlltool
                OUTPUT_STRIP_TRAILING_WHITESPACE)
find_program(dlltool_path "${dlltool}" REQUIRED)
set(crt "${mingw}/mingw-w64-crt")
foreach(lib IN LISTS LIBS)
  set(def "${crt}/lib32/${lib}.def")
  if(NOT EXISTS "${def}")
    # (Shared with 64-bit: preprocessed for 32-bit, as mingw's build does.)
    set(def "${stage}/${lib}.def")
    execute_process(COMMAND "${HOST_CC}" -E -P -x c -DDEF_I386 -I "${crt}/def-include"
                      "${crt}/lib-common/${lib}.def.in" -o "${def}"
                    RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "sdk: no 32-bit definition of ${lib}")
    endif()
  endif()
  execute_process(COMMAND "${dlltool_path}" -m i386 -k -d "${def}" -l "${stage}/lib/lib${lib}.a"
                  RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sdk: llvm-dlltool failed on ${lib}")
  endif()
endforeach()
file(GLOB defs "${stage}/*.def")
file(REMOVE ${defs})
file(WRITE "${stage}/.xplasma-sdk-id" "${id}")
file(REMOVE_RECURSE "${out}")
file(RENAME "${stage}" "${out}")
message(STATUS "sdk: ready: ${out}")
