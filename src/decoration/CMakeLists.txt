# SPDX-License-Identifier: GPL-3.0-or-later
# XPlasma's window decoration: a KDecoration3 plugin, KWin's
# org.kde.kdecoration3 plugin folder.
add_library(xplasma-decoration MODULE decoration.cpp button.cpp look.cpp)
target_include_directories(xplasma-decoration PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(xplasma-decoration PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-core KDecoration3::KDecoration KF6::CoreAddons Qt6::DBus)
# (KDecoration3's headers are C++20.)
set_target_properties(xplasma-decoration PROPERTIES PREFIX "" OUTPUT_NAME fyi.hotsocket.xplasma.decoration CXX_STANDARD 20)
install(TARGETS xplasma-decoration LIBRARY DESTINATION lib/xplasma/qt6/org.kde.kdecoration3)
