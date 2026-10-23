# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 REQUIRED COMPONENTS Test Network)

add_executable(test-app test_app.cpp)
target_link_libraries(test-app PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app xplasma::archive Qt6::Test Qt6::Network)
add_test(NAME test-app COMMAND test-app)

# The Start menu's QML, drawn offscreen from generated look data.
find_package(Qt6 COMPONENTS Quick)
if(Qt6Quick_FOUND)
  add_executable(test-startmenu test_startmenu.cpp)
  target_link_libraries(test-startmenu PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Quick Qt6::Widgets Qt6::Test)
  add_test(NAME test-startmenu COMMAND test-startmenu)
endif()

add_executable(test-soundstab test_soundstab.cpp ${PROJECT_SOURCE_DIR}/src/app/editor/soundstab.cpp)
target_link_libraries(test-soundstab PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets Qt6::Test)
add_test(NAME test-soundstab COMMAND test-soundstab)
set_tests_properties(test-soundstab PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(test-powerprompt test_powerprompt.cpp
  ${PROJECT_SOURCE_DIR}/src/app/editor/powerprompt.cpp
  ${PROJECT_SOURCE_DIR}/src/app/editor/powerdesktop.cpp)
target_link_libraries(test-powerprompt PRIVATE ${XPLASMA_STDCXX_LINK} xplasma-app Qt6::Widgets Qt6::Test)
add_dependencies(test-powerprompt xplasma-power)
add_test(NAME test-powerprompt COMMAND test-powerprompt)
set_tests_properties(test-powerprompt PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
find_package(X11 QUIET)
if(TARGET X11::Xtst)
  target_compile_definitions(test-powerprompt PRIVATE XPLASMA_TEST_X11)
  target_link_libraries(test-powerprompt PRIVATE X11::X11 X11::Xtst)
endif()

xplasma_power_wayland(test-powerprompt)

# The style plugin as applications load it (the build's own libxplasma.so).
add_executable(test-style test_style.cpp)
target_link_libraries(test-style PRIVATE ${XPLASMA_STDCXX_LINK} Qt6::Widgets Qt6::Test)
add_dependencies(test-style xplasma)
add_test(NAME test-style COMMAND test-style)
set_tests_properties(test-style PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
