# SPDX-License-Identifier: GPL-3.0-or-later
# XPlasma: the msstyles core, renderer, Qt style plugin and tools.
#
# One source tree, built once per Qt major on the host (or via a toolchain):
#   cmake -S . -B build/native-qt6 -G Ninja -DQT_MAJOR=6
#   cmake -S . -B build/native-qt5 -G Ninja -DQT_MAJOR=5
#
# Only public Qt API is allowed (no *Private targets, no _p.h headers). That is
# what lets a plugin built against the oldest supported Qt of a major load into
# every newer one -- see PLAN.md, D1.
cmake_minimum_required(VERSION 3.16)
project(xplasma LANGUAGES CXX)

set(QT_MAJOR 6 CACHE STRING "Qt major version to build against (5 or 6)")
set_property(CACHE QT_MAJOR PROPERTY STRINGS 5 6)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# Hidden by default: the plugin is loaded into every Qt process on the desktop
# and must never interpose on (or be interposed by) another library's symbols.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Qt 5's target package points its tools at the target's (Linux) programs,
# and checks they exist. Define them first so it binds host ones instead:
# moc, the one the style uses, is the SDK's (cmake/qt5-moc); the others are
# stand-ins that say so if anything runs them. (Qt 6 finds its host tools
# through QT_HOST_PATH.)
if(QT_MAJOR EQUAL 5 AND CMAKE_CROSSCOMPILING)
  if(NOT IS_ABSOLUTE "${XPLASMA_QT5_MOC}" OR NOT EXISTS "${XPLASMA_QT5_MOC}")
    message(FATAL_ERROR "Set XPLASMA_QT5_MOC to the SDK's host Qt 5 moc")
  endif()
  execute_process(COMMAND "${XPLASMA_QT5_MOC}" -v
    OUTPUT_VARIABLE _qt5_moc_out ERROR_VARIABLE _qt5_moc_err RESULT_VARIABLE _qt5_moc_result)
  if(NOT _qt5_moc_result EQUAL 0 OR NOT "${_qt5_moc_out}${_qt5_moc_err}" MATCHES "5\\.15\\.[0-9]+")
    message(FATAL_ERROR "${XPLASMA_QT5_MOC} isn't a Qt 5.15 moc")
  endif()
  add_executable(Qt5::moc IMPORTED GLOBAL)
  set_target_properties(Qt5::moc PROPERTIES IMPORTED_LOCATION "${XPLASMA_QT5_MOC}")
  # (QtDBus's two are named by its config, though the style -- a signal
  # connected by name -- needs neither.)
  foreach(tool qmake rcc uic qdbuscpp2xml qdbusxml2cpp)
    set(_stub "${CMAKE_BINARY_DIR}/qt5-host-stubs/${tool}")
    file(WRITE "${_stub}" "#!/bin/sh\necho \"Qt 5 ${tool} isn't part of XPlasma's SDK\" >&2\nexit 1\n")
    file(CHMOD "${_stub}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE)
    add_executable(Qt5::${tool} IMPORTED GLOBAL)
    set_target_properties(Qt5::${tool} PROPERTIES IMPORTED_LOCATION "${_stub}")
  endforeach()
endif()

find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Core Gui Widgets DBus)
set(QT Qt${QT_MAJOR})

# Linux release builds need libstdc++ ahead of Qt to avoid binding sized
# operator delete to the Qt Company's versioned symbol (see check-abi.sh).
# FreeBSD's Clang toolchain uses libc++ and has no libstdc++ to link here.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(XPLASMA_STDCXX_LINK stdc++)
endif()

# The app (Qt 6 only) and the archive libraries it links: third-party code
# first, before the project's own warning flags.
if(QT_MAJOR EQUAL 6)
  add_subdirectory(src/third_party)
endif()

add_compile_options(-Wall -Wextra)
add_compile_definitions(QT_NO_KEYWORDS QT_USE_QSTRINGBUILDER)

# --- the core: .msstyles in, typed theme data out (QtCore + QtGui only) --------
add_library(xplasma-core STATIC
  src/core/pe.cpp
  src/core/dib.cpp
  src/core/ini.cpp
  src/core/theme.cpp
  src/core/schema.cpp
  src/core/render.cpp
  src/core/tint.cpp
  src/core/adjust.cpp
  src/core/themefile.cpp
  src/core/classic.cpp
  src/core/icons.cpp
  src/core/cursors.cpp
  src/core/config.cpp
  src/core/window.cpp
)
target_include_directories(xplasma-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(xplasma-core PUBLIC ${QT}::Gui)
set_target_properties(xplasma-core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- the style plugin ---------------------------------------------------------
add_library(xplasma MODULE
  src/style/plugin.cpp
  src/style/xplasmastyle.cpp
)
# libstdc++ first. Link order decides which library a symbol is bound to, and
# the Qt Company's official Qt 5.15 binaries export sized operator delete
# (_ZdlPvm@Qt_5): linked after Qt, the plugin binds it there and then fails
# to resolve it on every distribution's Qt 5, which doesn't. check-abi.sh
# guards against this whole class.
target_link_libraries(xplasma PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-core ${QT}::Widgets ${QT}::DBus)
set_target_properties(xplasma PROPERTIES PREFIX "lib" OUTPUT_NAME xplasma)
# Installs where the app looks for the prebuilt plugin (paths::shippedStylePlugin):
#   <prefix>/lib/xplasma/qt<N>/styles/libxplasma.so
install(TARGETS xplasma LIBRARY DESTINATION lib/xplasma/qt${QT_MAJOR}/styles)

# --- tools --------------------------------------------------------------------
add_executable(xplasma-probe src/tools/probe.cpp)
target_link_libraries(xplasma-probe PRIVATE ${QT}::Widgets)

add_executable(xplasma-gallery src/tools/gallery.cpp)
target_link_libraries(xplasma-gallery PRIVATE ${QT}::Widgets)

add_executable(xplasma-render src/tools/render.cpp)
target_link_libraries(xplasma-render PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-core)

add_executable(xplasma-dump src/tools/dump.cpp)
target_link_libraries(xplasma-dump PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-core)

# --- the app: CLI, editor and the library under them (Qt 6) ------------------------
if(QT_MAJOR EQUAL 6)
  add_subdirectory(src/app)
endif()
# The window decoration, where KWin's decoration API is there to build on.
if(QT_MAJOR EQUAL 6 AND NOT XPLASMA_HOST_TOOL)
  find_package(KDecoration3 CONFIG QUIET)
  find_package(KF6CoreAddons CONFIG QUIET)
  if(KDecoration3_FOUND AND KF6CoreAddons_FOUND)
    add_subdirectory(src/decoration)
  endif()
endif()

# --- tests ------------------------------------------------------------------------
add_executable(test-core tests/core/test_core.cpp)
target_link_libraries(test-core PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-core)
# (Not in the cross-build's host tool: its Qt has no QtTest.)
if(QT_MAJOR EQUAL 6 AND NOT XPLASMA_HOST_TOOL)
  add_subdirectory(tests/app)
endif()

# --- fuzzing (fuzz.sh; clang only) --------------------------------------------
option(XPLASMA_FUZZ "Build the libFuzzer targets (needs clang)" OFF)
if(XPLASMA_FUZZ)
  foreach(target theme dib ini scheme icon)
    string(TOUPPER ${target} TARGET_UPPER)
    add_executable(fuzz-${target} tests/core/fuzz.cpp)
    target_compile_definitions(fuzz-${target} PRIVATE FUZZ_TARGET_${TARGET_UPPER}=1)
    target_link_libraries(fuzz-${target} PRIVATE xplasma-core)
    target_link_options(fuzz-${target} PRIVATE -fsanitize=fuzzer,address,undefined)
  endforeach()
endif()
