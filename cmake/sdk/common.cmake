# SPDX-License-Identifier: GPL-3.0-or-later
# Shared by the SDK scripts (linux.cmake, ...): fetching pinned files,
# unpacking sources, and building host tools that the cross-builds run.
# Callers set SDK (the SDK's directory), HOST_CC, HOST_CXX, JOBS and OBJDUMP.

# sdk_fetch(MANIFEST OUT_VAR): every file a manifest names, fetched into
# downloads/ unless already there with the right SHA-256 (checked once, then
# again only if the file changes); OUT_VAR gets their paths, in manifest
# order. Each manifest line is the SHA-256, then one or more URLs to try in
# turn (a release that later moves to an archive, say).
function(sdk_fetch manifest out)
  file(STRINGS "${manifest}" lines REGEX "^[0-9a-f]+ ")
  set(files "")
  foreach(line IN LISTS lines)
    string(REPLACE " " ";" fields "${line}")
    list(POP_FRONT fields sha)
    list(GET fields 0 first)
    get_filename_component(name "${first}" NAME)
    set(file "${SDK}/downloads/${name}")
    # (Hashed once: a file that passed is remembered with its size and time
    # in downloads/.verified/, and hashed again only when either changes.)
    set(stamp "${SDK}/downloads/.verified/${name}")
    set(have "")
    if(EXISTS "${file}")
      file(SIZE "${file}" size)
      file(TIMESTAMP "${file}" mtime "%s" UTC)
      set(seen "")
      if(EXISTS "${stamp}")
        file(READ "${stamp}" seen)
      endif()
      if(seen STREQUAL "${sha} ${size} ${mtime}")
        set(have "${sha}")
      else()
        file(SHA256 "${file}" have)
        if(have STREQUAL sha)
          file(WRITE "${stamp}" "${sha} ${size} ${mtime}")
        endif()
      endif()
    endif()
    if(NOT have STREQUAL sha)
      message(STATUS "sdk: fetching ${name}")
      set(errors "")
      # (Checked here, not by EXPECTED_HASH: that makes any failed download
      # fatal, so the next URL would never get its turn.)
      # (A connection gone quiet for a minute -- the machine slept, say --
      # is given up on rather than waited for forever; each URL gets two tries.)
      set(got "")
      foreach(url IN LISTS fields)
        foreach(attempt 1 2)
          file(DOWNLOAD "${url}" "${file}.part" STATUS st INACTIVITY_TIMEOUT 60)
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
        if(got STREQUAL sha)
          break()
        endif()
      endforeach()
      if(NOT got STREQUAL sha)
        message(FATAL_ERROR "sdk: couldn't fetch ${name}:${errors}")
      endif()
      file(RENAME "${file}.part" "${file}")
      file(SIZE "${file}" size)
      file(TIMESTAMP "${file}" mtime "%s" UTC)
      file(WRITE "${stamp}" "${sha} ${size} ${mtime}")
    endif()
    list(APPEND files "${file}")
  endforeach()
  set(${out} "${files}" PARENT_SCOPE)
endfunction()

# sdk_unpack(ARCHIVE OUT_VAR): a source archive's single top directory,
# unpacked once under src/.
function(sdk_unpack archive out)
  get_filename_component(name "${archive}" NAME)
  string(REGEX REPLACE "\\.tar\\.(xz|gz|bz2)$" "" top "${name}")
  set(dir "${SDK}/src/${top}")
  if(NOT EXISTS "${dir}/.unpacked")
    file(REMOVE_RECURSE "${dir}" "${SDK}/src/.${top}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${SDK}/src/.${top}")
    file(GLOB inner "${SDK}/src/.${top}/*")
    list(LENGTH inner n)
    if(NOT n EQUAL 1)
      message(FATAL_ERROR "sdk: ${name} has no single top directory")
    endif()
    file(RENAME "${inner}" "${dir}")
    file(REMOVE_RECURSE "${SDK}/src/.${top}")
    file(TOUCH "${dir}/.unpacked")
  endif()
  set(${out} "${dir}" PARENT_SCOPE)
endfunction()

# Ninja, named explicitly: a host build may turn off CMake's PATH-derived
# search (to keep the host's packages out), which is also how it finds Ninja.
find_program(SDK_NINJA ninja REQUIRED)

# sdk_host_build(NAME SOURCE [TARGETS t...] [INSTALL] [ARGS a...]): configure
# SOURCE for the host in host/build/NAME (from scratch when anything it's made
# from changed), build TARGETS (default: everything), and with INSTALL install
# it into the prefix the ARGS give it. A stamp records success, so a repeat run
# only asks Ninja whether anything is out of date.
function(sdk_host_build name source)
  cmake_parse_arguments(PARSE_ARGV 2 arg "INSTALL" "" "TARGETS;ARGS")
  set(dir "${SDK}/host/build/${name}")
  set(log "${SDK}/host/build/${name}.log")
  string(SHA256 id "${HOST_CC};${HOST_CXX};${source};${arg_TARGETS};${arg_INSTALL};${arg_ARGS}")
  set(fresh "")
  if(EXISTS "${dir}/.xplasma-id")
    file(READ "${dir}/.xplasma-id" old)
    if(NOT old STREQUAL id)
      set(fresh --fresh)
    endif()
  endif()
  if(fresh OR NOT EXISTS "${dir}/build.ninja")
    message(STATUS "sdk: configuring ${name} for this machine")
    # (Configured anew, it's built and installed anew: the objects Ninja
    # keeps may be current, but the install may not be.)
    file(REMOVE "${dir}/.xplasma-done")
    execute_process(COMMAND "${CMAKE_COMMAND}" ${fresh} -S "${source}" -B "${dir}" -G Ninja
                      -DCMAKE_MAKE_PROGRAM=${SDK_NINJA} -DCMAKE_BUILD_TYPE=Release
                      -DCMAKE_C_COMPILER=${HOST_CC} -DCMAKE_CXX_COMPILER=${HOST_CXX} ${arg_ARGS}
                    OUTPUT_FILE "${log}" ERROR_FILE "${log}" RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "sdk: ${name} didn't configure: see ${log}")
    endif()
    file(WRITE "${dir}/.xplasma-id" "${id}")
  endif()
  set(targets "")
  if(arg_TARGETS)
    set(targets --target ${arg_TARGETS})
  endif()
  # (Up to date and installed: nothing to do, not even reinstalling.)
  execute_process(COMMAND "${CMAKE_COMMAND}" --build "${dir}" ${targets} -- -n
                  OUTPUT_VARIABLE plan ERROR_QUIET)
  if(plan MATCHES "no work to do" AND EXISTS "${dir}/.xplasma-done")
    set(SDK_HOST_BUILT FALSE PARENT_SCOPE)
    return()
  endif()
  set(SDK_HOST_BUILT TRUE PARENT_SCOPE)
  file(REMOVE "${dir}/.xplasma-done")
  execute_process(COMMAND "${CMAKE_COMMAND}" --build "${dir}" ${targets} --parallel ${JOBS}
                  RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sdk: ${name} didn't build")
  endif()
  if(arg_INSTALL)
    execute_process(COMMAND "${CMAKE_COMMAND}" --install "${dir}"
                    OUTPUT_QUIET RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "sdk: ${name} didn't install")
    endif()
  endif()
  file(TOUCH "${dir}/.xplasma-done")
endfunction()

# The host's base system: all a host tool may link besides what the SDK built
# itself. Anything else (a library some package installed) would make the
# tools, and so the build, depend on what else the machine has.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "FreeBSD")
  set(SDK_HOST_BASE_LIBS libc.so.7 libm.so.5 libthr.so.3 libc++.so.1 libcxxrt.so.1
      libgcc_s.so.1 libexecinfo.so.1 librt.so.1 libutil.so.9 libelf.so.2 libz.so.6)
else()
  set(SDK_HOST_BASE_LIBS libc.so.6 libm.so.6 libstdc++.so.6 libgcc_s.so.1
      ld-linux-x86-64.so.2 libpthread.so.0 libdl.so.2 librt.so.1)
endif()

# sdk_check_host_links(DIR...): fail unless every program and shared library
# under the DIRs links only the base system and libraries found in the DIRs.
function(sdk_check_host_links)
  set(own "")
  set(objects "")
  foreach(dir IN LISTS ARGN)
    file(GLOB_RECURSE found LIST_DIRECTORIES false "${dir}/*")
    foreach(f IN LISTS found)
      if(IS_SYMLINK "${f}" OR f MATCHES "\\.(a|o|h|cmake|pc|prl|pri|json|qml|qmltypes|txt|py)$")
        continue()
      endif()
      file(READ "${f}" magic LIMIT 4 HEX)
      if(magic STREQUAL "7f454c46")   # ELF
        list(APPEND objects "${f}")
        get_filename_component(n "${f}" NAME)
        list(APPEND own "${n}")
      endif()
    endforeach()
    file(GLOB_RECURSE links LIST_DIRECTORIES false "${dir}/*.so*")
    foreach(l IN LISTS links)
      get_filename_component(n "${l}" NAME)
      list(APPEND own "${n}")
    endforeach()
  endforeach()
  set(bad "")
  foreach(f IN LISTS objects)
    execute_process(COMMAND "${OBJDUMP}" -p "${f}" OUTPUT_VARIABLE dump ERROR_QUIET)
    string(REGEX MATCHALL "NEEDED +[^\n]+" needed "${dump}")
    foreach(entry IN LISTS needed)
      string(REGEX REPLACE "NEEDED +" "" lib "${entry}")
      string(STRIP "${lib}" lib)
      if(NOT lib IN_LIST SDK_HOST_BASE_LIBS AND NOT lib IN_LIST own)
        string(APPEND bad "\n  ${f}: ${lib}")
      endif()
    endforeach()
  endforeach()
  if(bad)
    message(FATAL_ERROR "sdk: host tools link libraries outside the base system:${bad}\n"
                        "(switch the feature that wants them off)")
  endif()
endfunction()

# Qt's optional dependencies on system libraries and devices, all off for the
# host: its tools need none of them, and each one found would tie the build
# to the machine's installed packages. So are the modules no build tool uses:
# what the builds run needs Core, Gui (for qsb) and D-Bus. (sdk_qt_host's KEEP
# gives one Qt back what a host build against it needs.)
set(SDK_QT_HOST_OFF dbus_linked icu glib opengl vulkan xcb xlib xkbcommon wayland
    evdev mtdev libinput tslib kms gbm egl eglfs linuxfb vnc libudev fontconfig
    accessibility_atspi_bridge gtk3 libproxy openssl gssapi zstd brotli sql printsupport
    system_zlib system_pcre2 system_doubleconversion system_harfbuzz system_freetype
    system_libb2 system_png system_jpeg
    widgets network testlib concurrent)
# qtdeclarative for the host is its QML compiler and tools (qmlcachegen,
# qmltyperegistrar, qmlaotstats): qml_animation off leaves out QtQuick and all
# that's built on it (Controls, Dialogs, Shapes, ...), most of the module.
set(SDK_QT_HOST_QML_OFF qml_animation qml_network qml_debug qml_preview qml_profiler
    qml_worker_script qml_xmllistmodel qml_labs)

# sdk_qt_host(VERSION OUT_VAR MODULE_ARCHIVE... [KEEP FEATURE...]
#             [WAYLAND_SCANNER PATH]): Qt VERSION for the host, from the given
# qt*-everywhere-src archives (qtbase first), installed into host/qt-VERSION;
# OUT_VAR gets that prefix, for QT_HOST_PATH. KEEP: features of
# SDK_QT_HOST_OFF this Qt keeps after all. WAYLAND_SCANNER: the SDK's own
# wayland-scanner, for qtbase's qtwaylandscanner -- built only when it finds
# one, so otherwise a host's own decides (a desktop has one, a server not,
# and a build without it falls back to the sysroot's, which can't run). (Emptied and
# installed into afresh when what Qt is built with changes: an install only
# adds, and a later module would find what an earlier Qt left there.)
function(sdk_qt_host version out)
  cmake_parse_arguments(PARSE_ARGV 2 arg "" "WAYLAND_SCANNER" "KEEP")
  set(archives ${arg_UNPARSED_ARGUMENTS})
  set(off ${SDK_QT_HOST_OFF})
  if(arg_KEEP)
    list(REMOVE_ITEM off ${arg_KEEP})
  endif()
  # (No OpenGL as Qt's own configure -no-opengl says it: with FEATURE_opengl
  # off but INPUT_opengl unset, qtbase still demands a working OpenGL, and a
  # machine without its headers -- a server -- fails to configure.)
  set(inputs -DINPUT_opengl=no)
  if(arg_WAYLAND_SCANNER)
    list(APPEND inputs -DWaylandScanner_EXECUTABLE=${arg_WAYLAND_SCANNER})
  else()
    list(APPEND inputs -DFEATURE_qtwaylandscanner=OFF)
  endif()
  set(prefix "${SDK}/host/qt-${version}")
  string(SHA256 qt_id "${HOST_CC};${HOST_CXX};${archives};${off};${inputs};${SDK_QT_HOST_QML_OFF}")
  set(old_id "")
  if(EXISTS "${prefix}.xplasma-id")
    file(READ "${prefix}.xplasma-id" old_id)
  endif()
  if(NOT old_id STREQUAL qt_id)
    # (Every module installed again, built anew or not.)
    file(REMOVE_RECURSE "${prefix}")
    file(GLOB done "${SDK}/host/build/qt-${version}-*/.xplasma-done")
    if(done)
      file(REMOVE ${done})
    endif()
  endif()
  # (XPLASMA_QT_ID: every module configured afresh with the prefix, its cache
  # holding paths into what was there.)
  set(common -DCMAKE_INSTALL_PREFIX=${prefix} -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF
      -DXPLASMA_QT_ID=${qt_id})
  set(built FALSE)
  if(NOT EXISTS "${prefix}/.xplasma-links-ok")
    set(built TRUE)
  endif()
  foreach(archive IN LISTS archives)
    sdk_unpack("${archive}" source)
    get_filename_component(module "${source}" NAME)
    string(REGEX REPLACE "-everywhere-src-.*" "" module "${module}")
    set(args ${common})
    if(module STREQUAL "qtbase")
      list(APPEND args -DQT_BUILD_BENCHMARKS=OFF ${inputs})
      foreach(feature IN LISTS off)
        list(APPEND args -DFEATURE_${feature}=OFF)
      endforeach()
      # (Qt detects FreeBSD's inotify shim, but its FreeBSD file watcher is
      # kqueue's: the two clash.)
      if(CMAKE_HOST_SYSTEM_NAME STREQUAL "FreeBSD")
        list(APPEND args -DFEATURE_inotify=OFF)
      endif()
    else()
      list(APPEND args -DCMAKE_PREFIX_PATH=${prefix})
      if(module STREQUAL "qtdeclarative")
        foreach(feature IN LISTS SDK_QT_HOST_QML_OFF)
          list(APPEND args -DFEATURE_${feature}=OFF)
        endforeach()
      endif()
    endif()
    # (From scratch on a 4-core i7-10610U laptop left to itself, scaled from
    # the untrimmed builds' times by build steps: docs/build-times.md.)
    set(minutes "")
    if(module STREQUAL "qtbase")
      set(minutes 12)
    elseif(module STREQUAL "qtdeclarative")
      set(minutes 4)
    endif()
    if(minutes AND NOT EXISTS "${SDK}/host/build/qt-${version}-${module}/build.ninja")
      message(STATUS "sdk: building Qt ${version}'s ${module} for this machine: once only, "
                     "about ${minutes} minutes on a 4-core laptop left to itself")
    endif()
    sdk_host_build("qt-${version}-${module}" "${source}" INSTALL ARGS ${args})
    if(SDK_HOST_BUILT)
      set(built TRUE)
    endif()
  endforeach()
  if(built)
    file(REMOVE "${prefix}/.xplasma-links-ok")
    sdk_check_host_links("${prefix}")
    file(TOUCH "${prefix}/.xplasma-links-ok")
  endif()
  file(WRITE "${prefix}.xplasma-id" "${qt_id}")
  set(${out} "${prefix}" PARENT_SCOPE)
endfunction()
