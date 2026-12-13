# 3.22 is what Ubuntu 22.04 ships.
cmake_minimum_required(VERSION 3.22)
project(progcalc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 6.2 is Ubuntu 22.04's Qt, the oldest progcalc supports.
find_package(Qt6 6.2 REQUIRED COMPONENTS DBus Gui Qml Quick QuickControls2 Test)
# What qt_standard_project_setup() does, which needs Qt 6.3.
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)

add_compile_options(-Wall -Wextra -Wpedantic)

# The calculator engine: plain C++17, no Qt.
add_library(progcalc_engine STATIC
    engine/evaluator.cpp
    engine/format.cpp
    engine/ieee754.cpp
    engine/layout.cpp
    engine/parser.cpp
    engine/tokenizer.cpp
    engine/word.cpp
)
target_include_directories(progcalc_engine PUBLIC engine)

# The window, as a library so the tests load the same QML the app does.
# The app and the tests link it together with its plugin, progcalc_uiplugin.
qt_add_library(progcalc_ui STATIC app/calculator.cpp app/calculator.h app/statefile.cpp app/statefile.h app/theme.cpp app/theme.h)
set(PROGCALC_QML
    app/Main.qml
    app/BitGrid.qml
    app/CompareBar.qml
    app/CopyButton.qml
    app/KeyButton.qml
    app/Operations.qml
    app/HistoryList.qml
    app/VariableList.qml
    app/FieldChips.qml
    app/InputBox.qml
    app/LayoutEditor.qml
    app/TextButton.qml
    app/Pill.qml
    app/SegmentedControl.qml
    app/ShortcutsOverlay.qml
    app/ValueRow.qml
)
# Served from the module root, so the window is qrc:/Progcalc/Main.qml with its components beside it.
foreach(file IN LISTS PROGCALC_QML)
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
qt_add_qml_module(progcalc_ui
    URI Progcalc
    VERSION 1.0
    RESOURCE_PREFIX /
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Progcalc
    QML_FILES ${PROGCALC_QML}
)
# The themes are built in, so every build has them, and installed, as files to start one's own from.
file(GLOB PROGCALC_THEMES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/themes/*.toml)
qt_add_resources(progcalc_ui "themes" PREFIX /themes BASE themes FILES ${PROGCALC_THEMES})
target_include_directories(progcalc_ui PUBLIC app)
target_link_libraries(progcalc_ui PUBLIC Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 progcalc_engine)

qt_add_executable(progcalc app/main.cpp)
target_link_libraries(progcalc PRIVATE progcalc_ui progcalc_uiplugin)

include(GNUInstallDirs)
install(TARGETS progcalc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Beside the desktop's own calculator, not in its place: its own name, entry and icon.
install(FILES packaging/progcalc.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/progcalc.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ${PROGCALC_THEMES} DESTINATION ${CMAKE_INSTALL_DATADIR}/progcalc/themes)

# A .deb for the Ubuntu it is built on, made with cpack -G DEB in that Ubuntu's container
# (bin/package ubuntu or ubuntu22). The libraries it links are found by dpkg-shlibdeps; the QML
# modules it loads at run time aren't, so they are named. Each release needs its own: 24.04's
# libraries have other names than 22.04's.
set(CPACK_PACKAGE_NAME progcalc)
set(CPACK_PACKAGE_VENDOR "progcalc")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Programmer's calculator: hex, binary, bits and bit-field layouts")
# Given by bin/package from git's user, so that no one's address is written into the project.
set(PROGCALC_MAINTAINER "progcalc" CACHE STRING "The .deb's maintainer, as Name <email>")
set(CPACK_PACKAGE_CONTACT "${PROGCALC_MAINTAINER}")
# The release it is for, after the version: 0.1.0~ubuntu22.04.
set(PROGCALC_DEB_RELEASE "" CACHE STRING "The Ubuntu release the .deb is for, as ubuntu22.04")
if(PROGCALC_DEB_RELEASE)
    set(CPACK_DEBIAN_PACKAGE_VERSION "${PROJECT_VERSION}~${PROGCALC_DEB_RELEASE}")
endif()
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION utils)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-templates, \
qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-qtqml-workerscript, qt6-wayland")
# 22.04 keeps the X11 platform plugin in a package of its own; 24.04 has it with libqt6gui6.
if(PROGCALC_DEB_RELEASE STREQUAL "ubuntu22.04")
    string(APPEND CPACK_DEBIAN_PACKAGE_DEPENDS ", qt6-qpa-plugins")
endif()
include(CPack)

enable_testing()

qt_add_executable(engine_tests tests/engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE progcalc_engine Qt6::Test)
target_compile_definitions(engine_tests PRIVATE
    REFERENCE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/integer.tsv"
    CONVERSION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/conversion.tsv"
    REAL_REFERENCE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/real.tsv"
)
add_test(NAME engine_tests COMMAND engine_tests)

qt_add_executable(app_tests tests/app_tests.cpp)
target_link_libraries(app_tests PRIVATE progcalc_ui progcalc_uiplugin Qt6::Test)
add_test(NAME app_tests COMMAND app_tests)
