# SPDX-License-Identifier: GPL-3.0-or-later
# Provision the Linux x86_64 SDK that ./build.sh linux builds the app and the
# styles against:
#
#   cmake -DSDK=build/sdk -DHOST_CC=/abs/clang -DHOST_CXX=/abs/clang++ \
#         -DOBJDUMP=/abs/llvm-objdump [-DJOBS=N] -P cmake/sdk/linux.cmake
#
# Everything comes from linux-x86_64.sources, checked against its SHA-256.
# CMake itself downloads, verifies and unpacks, so the host needs nothing but
# LLVM, CMake and Ninja. Two kinds of result:
#   host/qt-6.8.3, host/build/qt5-moc  Qt's code generators, built for the
#                           host from source and linking only its base system
#   sysroot/                the target's headers and link-time libraries:
#                           pruned to what linking reads, and never executable
# Each result is rebuilt only when what it's made from changes.
cmake_minimum_required(VERSION 3.24)
foreach(var SDK HOST_CC HOST_CXX OBJDUMP)
  if(NOT ${var})
    message(FATAL_ERROR "sdk: set -D${var}")
  endif()
endforeach()
if(NOT JOBS)
  set(JOBS 3)
endif()
get_filename_component(SDK "${SDK}" ABSOLUTE)
set(here "${CMAKE_CURRENT_LIST_DIR}")
include("${here}/common.cmake")
set(manifest "${here}/linux-x86_64.sources")
file(SHA256 "${manifest}" manifest_id)
file(SHA256 "${CMAKE_CURRENT_LIST_FILE}" script_id)

sdk_fetch("${manifest}" files)
set(rpms "")
set(qt_binaries "")
set(arch_packages "")
foreach(file IN LISTS files)
  get_filename_component(name "${file}" NAME)
  if(name MATCHES "\\.rpm$")
    list(APPEND rpms "${file}")
  elseif(name MATCHES "\\.7z$")
    list(APPEND qt_binaries "${file}")
  elseif(name MATCHES "\\.pkg\\.tar\\.zst$")
    list(APPEND arch_packages "${file}")
  elseif(name MATCHES "^qtbase-everywhere-src-(6\\.[0-9.]+)\\.tar")
    set(qt6_version "${CMAKE_MATCH_1}")
    set(qt6_source_archive "${file}")
  elseif(name MATCHES "^qtbase-everywhere-src-5\\.")
    set(qt5_source_archive "${file}")
  else()
    message(FATAL_ERROR "sdk: what is ${name} for?")
  endif()
endforeach()

# -- Host tools ---------------------------------------------------------------
file(MAKE_DIRECTORY "${SDK}/src" "${SDK}/host/build")
# Qt 6's tools (moc, rcc, uic, qdbusxml2cpp, ...), found by the target Qt
# through QT_HOST_PATH. The CLI built for this host (cmake/forks.cmake's
# fork-info and fork-sources) links the app's library, and with it Widgets
# and Network, so this Qt keeps those.
sdk_qt_host(${qt6_version} qt6_host "${qt6_source_archive}" KEEP widgets network)
# Qt 5's moc, by cmake/qt5-moc (Qt 5's own configure wants make and Perl).
sdk_unpack("${qt5_source_archive}" qt5_source)
sdk_host_build(qt5-moc "${here}/../qt5-moc" TARGETS moc ARGS -DQT5_SOURCE_DIR=${qt5_source})
if(SDK_HOST_BUILT)
  sdk_check_host_links("${SDK}/host/build/qt5-moc")
endif()

# -- Target sysroot -----------------------------------------------------------
set(sysroot "${SDK}/sysroot")
string(SHA256 sysroot_id "${manifest_id};${script_id}")
if(EXISTS "${sysroot}/.xplasma-sdk-id")
  file(READ "${sysroot}/.xplasma-sdk-id" old)
  if(old STREQUAL sysroot_id)
    message(STATUS "sdk: ready: ${sysroot}")
    return()
  endif()
endif()
message(STATUS "sdk: assembling the sysroot")
set(raw "${SDK}/.sysroot-raw")
set(stage "${SDK}/.sysroot-stage")
file(REMOVE_RECURSE "${raw}" "${stage}")
foreach(rpm IN LISTS rpms)
  file(ARCHIVE_EXTRACT INPUT "${rpm}" DESTINATION "${raw}")
endforeach()
# (Rocky's filesystem package would make /lib64 a link to /usr/lib64. It's
# left out -- this is headers and libraries, not an OS -- so merge by hand.)
if(IS_DIRECTORY "${raw}/lib64")
  file(COPY "${raw}/lib64/" DESTINATION "${raw}/usr/lib64")
endif()
# The few KDE libraries the window decoration builds on (KDecoration3,
# KCoreAddons), Arch's from the oldest Plasma's time: in usr/lib, where
# their CMake files say they are.
foreach(package IN LISTS arch_packages)
  file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${raw}" PATTERNS usr/include usr/lib)
endforeach()
# Qt's archives: up to 6.6 each holds VERSION/gcc_64/...; from 6.8 they're
# flat (the install's own top directory), and ICU is just its libraries.
foreach(archive IN LISTS qt_binaries)
  get_filename_component(name "${archive}" NAME)
  string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" version "${name}")
  set(prefix "${raw}/opt/qt/${version}/gcc_64")
  set(tmp "${raw}/.qt")
  file(REMOVE_RECURSE "${tmp}")
  file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${tmp}")
  if(IS_DIRECTORY "${tmp}/${version}/gcc_64")
    file(COPY "${tmp}/${version}/gcc_64/" DESTINATION "${prefix}")
  elseif(name MATCHES "icu")
    file(COPY "${tmp}/" DESTINATION "${prefix}/lib")
  else()
    file(COPY "${tmp}/" DESTINATION "${prefix}")
  endif()
  file(REMOVE_RECURSE "${tmp}")
endforeach()

# What linking reads, moved over from the raw tree; everything else (the
# distribution's programs, GCC's compilers, Qt's Linux tools, docs) stays
# behind and is deleted.
set(keep usr/include usr/lib64 usr/lib/gcc/x86_64-redhat-linux/11)
if(IS_DIRECTORY "${raw}/usr/lib/cmake")
  list(APPEND keep usr/lib/cmake)
endif()
file(GLOB arch_libraries RELATIVE "${raw}" "${raw}/usr/lib/lib*.so*")
list(APPEND keep ${arch_libraries})
file(GLOB qt_prefixes RELATIVE "${raw}" "${raw}/opt/qt/*/gcc_64")
foreach(prefix IN LISTS qt_prefixes)
  # (plugins and metatypes too: Qt's CMake packages check their files exist)
  foreach(sub include lib mkspecs plugins metatypes modules)
    if(IS_DIRECTORY "${raw}/${prefix}/${sub}")
      list(APPEND keep "${prefix}/${sub}")
    endif()
  endforeach()
endforeach()
foreach(path IN LISTS keep)
  get_filename_component(parent "${stage}/${path}" DIRECTORY)
  file(MAKE_DIRECTORY "${parent}")
  file(RENAME "${raw}/${path}" "${stage}/${path}")
endforeach()
file(REMOVE_RECURSE "${raw}"
  # (glibc's runtime modules, and GCC's 32-bit multilib)
  "${stage}/usr/lib64/gconv" "${stage}/usr/lib64/audit" "${stage}/usr/lib64/bfd-plugins"
  "${stage}/usr/lib/gcc/x86_64-redhat-linux/11/32")
# (glibc's linker scripts name /lib64. No /lib -> usr/lib, though: CMake
# finds packages through it too, and some compute their prefix wrongly then.)
file(CREATE_LINK usr/lib64 "${stage}/lib64" SYMBOLIC)
foreach(prefix IN LISTS qt_prefixes)
  if(NOT EXISTS "${stage}/${prefix}/lib/cmake")
    message(FATAL_ERROR "sdk: ${prefix} is incomplete")
  endif()
endforeach()

# Inert: nothing in the sysroot may run, not even through the Linuxulator.
# (Links are skipped: chmod would follow them.)
file(GLOB_RECURSE files LIST_DIRECTORIES false "${stage}/*")
set(regular "")
foreach(f IN LISTS files)
  if(NOT IS_SYMLINK "${f}")
    list(APPEND regular "${f}")
  endif()
endforeach()
file(CHMOD ${regular} FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
file(WRITE "${stage}/.xplasma-sdk-id" "${sysroot_id}")

file(REMOVE_RECURSE "${sysroot}")
file(RENAME "${stage}" "${sysroot}")
message(STATUS "sdk: ready: ${sysroot}")
