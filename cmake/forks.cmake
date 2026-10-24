# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-build XPlasma's forks of one Plasma series' widgets for Linux, against
# the series' SDK (cmake/sdk/plasma.cmake):
#
#   cmake -DROOT=. -DSDK=build/sdk -DSERIES=6.8 -DHOST_QT=6.8.3 -DHOST_CC=/abs/clang \
#         -DHOST_CXX=/abs/clang++ -DOBJDUMP=/abs/llvm-objdump [-DJOBS=N] -P cmake/forks.cmake
#
# Into build/linux-forks/SERIES/:
#   work/   the series' Plasma sources, patched by `xplasma-forktool
#           fork-sources` (built for this host against the SDK's Qt:
#           XPLASMA_HOST_TOOL)
#   build/  a build tree per project: XPlasma's targets only; and one for the
#           power chooser's layer-surface plugin (src/app/layershell/)
#   out/plasma/applets/  the plugins (and out/plasma/xplasma-layershell.so),
#           replaced only when every one is built
#           and passes: no private Qt API, no Qt newer than the series'
#           oldest, no glibc newer than 2.34, no search path into the build
cmake_minimum_required(VERSION 3.24)
foreach(var ROOT SDK SERIES HOST_QT HOST_CC HOST_CXX OBJDUMP)
  if(NOT ${var})
    message(FATAL_ERROR "forks: set -D${var}")
  endif()
endforeach()
if(NOT JOBS)
  set(JOBS 3)
endif()
get_filename_component(ROOT "${ROOT}" ABSOLUTE)
get_filename_component(SDK "${SDK}" ABSOLUTE)
include("${ROOT}/cmake/sdk/common.cmake")
set(series_sdk "${SDK}/plasma-${SERIES}")
if(NOT EXISTS "${series_sdk}/tools.cmake")
  message(FATAL_ERROR "forks: no SDK for Plasma ${SERIES} (cmake/sdk/plasma.cmake makes it)")
endif()
set(dir "${ROOT}/build/linux-forks/${SERIES}")
# (build/ too: each project's configure log is written beside its tree, and
# a log in a missing directory fails the configure before it starts.)
file(MAKE_DIRECTORY "${dir}" "${dir}/build")

# The forks' build tool, for this host: fork-info and fork-sources. (Only it:
# the rest of the app, changed, doesn't rebuild it.)
sdk_host_build(xplasma-host-tool "${ROOT}" TARGETS xplasma-forktool
  ARGS -DQT_MAJOR=6 -DXPLASMA_HOST_TOOL=ON -DCMAKE_PREFIX_PATH=${SDK}/host/qt-${HOST_QT}
       -DCMAKE_FIND_USE_CMAKE_SYSTEM_PATH=OFF -DCMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH=OFF)
set(xplasma "${SDK}/host/build/xplasma-host-tool/src/app/xplasma-forktool")
if(SDK_HOST_BUILT)
  sdk_check_host_links("${SDK}/host/build/xplasma-host-tool/src/app" "${SDK}/host/qt-${HOST_QT}/lib")
endif()
execute_process(COMMAND "${xplasma}" fork-info "${SERIES}" OUTPUT_VARIABLE info RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "forks: xplasma-forktool fork-info ${SERIES} failed")
endif()
string(REGEX MATCH "qtfloor ([0-9.]+)" _ "${info}")
set(qt_floor "${CMAKE_MATCH_1}")
string(REGEX MATCHALL "source [^\n]+" sources "${info}")
string(REGEX MATCHALL "target [^\n]+" targets "${info}")

# The sources, pinned in forks.json (KDE's betas, x.y.90 and up, are in
# unstable/), unpacked under the SDK's src/, then patched into work/.
set(manifest "")
foreach(line IN LISTS sources)
  string(REPLACE " " ";" f "${line}")
  list(GET f 1 project)
  list(GET f 2 version)
  list(GET f 3 sha)
  set(where stable)
  if(version MATCHES "\\.9[0-9]$")
    set(where unstable)
  endif()
  string(APPEND manifest "${sha} https://download.kde.org/${where}/plasma/${version}/${project}-${version}.tar.xz\n")
  set(version_${project} "${version}")
endforeach()
file(WRITE "${dir}/sources" "${manifest}")
sdk_fetch("${dir}/sources" archives)
foreach(archive IN LISTS archives)
  sdk_unpack("${archive}" source)
endforeach()
execute_process(COMMAND "${xplasma}" fork-sources "${SERIES}" "${SDK}/src" "${dir}/work"
                RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "forks: xplasma-forktool fork-sources ${SERIES} failed")
endif()

# Each project: XPlasma's targets only, against the series' SDK. (From
# scratch when the SDK, the compiler, the pinned source or how it's configured
# changed: the cache holds paths into the first three, and a tree keeps the
# source and settings it was made from.) No build-tree RUNPATH: the plugins
# are taken from the tree as they are, and one linking a library the project
# builds (notifications: libnotificationmanager) would point into it.
file(READ "${series_sdk}/sysroot/.xplasma-sdk-id" sdk_id)
set(configure -G Ninja -DCMAKE_MAKE_PROGRAM=${SDK_NINJA}
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DBUILD_KCM_TABLET=OFF
    -DCMAKE_SKIP_BUILD_RPATH=ON
    -DCMAKE_TOOLCHAIN_FILE=${ROOT}/cmake/toolchains/linux-x86_64-clang.cmake
    -DXPLASMA_LINUX_SYSROOT=${series_sdk}/sysroot
    -DXPLASMA_HOST_CC=${HOST_CC} -DXPLASMA_HOST_CXX=${HOST_CXX}
    -DCMAKE_PROJECT_INCLUDE_BEFORE=${series_sdk}/tools.cmake)
set(plugins "")
set(projects "")
foreach(line IN LISTS targets)
  string(REPLACE " " ";" f "${line}")
  list(GET f 1 project)
  list(GET f 2 target)
  list(APPEND projects "${project}")
  list(APPEND targets_${project} "${target}")
endforeach()
list(REMOVE_DUPLICATES projects)
foreach(project IN LISTS projects)
  set(build "${dir}/build/${project}")
  set(source "${dir}/work/${project}-${version_${project}}")
  string(SHA256 id "${sdk_id};${HOST_CC};${HOST_CXX};${source};${configure}")
  set(fresh "")
  if(EXISTS "${build}/CMakeCache.txt")
    set(old "")
    if(EXISTS "${build}/.xplasma-id")
      file(READ "${build}/.xplasma-id" old)
    endif()
    if(NOT old STREQUAL id)
      set(fresh --fresh)
    endif()
  endif()
  message(STATUS "forks: Plasma ${SERIES}: ${project} ${version_${project}}: ${targets_${project}}")
  # (Configured already against this SDK: Ninja reruns CMake itself if the
  # project's CMake files change.)
  if(NOT fresh AND EXISTS "${build}/build.ninja")
    set(rc 0)
  else()
  execute_process(COMMAND "${CMAKE_COMMAND}" ${fresh} -S "${source}" -B "${build}" ${configure}
                  OUTPUT_FILE "${build}.configure.log" ERROR_FILE "${build}.configure.log"
                  RESULT_VARIABLE rc)
  endif()
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "forks: ${project} didn't configure: see ${build}.configure.log")
  endif()
  file(WRITE "${build}/.xplasma-id" "${id}")
  execute_process(COMMAND "${CMAKE_COMMAND}" --build "${build}" --target ${targets_${project}}
                    --parallel ${JOBS}
                  RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "forks: ${project} didn't build")
  endif()
  foreach(target IN LISTS targets_${project})
    list(APPEND plugins "${build}/bin/plasma/applets/${target}.so")
  endforeach()
endforeach()

# The power chooser's Wayland layer-surface plugin (src/app/layershell/),
# against this series' layer-shell-qt: beside the widgets, out/plasma/.
set(build "${dir}/build/xplasma-layershell")
string(SHA256 id "${sdk_id};${HOST_CC};${HOST_CXX};${configure}")
set(fresh "")
if(EXISTS "${build}/CMakeCache.txt")
  set(old "")
  if(EXISTS "${build}/.xplasma-id")
    file(READ "${build}/.xplasma-id" old)
  endif()
  if(NOT old STREQUAL id)
    set(fresh --fresh)
  endif()
endif()
if(fresh OR NOT EXISTS "${build}/build.ninja")
  execute_process(COMMAND "${CMAKE_COMMAND}" ${fresh} -S "${ROOT}/src/app/layershell" -B "${build}" ${configure}
                  OUTPUT_FILE "${build}.configure.log" ERROR_FILE "${build}.configure.log"
                  RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "forks: xplasma-layershell didn't configure: see ${build}.configure.log")
  endif()
endif()
file(WRITE "${build}/.xplasma-id" "${id}")
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${build}" --parallel ${JOBS} RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "forks: xplasma-layershell didn't build")
endif()
set(layershell "${build}/xplasma-layershell.so")

# Every plugin portable, or none is put out: public Qt API only, nothing past
# the series' oldest Qt, glibc no newer than the app's.
set(bad "")
set(report "")
foreach(so IN LISTS plugins layershell)
  get_filename_component(name "${so}" NAME)
  execute_process(COMMAND "${OBJDUMP}" -T "${so}" OUTPUT_VARIABLE dump RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    string(APPEND bad "\n  ${name}: unreadable")
    continue()
  endif()
  if(dump MATCHES "PRIVATE_API")
    string(APPEND bad "\n  ${name}: uses Qt's private API")
  endif()
  execute_process(COMMAND "${OBJDUMP}" -p "${so}" OUTPUT_VARIABLE headers)
  if(headers MATCHES "(RUN)?PATH +([^\n]*)")
    string(APPEND bad "\n  ${name}: has a library search path (${CMAKE_MATCH_2}) where it was built")
  endif()
  string(REGEX MATCHALL "Qt_6\\.[0-9]+" qts "${dump}")
  set(newest_qt 6.0)
  foreach(v IN LISTS qts)
    string(REPLACE "Qt_" "" v "${v}")
    if(v VERSION_GREATER newest_qt)
      set(newest_qt "${v}")
    endif()
  endforeach()
  if(newest_qt VERSION_GREATER qt_floor)
    string(APPEND bad "\n  ${name}: needs Qt ${newest_qt} (Plasma ${SERIES} runs on ${qt_floor})")
  endif()
  string(REGEX MATCHALL "GLIBC_[0-9.]+" glibcs "${dump}")
  set(newest_glibc 2.0)
  foreach(v IN LISTS glibcs)
    string(REPLACE "GLIBC_" "" v "${v}")
    if(v VERSION_GREATER newest_glibc)
      set(newest_glibc "${v}")
    endif()
  endforeach()
  if(newest_glibc VERSION_GREATER 2.34)
    string(APPEND bad "\n  ${name}: needs glibc ${newest_glibc}")
  endif()
  string(APPEND report "\n  ok   ${name}  (Qt ${newest_qt} <= ${qt_floor}, glibc ${newest_glibc})")
endforeach()
if(bad)
  message(FATAL_ERROR "forks: Plasma ${SERIES}'s plugins aren't portable:${bad}")
endif()
message(STATUS "forks: Plasma ${SERIES}:${report}")

set(fresh_out "${dir}/.out-new")
file(REMOVE_RECURSE "${fresh_out}")
file(MAKE_DIRECTORY "${fresh_out}/plasma/applets")
file(COPY ${plugins} DESTINATION "${fresh_out}/plasma/applets")
file(COPY "${layershell}" DESTINATION "${fresh_out}/plasma")
file(REMOVE_RECURSE "${dir}/out")
file(RENAME "${fresh_out}" "${dir}/out")
