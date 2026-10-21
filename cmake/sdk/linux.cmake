# SPDX-License-Identifier: GPL-3.0-or-later
# Provision the Linux x86_64 SDK that ./build.sh linux builds against:
#
#   cmake -DSDK=build/sdk -DHOST_CC=/abs/clang -DHOST_CXX=/abs/clang++ [-DJOBS=N] -P cmake/sdk/linux.cmake
#
# Everything comes from linux-x86_64.sources, checked against its SHA-256.
# CMake itself downloads, verifies and unpacks, so the host needs nothing but
# Clang, CMake and Ninja. Two kinds of result:
#   host/qt6, host/qt5-moc  Qt's code generators, built for the host from source
#   sysroot/                the target's headers and link-time libraries:
#                           pruned to what linking reads, and never executable
# Each result is rebuilt only when what it's made from changes.
cmake_minimum_required(VERSION 3.24)
foreach(var SDK HOST_CC HOST_CXX)
  if(NOT ${var})
    message(FATAL_ERROR "sdk: set -D${var}")
  endif()
endforeach()
if(NOT JOBS)
  set(JOBS 3)
endif()
get_filename_component(SDK "${SDK}" ABSOLUTE)
set(here "${CMAKE_CURRENT_LIST_DIR}")
set(manifest "${here}/linux-x86_64.sources")
file(SHA256 "${manifest}" manifest_id)
file(SHA256 "${CMAKE_CURRENT_LIST_FILE}" script_id)

# -- Fetch ------------------------------------------------------------------
file(STRINGS "${manifest}" lines REGEX "^[0-9a-f]+ ")
set(rpms "")
set(qt_binaries "")
# (Each line: the SHA-256, then one or more URLs to try in turn -- a release
# that moves to an archive later, say -- all for the same file.)
foreach(line IN LISTS lines)
  string(REPLACE " " ";" fields "${line}")
  list(POP_FRONT fields sha)
  list(GET fields 0 url)
  get_filename_component(name "${url}" NAME)
  set(file "${SDK}/downloads/${name}")
  set(have "")
  if(EXISTS "${file}")
    file(SHA256 "${file}" have)
  endif()
  if(NOT have STREQUAL sha)
    message(STATUS "sdk: fetching ${name}")
    set(errors "")
    # (Checked here, not by EXPECTED_HASH: that makes any failed download
    # fatal, so the next URL would never get its turn.)
    set(got "")
    foreach(url IN LISTS fields)
      file(DOWNLOAD "${url}" "${file}.part" STATUS st)
      list(GET st 0 code)
      if(code EQUAL 0)
        file(SHA256 "${file}.part" got)
        if(got STREQUAL sha)
          break()
        endif()
        set(st "SHA-256 ${got}, not ${sha}")
      endif()
      file(REMOVE "${file}.part")
      string(APPEND errors "\n  ${url}: ${st}")
    endforeach()
    if(NOT got STREQUAL sha)
      message(FATAL_ERROR "sdk: couldn't fetch ${name}:${errors}")
    endif()
    file(RENAME "${file}.part" "${file}")
  endif()
  if(name MATCHES "\\.rpm$")
    list(APPEND rpms "${file}")
  elseif(name MATCHES "\\.7z$")
    list(APPEND qt_binaries "${file}")
  elseif(name MATCHES "^qtbase-everywhere-src-6\\.")
    set(qt6_source_archive "${file}")
  elseif(name MATCHES "^qtbase-everywhere-src-5\\.")
    set(qt5_source_archive "${file}")
  else()
    message(FATAL_ERROR "sdk: what is ${name} for?")
  endif()
endforeach()

# -- Host tools ---------------------------------------------------------------
# unpack(ARCHIVE OUT_VAR): the archive's single top directory, under src/.
function(unpack archive out)
  get_filename_component(name "${archive}" NAME)
  string(REGEX REPLACE "\\.tar\\.xz$" "" top "${name}")
  set(dir "${SDK}/src/${top}")
  if(NOT EXISTS "${dir}/.unpacked")
    file(REMOVE_RECURSE "${dir}" "${SDK}/src/.${top}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${SDK}/src/.${top}")
    file(RENAME "${SDK}/src/.${top}/${top}" "${dir}")
    file(REMOVE_RECURSE "${SDK}/src/.${top}")
    file(TOUCH "${dir}/.unpacked")
  endif()
  set(${out} "${dir}" PARENT_SCOPE)
endfunction()

# host_build(NAME SOURCE TARGET ARGS...): configure (again, from scratch, if
# anything it depends on changed) and build TARGET in host/NAME.
function(host_build name source target)
  set(dir "${SDK}/host/${name}")
  string(SHA256 id "${HOST_CC};${HOST_CXX};${source};${ARGN}")
  set(fresh "")
  if(EXISTS "${dir}/.xplasma-id")
    file(READ "${dir}/.xplasma-id" old)
    if(NOT old STREQUAL id)
      set(fresh --fresh)
    endif()
  endif()
  if(fresh OR NOT EXISTS "${dir}/build.ninja")
    message(STATUS "sdk: configuring host ${name}")
    execute_process(COMMAND "${CMAKE_COMMAND}" ${fresh} -S "${source}" -B "${dir}" -G Ninja
                      -DCMAKE_BUILD_TYPE=Release
                      -DCMAKE_C_COMPILER=${HOST_CC} -DCMAKE_CXX_COMPILER=${HOST_CXX} ${ARGN}
                    OUTPUT_FILE "${SDK}/host/${name}.configure.log"
                    ERROR_FILE "${SDK}/host/${name}.configure.log"
                    RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "sdk: host ${name} didn't configure: see ${SDK}/host/${name}.configure.log")
    endif()
    file(WRITE "${dir}/.xplasma-id" "${id}")
  endif()
  execute_process(COMMAND "${CMAKE_COMMAND}" --build "${dir}" --target ${target} --parallel ${JOBS}
                  RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sdk: host ${name} didn't build")
  endif()
endfunction()

file(MAKE_DIRECTORY "${SDK}/src" "${SDK}/host")
# Qt 6's tools (moc, rcc, uic, qdbusxml2cpp, ...), found by the target Qt
# through QT_HOST_PATH: every module the target's Core, Gui, Widgets and DBus
# need tools from must be on. The rest of Qt, and every optional system
# library it could use (libdbus too: the D-Bus tools don't need it), is off,
# so the host needs none of them.
unpack("${qt6_source_archive}" qt6_source)
set(qt6_args -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_BENCHMARKS=OFF
  -DFEATURE_dbus_linked=OFF -DFEATURE_icu=OFF -DFEATURE_glib=OFF -DFEATURE_opengl=OFF
  -DFEATURE_xcb=OFF -DFEATURE_xlib=OFF -DFEATURE_libudev=OFF -DFEATURE_fontconfig=OFF
  -DFEATURE_vulkan=OFF -DFEATURE_openssl=OFF -DFEATURE_gssapi=OFF -DFEATURE_zstd=OFF
  -DFEATURE_brotli=OFF -DFEATURE_sql=OFF -DFEATURE_network=OFF -DFEATURE_printsupport=OFF
  -DFEATURE_system_zlib=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_doubleconversion=OFF
  -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_freetype=OFF -DFEATURE_system_libb2=OFF
  -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF)
# (Qt 6.8 detects FreeBSD's inotify shim, but its FreeBSD file watcher is
# kqueue's: the two clash.)
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "FreeBSD")
  list(APPEND qt6_args -DFEATURE_inotify=OFF)
endif()
host_build(qt6 "${qt6_source}" host_tools ${qt6_args})

# Qt 5's moc, by cmake/qt5-moc (Qt 5's own configure wants make and Perl).
unpack("${qt5_source_archive}" qt5_source)
host_build(qt5-moc "${here}/../qt5-moc" moc -DQT5_SOURCE_DIR=${qt5_source})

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
file(CREATE_LINK usr/lib64 "${stage}/lib64" SYMBOLIC)
file(CREATE_LINK usr/lib "${stage}/lib" SYMBOLIC)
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
