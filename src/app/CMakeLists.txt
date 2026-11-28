# SPDX-License-Identifier: GPL-3.0-or-later
# The app: a library holding everything (theme library, generators, apply,
# setup), and the thin programs over it. Qt 6 only.
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network DBus)

# The project's settings (project.ini, at the top): its version and its
# addresses, into app/project.h.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/project.ini)
file(STRINGS ${PROJECT_SOURCE_DIR}/project.ini project_lines REGEX "^[A-Za-z]+=")
foreach(line IN LISTS project_lines)
  string(REGEX MATCH "^([A-Za-z]+)=(.*)$" _ "${line}")
  set(project_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
endforeach()
set(XPLASMA_VERSION "${project_Version}")
set(XPLASMA_ISSUES_URL "${project_IssuesUrl}")
set(XPLASMA_UPDATES_URL "${project_UpdatesUrl}")
set(XPLASMA_ARCHIVE_URL "${project_ArchiveUrl}")
set(XPLASMA_OLDEST_PLASMA "${project_OldestPlasma}")
if(NOT XPLASMA_VERSION MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR "project.ini's Version must be a whole number (a release's number), not '${XPLASMA_VERSION}'")
endif()
if(NOT XPLASMA_OLDEST_PLASMA MATCHES "^6\\.[0-9]+$")
  message(FATAL_ERROR "project.ini's OldestPlasma must be a Plasma 6 series (6.3), not '${XPLASMA_OLDEST_PLASMA}'")
endif()
configure_file(project.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/app/project.h @ONLY)

add_library(xplasma-app STATIC
  paths.cpp
  state.cpp
  adopt.cpp
  host.cpp
  archive.cpp
  hivedef.cpp
  library.cpp
  themepack.cpp
  look.cpp
  package.cpp
  forksources.cpp
  patches.cpp
  colors.cpp
  panel.cpp
  controls.cpp
  media.cpp
  startbutton.cpp
  gdifont.cpp
  icons.cpp
  startpanel.cpp
  powerdialog.cpp
  startmenu.cpp
  taskbaroptions.cpp
  session.cpp
  xptext.cpp
  inf.cpp
  pointers.cpp
  sounds.cpp
  updates.cpp
  timezones.cpp
  forks.cpp
  flatpak.cpp
  install.cpp
  gtk.cpp
  qttarget.cpp
  overrides.cpp
  apply.cpp
  setup.cpp
  desktop.cpp
)
target_include_directories(xplasma-app PUBLIC ${PROJECT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_definitions(xplasma-app PUBLIC XPLASMA_VERSION="${XPLASMA_VERSION}")
target_link_libraries(xplasma-app
  PUBLIC xplasma-core Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::DBus
  PRIVATE xplasma::archive)

# XP's stock Windows Classic schemes (see hivedef.h), as :/schemes/*.theme.
file(GLOB stock_schemes RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS data/schemes/*.theme)
qt_add_resources(xplasma-app "schemes" PREFIX /schemes BASE data/schemes FILES ${stock_schemes})

# The Start plasmoid's package, as :/start-menu/...
file(GLOB_RECURSE start_menu RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS start-menu/*)
qt_add_resources(xplasma-app "startmenu" PREFIX /start-menu BASE start-menu FILES ${start_menu})
# The KWin script that moves XPlasma's dialogs with their window, as :/kwin-script/...
file(GLOB_RECURSE kwin_script RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS kwin-script/*)
qt_add_resources(xplasma-app "kwinscript" PREFIX /kwin-script BASE kwin-script FILES ${kwin_script})
# The clock plasmoid's package, as :/clock/...
file(GLOB_RECURSE clock_package RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS clock/*)
qt_add_resources(xplasma-app "clock" PREFIX /clock BASE clock FILES ${clock_package})

# KDE QML patched over (overrides/) and plasmashell scripts (scripts/), as
# :/overrides/... and :/scripts/...
file(GLOB override_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS overrides/*)
qt_add_resources(xplasma-app "overrides" PREFIX /overrides BASE overrides FILES ${override_files})
file(GLOB script_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS scripts/*.js)
qt_add_resources(xplasma-app "scripts" PREFIX /scripts BASE scripts FILES ${script_files})

# The forks' build tool (cmake/forks.cmake builds it for this machine): the
# fork catalogue and the patched sources, on Qt Core alone -- so a change
# elsewhere in the app doesn't rebuild it.
add_executable(xplasma-forktool forktool/main.cpp forksources.cpp patches.cpp)
target_include_directories(xplasma-forktool PRIVATE ${PROJECT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(xplasma-forktool PRIVATE ${XPLASMA_STDCXX_LINK} Qt6::Core)
qt_add_resources(xplasma-forktool "forktool-overrides" PREFIX /overrides BASE overrides FILES ${override_files})

# The CLI. (The target name `xplasma` is the style plugin's.)
add_executable(xplasma-cli cli/main.cpp)
target_link_libraries(xplasma-cli PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app)
set_target_properties(xplasma-cli PROPERTIES OUTPUT_NAME xplasma)

# Regenerates data/schemes from the XP ISO (a dev tool; not installed).
add_executable(xplasma-schemes ${PROJECT_SOURCE_DIR}/src/tools/schemes.cpp)
target_link_libraries(xplasma-schemes PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app)

# Inspect XP icon groups or toolbar strips as labelled contact sheets (dev tool).
add_executable(xplasma-icons-sheet ${PROJECT_SOURCE_DIR}/src/tools/icons.cpp)
target_link_libraries(xplasma-icons-sheet PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app)

# The editor: Qt Widgets, in the system's own widget style.
find_package(Qt6 REQUIRED COMPONENTS Widgets)
add_executable(xplasma-edit
  editor/main.cpp
  editor/displayproperties.cpp
  editor/datetime.cpp
  editor/soundstab.cpp
  editor/taskbartab.cpp
  editor/abouttab.cpp
  wizard/art.cpp
  editor/updatenotifier.cpp
  editor/preview.cpp
  editor/advanced.cpp
  editor/extras.cpp
  editor/colourpicker.cpp
  editor/setupdialog.cpp
  editor/jobs.cpp
)
target_link_libraries(xplasma-edit PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets)
# (the About tab's licence and notices, as :/licenses/...)
qt_add_resources(xplasma-edit "licenses" PREFIX /licenses BASE ${PROJECT_SOURCE_DIR}
                 FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/THIRD-PARTY-NOTICES)
add_test(NAME editor-screenshots COMMAND xplasma-edit --screenshots ${CMAKE_BINARY_DIR}/editor-screenshots)
set_tests_properties(editor-screenshots PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The Start menu's Turn Off Computer chooser, on its own: only what it needs,
# so it starts quickly.
add_executable(xplasma-power power/main.cpp editor/powerprompt.cpp editor/powerdesktop.cpp)
target_link_libraries(xplasma-power PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets)

# What XPlasma looks after through the session (XP's text kept to the
# display's scale), started at login.
add_executable(xplasma-service service/main.cpp)
target_link_libraries(xplasma-service PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets)

# The Setup wizard: a program of its own, which carries XPlasma (package.sh
# appends the release tree to it) and isn't installed with it.
add_executable(xplasma-setup wizard/main.cpp wizard/art.cpp)
target_link_libraries(xplasma-setup PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets)
add_test(NAME setup-screenshots COMMAND xplasma-setup --screenshots ${CMAKE_BINARY_DIR}/setup-screenshots)
set_tests_properties(setup-screenshots PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Installed as <prefix>/bin/xplasma{,-edit}, beside lib/xplasma (the style
# plugins) and the launcher; install.sh points the launcher at the real path.
install(TARGETS xplasma-cli xplasma-edit xplasma-power xplasma-service xplasma-setup RUNTIME DESTINATION bin)
install(FILES data/fyi.hotsocket.xplasma.desktop data/fyi.hotsocket.xplasma.datetime.desktop
              data/fyi.hotsocket.xplasma.power.desktop data/fyi.hotsocket.xplasma.service.desktop DESTINATION share/applications)
# (run at login: installed into ~/.config/autostart by Setup and install.sh)
install(FILES data/fyi.hotsocket.xplasma.updates.desktop data/fyi.hotsocket.xplasma.text.desktop DESTINATION share/xplasma/autostart)
install(FILES data/fyi.hotsocket.xplasma.themepack.xml DESTINATION share/mime/packages)
# (the licence and the third-party notices, with the programs)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/THIRD-PARTY-NOTICES DESTINATION share/licenses/xplasma)

# The power chooser's Wayland desktop: always built, its one LayerShellQt
# call in a plugin loaded at run time (layershell/), so XPlasma links no
# Plasma library. Built here for this machine when it has LayerShellQt; the
# Linux release builds one per Plasma series (cmake/forks.cmake). Without
# one, the chooser shows without the desktop effect.
function(xplasma_power_wayland target)
  target_sources(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src/app/editor/powerdesktop_wayland.cpp)
endfunction()
xplasma_power_wayland(xplasma-power)
find_package(LayerShellQt QUIET)
if(TARGET LayerShellQt::Interface AND NOT XPLASMA_HOST_TOOL)
  add_subdirectory(layershell)
  install(TARGETS xplasma-layershell LIBRARY DESTINATION lib/xplasma)
endif()
