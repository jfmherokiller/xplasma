# SPDX-License-Identifier: GPL-3.0-or-later
# Pin the SDK of one Plasma series: write cmake/sdk/plasma-SERIES.sources from
# the Arch Linux Archive snapshots that forks.json names for it.
#
#   cmake -DSERIES=6.8 [-DWORK=build/sdk/resolve] -P cmake/sdk/resolve-plasma.cmake
#
# Run by hand when a series is added or moved to another snapshot; builds only
# read the manifest it writes. What goes in:
# - Arch packages: what plasma-workspace and plasma-desktop depend on (to run
#   or to build), and what those depend on in turn -- but only through
#   packages with something a build reads (headers, CMake or pkg-config
#   files), so programs, drivers, fonts and the like stay out. Qt's packages
#   come from archQtSnapshot: the series' oldest Qt, which may predate the
#   series. glibc, kernel headers and GCC's runtime come from the SDK's Rocky
#   base instead (glibc 2.34), so they're left out.
# - The sources of the host tools the series' build runs: Qt's (qtbase,
#   qtshadertools, qtdeclarative, and qtwayland before 6.12 folded it into
#   qtbase) at exactly the Qt the packages have, KConfig's kconfig_compiler
#   and wayland-scanner at the snapshot's versions. Qt's and KDE's own
#   published checksums are verified first.
cmake_minimum_required(VERSION 3.24)
if(NOT SERIES)
  message(FATAL_ERROR "resolve: set -DSERIES (e.g. 6.8)")
endif()
set(here "${CMAKE_CURRENT_LIST_DIR}")
if(NOT WORK)
  set(WORK "${here}/../../build/sdk/resolve")
endif()
get_filename_component(WORK "${WORK}" ABSOLUTE)
file(MAKE_DIRECTORY "${WORK}")
file(READ "${here}/../../src/app/overrides/forks.json" forks)
string(JSON snapshot GET "${forks}" "${SERIES}" archSnapshot)
string(JSON qt_snapshot GET "${forks}" "${SERIES}" archQtSnapshot)
set(archive "https://archive.archlinux.org")
# Packages Rocky's base provides, and ones nothing is built against.
set(excluded glibc linux-api-headers gcc gcc-libs libgcc libstdc++ libxcrypt
    bash python perl shadow pam systemd)

function(download url file)
  if(NOT EXISTS "${file}")
    message(STATUS "resolve: fetching ${url}")
    file(DOWNLOAD "${url}" "${file}.part" STATUS st INACTIVITY_TIMEOUT 60)
    list(GET st 0 code)
    if(NOT code EQUAL 0)
      file(REMOVE "${file}.part")
      message(FATAL_ERROR "resolve: ${url}: ${st}")
    endif()
    file(RENAME "${file}.part" "${file}")
  endif()
endfunction()

# load_db(DATE PREFIX [FILES]): the core and extra databases of an Arch
# snapshot, unpacked; sets PREFIX_names and, per package,
# PREFIX_<name>_{file,sha,repo,deps,makedeps,provides}, and with FILES
# PREFIX_dev: the packages that ship headers, CMake or pkg-config files.
macro(load_db date prefix)
  set(_kinds ${ARGN})   # (in a macro, ARGN is text, not a variable IN_LIST can read)
  string(REPLACE "/" "-" tag "${date}")
  set(${prefix}_names "")
  set(${prefix}_dev "")
  foreach(repo core extra)
    foreach(kind db ${ARGN})
      set(dir "${WORK}/${tag}-${repo}-${kind}")
      if(NOT EXISTS "${dir}/.unpacked")
        download("${archive}/repos/${date}/${repo}/os/x86_64/${repo}.${kind}" "${WORK}/${tag}-${repo}.${kind}")
        file(REMOVE_RECURSE "${dir}")
        file(ARCHIVE_EXTRACT INPUT "${WORK}/${tag}-${repo}.${kind}" DESTINATION "${dir}")
        file(TOUCH "${dir}/.unpacked")
      endif()
    endforeach()
    file(GLOB descs "${WORK}/${tag}-${repo}-db/*/desc")
    foreach(desc IN LISTS descs)
      file(READ "${desc}" text)
      # (desc: %SECTION% lines, each followed by its values, one per line)
      string(REGEX REPLACE "\n\n+" "\n" text "${text}")
      string(REPLACE "\n" ";" lines "${text}")
      set(section "")
      set(name "")
      foreach(v f s d m p)
        set(${v} "")
      endforeach()
      foreach(l IN LISTS lines)
        if(l MATCHES "^%(.*)%$")
          set(section "${CMAKE_MATCH_1}")
        elseif(section STREQUAL "NAME")
          set(name "${l}")
        elseif(section STREQUAL "FILENAME")
          set(f "${l}")
        elseif(section STREQUAL "SHA256SUM")
          set(s "${l}")
        elseif(section MATCHES "^(DEPENDS|MAKEDEPENDS|PROVIDES)$")
          string(REGEX REPLACE "[<>=].*" "" l "${l}")
          if(section STREQUAL "DEPENDS")
            list(APPEND d "${l}")
          elseif(section STREQUAL "MAKEDEPENDS")
            list(APPEND m "${l}")
          else()
            list(APPEND p "${l}")
          endif()
        endif()
      endforeach()
      list(APPEND ${prefix}_names "${name}")
      set(${prefix}_${name}_file "${f}")
      set(${prefix}_${name}_sha "${s}")
      set(${prefix}_${name}_repo "${repo}")
      set(${prefix}_${name}_deps "${d}")
      set(${prefix}_${name}_makedeps "${m}")
      foreach(provided IN LISTS p)
        if(NOT DEFINED ${prefix}_provider_${provided})
          set(${prefix}_provider_${provided} "${name}")
        endif()
      endforeach()
      if("files" IN_LIST _kinds)
        get_filename_component(pkgdir "${desc}" DIRECTORY)
        get_filename_component(pkgdir "${pkgdir}" NAME)
        file(STRINGS "${WORK}/${tag}-${repo}-files/${pkgdir}/files" dev LIMIT_COUNT 1
             REGEX "^usr/(include/|lib/cmake/|lib/pkgconfig/|share/pkgconfig/|share/ECM/|share/cmake/|(lib|share)/[^/]+/cmake/)")
        if(dev)
          list(APPEND ${prefix}_dev "${name}")
        endif()
      endif()
    endforeach()
  endforeach()
endmacro()

message(STATUS "resolve: Plasma ${SERIES}: KDE from ${snapshot}, Qt from ${qt_snapshot}")
load_db("${snapshot}" kde files)
load_db("${qt_snapshot}" qt)

# The closure: walked through every package (a library's headers can sit
# behind a program: networkmanager-qt -> networkmanager -> libnm), keeping
# only the build-relevant ones.
set(queue "")
foreach(root plasma-workspace plasma-desktop)
  list(APPEND queue ${kde_${root}_deps} ${kde_${root}_makedeps})
endforeach()
set(seen "")
set(chosen "")
while(queue)
  list(POP_FRONT queue want)
  if(DEFINED kde_${want}_file)
    set(pkg "${want}")
  elseif(DEFINED kde_provider_${want})
    set(pkg "${kde_provider_${want}}")
  else()
    continue()   # (a virtual package nothing here provides)
  endif()
  if(pkg IN_LIST seen OR pkg IN_LIST excluded)
    continue()
  endif()
  list(APPEND seen "${pkg}")
  list(APPEND queue ${kde_${pkg}_deps})
  if(pkg IN_LIST kde_dev)
    list(APPEND chosen "${pkg}")
  endif()
endwhile()
list(SORT chosen)

# Qt from its own snapshot (qt6-wayland too, while Qt still has it apart).
set(lines "")
set(qt_version "")
foreach(pkg IN LISTS chosen)
  set(db kde)
  set(date "${snapshot}")
  if(pkg MATCHES "^qt6-")
    if(NOT DEFINED qt_${pkg}_file)
      message(FATAL_ERROR "resolve: ${pkg} isn't in the ${qt_snapshot} snapshot")
    endif()
    set(db qt)
    set(date "${qt_snapshot}")
  endif()
  set(file "${${db}_${pkg}_file}")
  set(repo "${${db}_${pkg}_repo}")
  string(SUBSTRING "${pkg}" 0 1 initial)
  list(APPEND lines "${${db}_${pkg}_sha} ${archive}/repos/${date}/${repo}/os/x86_64/${file} ${archive}/packages/${initial}/${pkg}/${file}")
endforeach()
if(DEFINED qt_qt6-wayland_file AND NOT "qt6-wayland" IN_LIST chosen)
  set(file "${qt_qt6-wayland_file}")
  list(APPEND lines "${qt_qt6-wayland_sha} ${archive}/repos/${qt_snapshot}/${qt_qt6-wayland_repo}/os/x86_64/${file} ${archive}/packages/q/qt6-wayland/${file}")
endif()
string(REGEX MATCH "^qt6-base-([0-9]+\\.[0-9]+\\.[0-9]+)" _ "${qt_qt6-base_file}")
set(qt_version "${CMAKE_MATCH_1}")
string(REGEX MATCH "^kconfig-([0-9]+\\.[0-9]+)\\.[0-9]+" _ "${kde_kconfig_file}")
set(kf_minor "${CMAKE_MATCH_1}")
string(REGEX MATCH "^kconfig-([0-9.]+)-" _ "${kde_kconfig_file}")
set(kf_version "${CMAKE_MATCH_1}")
string(REGEX MATCH "^wayland-([0-9.]+)-" _ "${kde_wayland_file}")
set(wayland_version "${CMAKE_MATCH_1}")

# pin_source(URL PUBLISHED_SUM_URL ALGO): a source archive's SHA-256, after
# checking it against the checksum its publisher lists (if any).
function(pin_source url sums_url algo)
  get_filename_component(name "${url}" NAME)
  download("${url}" "${WORK}/${name}")
  if(sums_url)
    download("${sums_url}" "${WORK}/${name}.published")
    file(STRINGS "${WORK}/${name}.published" published REGEX "${name}$|^[0-9a-f]+$")
    string(REGEX MATCH "^[0-9a-f]+" published "${published}")
    file(${algo} "${WORK}/${name}" have)
    if(NOT have STREQUAL published)
      message(FATAL_ERROR "resolve: ${name}: ${algo} ${have}, published ${published}")
    endif()
  endif()
  file(SHA256 "${WORK}/${name}" sha)
  set(pinned "${pinned}${sha} ${url}\n" PARENT_SCOPE)
endfunction()
set(pinned "")
string(REGEX MATCH "^[0-9]+\\.[0-9]+" qt_minor "${qt_version}")
set(qt_src "https://download.qt.io/archive/qt/${qt_minor}/${qt_version}/submodules")
set(qt_modules qtbase qtshadertools qtdeclarative)
if(qt_version VERSION_LESS 6.12)
  list(APPEND qt_modules qtwayland)
endif()
foreach(module IN LISTS qt_modules)
  pin_source("${qt_src}/${module}-everywhere-src-${qt_version}.tar.xz" "${qt_src}/md5sums.txt" MD5)
endforeach()
set(kf_src "https://download.kde.org/stable/frameworks/${kf_minor}/kconfig-${kf_version}.tar.xz")
pin_source("${kf_src}" "${kf_src}.sha256" SHA256)
pin_source("https://gitlab.freedesktop.org/wayland/wayland/-/releases/${wayland_version}/downloads/wayland-${wayland_version}.tar.xz" "" "")

list(LENGTH chosen n)
string(REPLACE ";" "\n" packages "${lines}")
file(WRITE "${here}/plasma-${SERIES}.sources"
"# Plasma ${SERIES}'s SDK: written by resolve-plasma.cmake; don't edit.
# SHA-256 and URL(s). KDE and the rest from the Arch Linux Archive's
# ${snapshot} snapshot, Qt ${qt_version} from ${qt_snapshot}: ${n} packages.
# Host tool sources: Qt ${qt_version}, KConfig ${kf_version}, wayland ${wayland_version}.
${packages}
${pinned}")
message(STATUS "resolve: wrote plasma-${SERIES}.sources: ${n} packages, Qt ${qt_version}, KF ${kf_version}, wayland ${wayland_version}")
