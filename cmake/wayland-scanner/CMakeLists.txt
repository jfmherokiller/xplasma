# SPDX-License-Identifier: GPL-3.0-or-later
# wayland-scanner for the *host*, from a pinned wayland source tree, without
# Meson or Python. (Python only embeds the protocol DTD for validation, which
# is off: libxml2 would be another host dependency.) Mirrors the scanner part
# of wayland's src/meson.build: scanner.c and wayland-util.c, with expat.
#
#   cmake -S cmake/wayland-scanner -B BUILD -G Ninja \
#         -DWAYLAND_SOURCE_DIR=.../wayland-1.26.0 -DCMAKE_PREFIX_PATH=<expat>
cmake_minimum_required(VERSION 3.24)
project(xplasma-wayland-scanner LANGUAGES C)

set(src "${WAYLAND_SOURCE_DIR}/src")
if(NOT EXISTS "${src}/scanner.c")
  message(FATAL_ERROR "Set WAYLAND_SOURCE_DIR to an unpacked wayland source tree")
endif()
file(STRINGS "${WAYLAND_SOURCE_DIR}/meson.build" _version REGEX "^ *version *: *'[0-9.]+'")
string(REGEX MATCH "([0-9]+)\\.([0-9]+)\\.([0-9]+)" WAYLAND_VERSION "${_version}")
find_package(expat CONFIG REQUIRED)

file(READ "${src}/wayland-version.h.in" v)
string(REPLACE "@WAYLAND_VERSION_MAJOR@" "${CMAKE_MATCH_1}" v "${v}")
string(REPLACE "@WAYLAND_VERSION_MINOR@" "${CMAKE_MATCH_2}" v "${v}")
string(REPLACE "@WAYLAND_VERSION_MICRO@" "${CMAKE_MATCH_3}" v "${v}")
string(REPLACE "@WAYLAND_VERSION@" "${WAYLAND_VERSION}" v "${v}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/wayland-version.h" CONTENT "${v}")
include(CheckSymbolExists)
check_symbol_exists(strndup string.h HAVE_STRNDUP)
set(config "#define PACKAGE \"wayland\"\n#define PACKAGE_VERSION \"${WAYLAND_VERSION}\"\n")
if(HAVE_STRNDUP)
  string(APPEND config "#define HAVE_STRNDUP 1\n")
endif()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/config.h" CONTENT "${config}")

add_executable(wayland-scanner "${src}/scanner.c" "${src}/wayland-util.c")
target_include_directories(wayland-scanner PRIVATE "${CMAKE_BINARY_DIR}/gen" "${src}"
                           "${WAYLAND_SOURCE_DIR}/protocol")
target_compile_options(wayland-scanner PRIVATE -include config.h)
target_compile_definitions(wayland-scanner PRIVATE HAVE_LIBXML=0)
target_link_libraries(wayland-scanner PRIVATE expat::expat)
