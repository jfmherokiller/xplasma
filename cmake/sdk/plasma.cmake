# SPDX-License-Identifier: GPL-3.0-or-later
# Provision one Plasma series' SDK for cross-building XPlasma's forks of its
# widgets (run after linux.cmake, whose Rocky base it builds on):
#
#   cmake -DSDK=build/sdk -DSERIES=6.8 -DHOST_CC=/abs/clang -DHOST_CXX=/abs/clang++ \
#         -DOBJDUMP=/abs/llvm-objdump [-DJOBS=N] -P cmake/sdk/plasma.cmake
#
# From plasma-SERIES.sources (resolve-plasma.cmake writes it) and
# host-tools.sources, into plasma-SERIES/:
#   sysroot/      Rocky's glibc and GCC runtime, Arch's KDE, Plasma and
#                 libraries, Qt at the series' oldest supported version.
#                 Fixed up so nothing in it points at the host, then checked;
#                 never executable.
#   tools.cmake   what a fork build includes first (CMAKE_PROJECT_INCLUDE_BEFORE):
#                 binds Qt's, KDE's, wayland's and pkg-config's build tools to
#                 host builds of exactly those versions, under host/.
cmake_minimum_required(VERSION 3.24)
foreach(var SDK SERIES HOST_CC HOST_CXX OBJDUMP)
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
set(manifest "${here}/plasma-${SERIES}.sources")
if(NOT EXISTS "${manifest}")
  message(FATAL_ERROR "sdk: no ${manifest}: run resolve-plasma.cmake -DSERIES=${SERIES}")
endif()
if(NOT EXISTS "${SDK}/sysroot/.xplasma-sdk-id")
  message(FATAL_ERROR "sdk: the Rocky base comes first: run linux.cmake")
endif()
set(out "${SDK}/plasma-${SERIES}")
file(MAKE_DIRECTORY "${SDK}/src" "${SDK}/host/build" "${out}")

sdk_fetch("${manifest}" files)
sdk_fetch("${here}/host-tools.sources" tool_files)
set(packages "")
set(qt_archives "")
foreach(file IN LISTS tool_files)
  get_filename_component(name "${file}" NAME)
  if(name MATCHES "^wayland-([0-9.]+)\\.tar")
    set(host_wayland_version "${CMAKE_MATCH_1}")
    set(host_wayland_archive "${file}")
  elseif(name MATCHES "^expat-")
    set(expat_archive "${file}")
  elseif(name MATCHES "^pkgconf-([0-9.]+)\\.tar")
    set(pkgconf_version "${CMAKE_MATCH_1}")
    set(pkgconf_archive "${file}")
  else()
    message(FATAL_ERROR "sdk: what is ${name} for?")
  endif()
endforeach()
foreach(file IN LISTS files)
  get_filename_component(name "${file}" NAME)
  if(name MATCHES "\\.pkg\\.tar\\.zst$")
    list(APPEND packages "${file}")
  elseif(name MATCHES "^qt[a-z]+-everywhere-src-([0-9.]+)\\.tar")
    set(qt_version "${CMAKE_MATCH_1}")
    list(APPEND qt_archives "${file}")
  elseif(name MATCHES "^kconfig-([0-9.]+)\\.tar")
    set(kf_version "${CMAKE_MATCH_1}")
    set(kconfig_archive "${file}")
  elseif(name MATCHES "^wayland-([0-9.]+)\\.tar")
    set(wayland_version "${CMAKE_MATCH_1}")
    set(wayland_archive "${file}")
  else()
    message(FATAL_ERROR "sdk: what is ${name} for?")
  endif()
endforeach()

# -- Host tools (all but KConfig's, which needs the sysroot's ECM) -----------
set(tools "${SDK}/host/tools")
sdk_unpack("${expat_archive}" expat_source)
sdk_host_build(expat "${expat_source}" INSTALL ARGS -DCMAKE_INSTALL_PREFIX=${tools}
  -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF
  -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_DOCS=OFF)
sdk_unpack("${wayland_archive}" wayland_source)
sdk_host_build(wayland-scanner-${wayland_version} "${here}/../wayland-scanner"
  ARGS -DWAYLAND_SOURCE_DIR=${wayland_source} -DCMAKE_PREFIX_PATH=${tools})
set(wayland_scanner "${SDK}/host/build/wayland-scanner-${wayland_version}/wayland-scanner")
sdk_unpack("${pkgconf_archive}" pkgconf_source)
sdk_host_build(pkgconf-${pkgconf_version} "${here}/../pkgconf" ARGS -DPKGCONF_SOURCE_DIR=${pkgconf_source})
set(pkgconf "${SDK}/host/build/pkgconf-${pkgconf_version}/pkgconf")
sdk_check_host_links("${SDK}/host/build/wayland-scanner-${wayland_version}"
                     "${SDK}/host/build/pkgconf-${pkgconf_version}")
# Qt after them: its qtwaylandscanner wants a wayland-scanner -- the one
# every series shares (host-tools.sources), not this series' own. Series on
# the same Qt share its build, and one series' scanner configured into it
# had the next series configure it again: every build, both, ~2 minutes.
if(NOT host_wayland_version STREQUAL wayland_version)
  sdk_unpack("${host_wayland_archive}" host_wayland_source)
  sdk_host_build(wayland-scanner-${host_wayland_version} "${here}/../wayland-scanner"
    ARGS -DWAYLAND_SOURCE_DIR=${host_wayland_source} -DCMAKE_PREFIX_PATH=${tools})
  sdk_check_host_links("${SDK}/host/build/wayland-scanner-${host_wayland_version}")
endif()
sdk_qt_host(${qt_version} qt_host ${qt_archives} WAYLAND_SCANNER "${SDK}/host/build/wayland-scanner-${host_wayland_version}/wayland-scanner")

# -- Sysroot ------------------------------------------------------------------
file(READ "${here}/../../src/app/overrides/forks.json" forks)
set(sysroot "${out}/sysroot")
file(READ "${SDK}/sysroot/.xplasma-sdk-id" base_id)
file(SHA256 "${manifest}" manifest_id)
file(SHA256 "${CMAKE_CURRENT_LIST_FILE}" script_id)
string(SHA256 sysroot_id "${base_id};${manifest_id};${script_id}")
set(have "")
if(EXISTS "${sysroot}/.xplasma-sdk-id")
  file(READ "${sysroot}/.xplasma-sdk-id" have)
endif()
if(NOT have STREQUAL sysroot_id)
  list(LENGTH packages n)
  message(STATUS "sdk: assembling Plasma ${SERIES}'s sysroot (${n} packages)")
  set(stage "${out}/.sysroot-stage")
  file(REMOVE_RECURSE "${stage}")
  file(MAKE_DIRECTORY "${stage}")
  # Rocky's base: glibc 2.34 and GCC 11's runtime, which every distribution
  # with this Plasma has. (Its Qt is the app's, not the series'.)
  file(COPY "${SDK}/sysroot/usr" "${SDK}/sysroot/lib64" DESTINATION "${stage}")
  foreach(package IN LISTS packages)
    file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${stage}")
  endforeach()
  file(GLOB dotfiles "${stage}/.[A-Z]*")
  file(REMOVE_RECURSE ${dotfiles} "${stage}/usr/share/doc" "${stage}/usr/share/man"
       "${stage}/usr/share/locale" "${stage}/usr/share/icons" "${stage}/usr/share/help")

  # Fix-up 1: absolute symlinks resolve on the *host* (one names a library
  # the linker reads: on a Linux host it would quietly link the host's).
  file(GLOB_RECURSE entries LIST_DIRECTORIES true "${stage}/*")
  foreach(link IN LISTS entries)
    if(IS_SYMLINK "${link}")
      file(READ_SYMLINK "${link}" target)
      if(IS_ABSOLUTE "${target}")
        get_filename_component(dir "${link}" DIRECTORY)
        file(RELATIVE_PATH rel "${dir}" "${stage}${target}")
        file(REMOVE "${link}")
        file(CREATE_LINK "${rel}" "${link}" SYMBOLIC)
      endif()
    endif()
  endforeach()

  # CMake package files: fix-ups 2 to 4.
  set(props "(INTERFACE_INCLUDE_DIRECTORIES|INTERFACE_SYSTEM_INCLUDE_DIRECTORIES|INTERFACE_LINK_LIBRARIES|INTERFACE_LINK_DIRECTORIES|INTERFACE_COMPILE_OPTIONS|IMPORTED_LOCATION[A-Z_]*) +\"[^\"]*\"")
  set(qt_request "find_(package|dependency)\\(Qt6[A-Za-z]* +\"?([0-9]+\\.[0-9]+[.0-9]*)")
  file(GLOB_RECURSE cmake_files "${stage}/usr/lib/cmake/*.cmake" "${stage}/usr/share/*.cmake")
  foreach(f IN LISTS cmake_files)
    if(IS_SYMLINK "${f}")
      continue()
    endif()
    file(READ "${f}" text)
    set(fixed "${text}")
    # 2: target properties naming absolute /usr paths -- host paths: some
    #    exist on the host (FreeBSD has /usr/lib/libm.so) and would be linked.
    #    (These values are ;-joined path lists, and a CMake list splits at
    #    every ;: matched on a copy with ; stood in for, each stays whole.)
    if(fixed MATCHES "/usr/")
      string(REPLACE ";" "<xplasma-semicolon>" flat "${fixed}")
      string(REGEX MATCHALL "${props}" uses "${flat}")
      foreach(use IN LISTS uses)
        string(REGEX REPLACE "(\"|<xplasma-semicolon>)/usr/" "\\1\${CMAKE_SYSROOT}/usr/" rooted "${use}")
        string(REPLACE "${use}" "${rooted}" flat "${flat}")
      endforeach()
      string(REPLACE "<xplasma-semicolon>" ";" fixed "${flat}")
    endif()
    # 3: a package whose prefix lies a directory too high (AppStreamQt's
    #    ../../../../; Arch's /usr check hides it, a sysroot doesn't).
    if(f MATCHES "/usr/lib/cmake/[^/]+/[^/]+\\.cmake$")
      string(REPLACE "CMAKE_CURRENT_LIST_DIR}/../../../../\"" "CMAKE_CURRENT_LIST_DIR}/../../../\"" fixed "${fixed}")
    endif()
    # 4: requests for a newer Qt than the sysroot's: a package built against
    #    a later Qt asks for that one, not for its real minimum.
    string(REGEX MATCHALL "${qt_request}" requests "${fixed}")
    foreach(request IN LISTS requests)
      string(REGEX MATCH "[0-9]+\\.[0-9]+[.0-9]*" wanted "${request}")
      if(wanted VERSION_GREATER qt_version)
        string(REPLACE "${wanted}" "${qt_version}" lowered "${request}")
        string(REPLACE "${request}" "${lowered}" fixed "${fixed}")
      endif()
    endforeach()
    if(NOT fixed STREQUAL text)
      file(WRITE "${f}" "${fixed}")
    endif()
  endforeach()

  # Inert: nothing in the sysroot may run, not even through the Linuxulator.
  # (Readable first: some packages ship files their owner can't read, like
  # D-Bus's setuid launch helper, ---x--x---, and file(CHMOD) can't see those.)
  execute_process(COMMAND chmod -R u+rw "${stage}" RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sdk: couldn't make ${stage} readable")
  endif()
  file(GLOB_RECURSE everything LIST_DIRECTORIES false "${stage}/*")
  set(regular "")
  foreach(f IN LISTS everything)
    if(NOT IS_SYMLINK "${f}")
      list(APPEND regular "${f}")
    endif()
  endforeach()
  file(CHMOD ${regular} FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)

  # The guard: after the fix-ups, nothing may point at the host.
  set(bad "")
  file(GLOB_RECURSE entries LIST_DIRECTORIES true "${stage}/*")
  foreach(link IN LISTS entries)
    if(IS_SYMLINK "${link}")
      file(READ_SYMLINK "${link}" target)
      if(IS_ABSOLUTE "${target}")
        string(APPEND bad "\n  absolute link: ${link} -> ${target}")
      endif()
    endif()
  endforeach()
  foreach(f IN LISTS cmake_files)
    if(IS_SYMLINK "${f}")
      continue()
    endif()
    file(READ "${f}" text)
    string(REPLACE ";" "<xplasma-semicolon>" flat "${text}")
    string(REGEX MATCHALL "${props}" uses "${flat}")
    foreach(use IN LISTS uses)
      if(use MATCHES "(\"|<xplasma-semicolon>)/usr/")
        string(REPLACE "<xplasma-semicolon>" ";" use "${use}")
        string(APPEND bad "\n  host path: ${f}: ${use}")
      endif()
    endforeach()
    string(REGEX MATCHALL "${qt_request}" requests "${text}")
    foreach(request IN LISTS requests)
      string(REGEX MATCH "[0-9]+\\.[0-9]+[.0-9]*" wanted "${request}")
      if(wanted VERSION_GREATER qt_version)
        string(APPEND bad "\n  newer Qt: ${f}: ${request}")
      endif()
    endforeach()
  endforeach()
  if(bad)
    message(FATAL_ERROR "sdk: Plasma ${SERIES}'s sysroot points at the host:${bad}")
  endif()
  file(WRITE "${stage}/.xplasma-sdk-id" "${sysroot_id}")
  file(REMOVE_RECURSE "${sysroot}")
  file(RENAME "${stage}" "${sysroot}")
endif()

# -- KConfig's compiler: needs ECM, which the sysroot has (it's CMake only) --
sdk_unpack("${kconfig_archive}" kconfig_source)
sdk_host_build(kconfig-${kf_version} "${kconfig_source}" TARGETS kconfig_compiler_kf6
  ARGS -DCMAKE_PREFIX_PATH=${qt_host} -DECM_DIR=${sysroot}/usr/share/ECM/cmake
       -DBUILD_TESTING=OFF -DKCONFIG_USE_QML=OFF -DKCONFIG_USE_GUI=OFF
       -DBUILD_PYTHON_BINDINGS=OFF -DBUILD_QCH=OFF -DKF_SKIP_PO_PROCESSING=ON
       # (Never the host's own packages, in its prefixes or derived from PATH:
       # KConfig 6.24's docs step otherwise found the system's Qt6Tools, of
       # another Qt version. Without them it skips the docs, as it should.)
       -DCMAKE_FIND_USE_CMAKE_SYSTEM_PATH=OFF -DCMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH=OFF
       -DCMAKE_DISABLE_FIND_PACKAGE_Qt6Tools=ON -DCMAKE_DISABLE_FIND_PACKAGE_Qt6ToolsTools=ON)
set(kconfig_compiler "${SDK}/host/build/kconfig-${kf_version}/bin/kconfig_compiler_kf6")
if(SDK_HOST_BUILT)
  sdk_check_host_links("${SDK}/host/build/kconfig-${kf_version}/bin" "${qt_host}/lib")
endif()

# -- tools.cmake --------------------------------------------------------------
# From plasma-tools.cmake.in: a file of its own, not part of this script's
# hash, so a change to it reconfigures the fork builds without rebuilding
# the sysroots. (configure_file rewrites it only when it changes: every fork
# build tree depends on it, and a newer one sends each back through CMake.)
configure_file("${here}/plasma-tools.cmake.in" "${out}/tools.cmake" @ONLY)
message(STATUS "sdk: Plasma ${SERIES} ready: ${out}")
