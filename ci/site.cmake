# SPDX-License-Identifier: GPL-3.0-or-later
# The download site for a release, from project.ini and the installer
# (build/XPlasma-Setup-Linux-x64):
#
#   cmake -DROOT=. -DOUT=build/site -P ci/site.cmake
#
# Three files into OUT: index.html (ci/site/index.html filled in),
# latest.json (what the update check reads: project.ini's UpdatesUrl) and
# XPlasma-Setup-Linux-x64. Only when project.ini's Version is newer than the release
# the site has now: otherwise OUT is left empty, and ci/publish.sh deploys
# nothing.
#
#   cmake -DROOT=. -DOUT=build/site -DCHECK=build/release.check -P ci/site.cmake
#
# CHECK: only whether there's a release to make -- "new" or "out" written to
# that file -- and nothing else (the Jenkins job skips building without one).
cmake_minimum_required(VERSION 3.24)
foreach(var ROOT OUT)
  if(NOT ${var})
    message(FATAL_ERROR "site: set -D${var}")
  endif()
endforeach()
get_filename_component(ROOT "${ROOT}" ABSOLUTE)
get_filename_component(OUT "${OUT}" ABSOLUTE)
file(REMOVE_RECURSE "${OUT}")

# project.ini's values. Notes may take several lines, a Notes= each: they're
# joined with newlines.
file(STRINGS "${ROOT}/project.ini" ini)
foreach(key Version Notes UpdatesUrl IssuesUrl OldestPlasma)
  set(${key} "")
  foreach(line IN LISTS ini)
    if(line MATCHES "^${key}=(.*)$")
      if(key STREQUAL "Notes" AND NOT Notes STREQUAL "")
        string(APPEND Notes "\n${CMAKE_MATCH_1}")
      else()
        set(${key} "${CMAKE_MATCH_1}")
      endif()
    endif()
  endforeach()
endforeach()
if(NOT Version MATCHES "^[0-9]+$" OR NOT UpdatesUrl MATCHES "^(https://.+/)latest\\.json$")
  message(FATAL_ERROR "site: project.ini needs a whole-number Version and an UpdatesUrl ending in latest.json")
endif()
set(base "${CMAKE_MATCH_1}")
string(REGEX REPLACE "/issues/?$" "" repo "${IssuesUrl}")

# The release out now: none when there's no site yet (404).
file(DOWNLOAD "${UpdatesUrl}" "${OUT}.live.json" STATUS st INACTIVITY_TIMEOUT 60)
list(GET st 0 code)
set(live 0)
if(code EQUAL 0)
  file(READ "${OUT}.live.json" live_json)
  string(JSON live ERROR_VARIABLE err GET "${live_json}" version)
  if(err)
    message(FATAL_ERROR "site: ${UpdatesUrl} has no version: ${err}")
  endif()
endif()
file(REMOVE "${OUT}.live.json")
if(CHECK)
  if(live LESS Version)
    file(WRITE "${CHECK}" "new\n")
    message(STATUS "site: release ${Version} is new (the site has ${live})")
  else()
    file(WRITE "${CHECK}" "out\n")
    message(STATUS "site: release ${live} is out already")
  endif()
  return()
endif()
if(NOT live LESS Version)
  message(STATUS "site: release ${live} is out already (a new one: Version one higher)")
  return()
endif()

# The installers, a platform and a file each (build/FILE): the download
# table's rows. latest.json's sha256 is the first's.
set(installers "Linux x64|XPlasma-Setup-Linux-x64")
file(MAKE_DIRECTORY "${OUT}")
set(downloads "")
set(sha256 "")
foreach(installer IN LISTS installers)
  string(REPLACE "|" ";" f "${installer}")
  list(GET f 0 platform)
  list(GET f 1 name)
  set(path "${ROOT}/build/${name}")
  if(NOT EXISTS "${path}")
    message(FATAL_ERROR "site: no ${path} (./package.sh)")
  endif()
  file(SHA256 "${path}" hash)
  if(NOT sha256)
    set(sha256 "${hash}")
  endif()
  file(SIZE "${path}" bytes)
  math(EXPR tenths "(${bytes} * 10 + 524288) / 1048576")
  math(EXPR whole "${tenths} / 10")
  math(EXPR tenth "${tenths} % 10")
  if(downloads)
    # (each row on its own line, at the placeholder's indentation)
    string(APPEND downloads "\n\t\t\t\t")
  endif()
  string(APPEND downloads "<tr><td>${platform}</td><td><a href=\"${name}\">${name}</a></td>"
                          "<td>${whole}.${tenth} MB</td><td><code>${hash}</code></td></tr>")
  file(COPY_FILE "${path}" "${OUT}/${name}")
endforeach()

# latest.json: {"version": N, "page": ..., "notes": ..., "sha256": ...}
string(REPLACE "\\" "\\\\" json_notes "${Notes}")
string(REPLACE "\"" "\\\"" json_notes "${json_notes}")
string(REPLACE "\n" "\\n" json_notes "${json_notes}")
set(json "{}")
string(JSON json SET "${json}" version "${Version}")
string(JSON json SET "${json}" page "\"${base}\"")
string(JSON json SET "${json}" notes "\"${json_notes}\"")
string(JSON json SET "${json}" sha256 "\"${sha256}\"")

# index.html: the values HTML-escaped.
foreach(var Notes repo IssuesUrl)
  string(REPLACE "&" "&amp;" html "${${var}}")
  string(REPLACE "<" "&lt;" html "${html}")
  string(REPLACE ">" "&gt;" html "${html}")
  string(REPLACE "\"" "&quot;" html "${html}")
  set(html_${var} "${html}")
endforeach()
set(VERSION "${Version}")
set(OLDEST_PLASMA "${OldestPlasma}")
# (a line each: <br> between them, for the page's paragraph)
string(REPLACE "\n" "<br>\n" NOTES "${html_Notes}")
set(DOWNLOADS "${downloads}")
set(REPO_URL "${html_repo}")
set(ISSUES_URL "${html_IssuesUrl}")
configure_file("${ROOT}/ci/site/index.html" "${OUT}/index.html" @ONLY)
file(WRITE "${OUT}/latest.json" "${json}\n")
message(STATUS "site: release ${Version} (the site has ${live}) in ${OUT}")
