# 3.28 is what Ubuntu 24.04 ships.
cmake_minimum_required(VERSION 3.24)
project(progcalc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 6.4 is Ubuntu 24.04's Qt, the oldest progcalc supports.
find_package(Qt6 6.4 REQUIRED COMPONENTS DBus Gui Qml Quick QuickControls2 Test)
qt_standard_project_setup()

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
target_include_directories(progcalc_ui PUBLIC app)
target_link_libraries(progcalc_ui PUBLIC Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 progcalc_engine)

qt_add_executable(progcalc app/main.cpp)
target_link_libraries(progcalc PRIVATE progcalc_ui progcalc_uiplugin)

install(TARGETS progcalc RUNTIME DESTINATION bin)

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
