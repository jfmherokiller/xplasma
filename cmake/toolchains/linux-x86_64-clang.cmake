# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-build from any host with native Clang/LLD and an isolated Linux SDK.
# Supply absolute paths to XPLASMA_LINUX_SYSROOT, XPLASMA_HOST_CC, and
# XPLASMA_HOST_CXX. Target packages (including Qt) live *inside* the sysroot;
# Qt's code generators come from a separate, version-matched QT_HOST_PATH.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

foreach(name XPLASMA_LINUX_SYSROOT XPLASMA_HOST_CC XPLASMA_HOST_CXX)
  if(NOT IS_ABSOLUTE "${${name}}" OR NOT EXISTS "${${name}}")
    message(FATAL_ERROR "${name} must name an existing absolute path")
  endif()
  list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES "${name}")
endforeach()
get_filename_component(_xplasma_sysroot "${XPLASMA_LINUX_SYSROOT}" REALPATH)
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "FreeBSD" AND _xplasma_sysroot MATCHES "^/compat/linux(/|$)")
  message(FATAL_ERROR "The Linuxulator is not a build SDK: supply an isolated Linux sysroot")
endif()
if(DEFINED CMAKE_CROSSCOMPILING_EMULATOR AND NOT "${CMAKE_CROSSCOMPILING_EMULATOR}" STREQUAL "")
  message(FATAL_ERROR "Target programs must never run during the cross-build")
endif()

set(CMAKE_SYSROOT "${_xplasma_sysroot}")
set(CMAKE_C_COMPILER "${XPLASMA_HOST_CC}")
set(CMAKE_CXX_COMPILER "${XPLASMA_HOST_CXX}")
set(CMAKE_C_COMPILER_TARGET x86_64-unknown-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-unknown-linux-gnu)
# The target SDK supplies glibc, GCC's runtime, and libstdc++. The compiler and
# linker are host executables; the target files remain inert throughout build.
set(_xplasma_target_flags "--gcc-toolchain=${_xplasma_sysroot}/usr")
set(CMAKE_C_FLAGS_INIT "${_xplasma_target_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_xplasma_target_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_FIND_ROOT_PATH "${_xplasma_sysroot}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# CMake compile checks may *link* target executables, but must not run them.
# Do not force STATIC_LIBRARY: it makes check_library_exists report false positives.
set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
