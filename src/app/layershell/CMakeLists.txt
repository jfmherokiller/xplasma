# SPDX-License-Identifier: GPL-3.0-or-later
# xplasma-layershell.so (layershell.cpp): built by the app's build when the
# host has LayerShellQt, and on its own per Plasma series by cmake/forks.cmake
# against that series' SDK -- hence a project of its own.
cmake_minimum_required(VERSION 3.24)
project(xplasma-layershell LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Gui)
find_package(LayerShellQt REQUIRED)
add_library(xplasma-layershell MODULE layershell.cpp)
set_target_properties(xplasma-layershell PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden)
target_link_libraries(xplasma-layershell PRIVATE Qt6::Gui LayerShellQt::Interface)
