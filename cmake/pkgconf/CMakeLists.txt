# SPDX-License-Identifier: GPL-3.0-or-later
# pkgconf for the *host*, from a pinned source tree, without Meson. One
# pkg-config, the same on every host: implementations differ in how they
# apply a sysroot (pkgconf 3 prefixes it to variables too, unless
# PKG_CONFIG_FDO_SYSROOT_RULES is set), and the cross-builds rely on one.
# Mirrors pkgconf's meson.build: libpkgconf (static) and the pkgconf CLI.
#
#   cmake -S cmake/pkgconf -B BUILD -G Ninja -DPKGCONF_SOURCE_DIR=.../pkgconf-3.0.7
cmake_minimum_required(VERSION 3.24)
project(xplasma-pkgconf LANGUAGES C)

if(NOT EXISTS "${PKGCONF_SOURCE_DIR}/libpkgconf/libpkgconf.h")
  message(FATAL_ERROR "Set PKGCONF_SOURCE_DIR to an unpacked pkgconf source tree")
endif()
file(STRINGS "${PKGCONF_SOURCE_DIR}/meson.build" _version REGEX "^ *version *: *'[0-9.]+'")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" PKGCONF_VERSION "${_version}")

set(CMAKE_C_STANDARD 99)
set(src "${PKGCONF_SOURCE_DIR}")
set(feature_defines _ATFILE_SOURCE _BSD_SOURCE _DARWIN_C_SOURCE _DEFAULT_SOURCE
    _POSIX_C_SOURCE=200809L _XOPEN_SOURCE=700)

# config.h, as meson.build makes it: which functions the C library declares.
include(CheckSymbolExists)
set(CMAKE_REQUIRED_DEFINITIONS)
foreach(d IN LISTS feature_defines)
  list(APPEND CMAKE_REQUIRED_DEFINITIONS -D${d})
endforeach()
set(config "")
foreach(pair getc_unlocked:stdio.h strndup:string.h strdup:string.h strncasecmp:strings.h
             strcasecmp:strings.h reallocarray:stdlib.h pledge:unistd.h unveil:unistd.h
             readlinkat:unistd.h mkdtemp:stdlib.h)
  string(REPLACE ":" ";" pair "${pair}")
  list(GET pair 0 fn)
  list(GET pair 1 header)
  string(TOUPPER "${fn}" FN)
  check_symbol_exists(${fn} ${header} HAVE_${FN})
  if(HAVE_${FN})
    string(APPEND config "#define HAVE_${FN} 1\n#define HAVE_DECL_${FN} 1\n")
  else()
    string(APPEND config "#define HAVE_DECL_${FN} 0\n")
  endif()
endforeach()
check_symbol_exists(nl_langinfo_l "locale.h;langinfo.h" HAVE_NL_LANGINFO_L)
if(HAVE_NL_LANGINFO_L)
  string(APPEND config "#define HAVE_DECL_NL_LANGINFO_L 1\n")
else()
  string(APPEND config "#define HAVE_DECL_NL_LANGINFO_L 0\n")
endif()
# No built-in search paths: the build always says where to look
# (PKG_CONFIG_LIBDIR), so nothing of the host's is ever found by default.
string(APPEND config
  "#define PACKAGE_NAME \"pkgconf\"\n"
  "#define PACKAGE_VERSION \"${PKGCONF_VERSION}\"\n"
  "#define PACKAGE_BUGREPORT \"https://todo.sr.ht/~kaniini/pkgconf\"\n"
  "#define PKG_DEFAULT_PATH \"\"\n"
  "#define PERSONALITY_PATH \"\"\n"
  "#define SYSTEM_LIBDIR \"/usr/lib:/usr/lib64\"\n"
  "#define SYSTEM_INCLUDEDIR \"/usr/include\"\n")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/libpkgconf/config.h" CONTENT "${config}")

set(lib_sources argvsplit.c audit.c buffer.c bufferset.c bytecode.c bsdstubs.c cache.c
    client.c dependency.c fileio.c fragment.c license.c output.c parser.c path.c
    personality.c pkg.c queue.c tuple.c variable.c version.c)
list(TRANSFORM lib_sources PREPEND "${src}/libpkgconf/")
add_library(libpkgconf STATIC ${lib_sources})
target_include_directories(libpkgconf PUBLIC "${CMAKE_BINARY_DIR}/gen" "${src}")
target_compile_definitions(libpkgconf PUBLIC ${feature_defines} PKGCONFIG_IS_STATIC
                           PRIVATE LIBPKGCONF_EXPORT)

add_executable(pkgconf "${src}/cli/main.c" "${src}/cli/core.c" "${src}/cli/getopt_long.c"
                       "${src}/cli/renderer-msvc.c")
target_include_directories(pkgconf PRIVATE "${src}/cli")
target_link_libraries(pkgconf PRIVATE libpkgconf)
