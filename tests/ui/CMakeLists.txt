# UI library core tests. Standalone:  cmake -S tests/ui -B build/ui -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/ui && ctest --test-dir build/ui --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/ui) and add_subdirectory(tests/ui).
#
#   headless_clipboard_test  UIClipboard with the system clipboard calls replaced by fakes
#   ui_unit_test        behaviour of UIUtils / UILowerString / UIBaseObject / UIWidget / UIPage / UINamespace / UILoader with hand-derived values
#   ui_controls_test    UIMessage / UIButton / UICheckbox / UITextbox / UIText editing / UIComposite / UICursor / the control styles with hand-derived values
#
# RecordingCanvas.h is shared test support: tests of other directories include it.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_ui_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_UI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_ui)
    add_subdirectory(${SWG_UI_ROOT}/src/client/ui ${CMAKE_BINARY_DIR}/src_client_ui)
endif()
if(NOT TARGET swg_shared_file)
    add_subdirectory(${SWG_UI_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared EXCLUDE_FROM_ALL)   # only the libraries the tests link are built
endif()

enable_testing()

add_executable(headless_clipboard_test headless_clipboard_test.cpp)
target_link_libraries(headless_clipboard_test PRIVATE swg_client_ui)
add_test(NAME headless_clipboard_test COMMAND headless_clipboard_test)
set_tests_properties(headless_clipboard_test PROPERTIES TIMEOUT 120)

add_executable(ui_unit_test ui_unit_test.cpp)
target_link_libraries(ui_unit_test PRIVATE swg_client_ui)
target_include_directories(ui_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_UI_ROOT}/tests/foundation)
add_test(NAME ui_unit_test COMMAND ui_unit_test)
set_tests_properties(ui_unit_test PROPERTIES TIMEOUT 120)

add_executable(ui_controls_test ui_controls_test.cpp)
target_link_libraries(ui_controls_test PRIVATE swg_client_ui)
target_include_directories(ui_controls_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_UI_ROOT}/tests/foundation)
add_test(NAME ui_controls_test COMMAND ui_controls_test)
set_tests_properties(ui_controls_test PROPERTIES TIMEOUT 120)

foreach(t ui_unit_test ui_controls_test)
    if(MSVC AND TARGET ${t})
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
