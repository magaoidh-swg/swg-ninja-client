# UI menus and tabs tests. Standalone:  cmake -S tests/uiMenu -B build/uiMenu -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/uiMenu && ctest --test-dir build/uiMenu --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/uiMenu) and add_subdirectory(tests/uiMenu).
#
#   ui_menu_unit_test        behaviour of the menu / tab classes and their styles with hand-derived values (no install)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_ui_menu_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_UIM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_ui)
    add_subdirectory(${SWG_UIM_ROOT}/src/client/ui ${CMAKE_BINARY_DIR}/src_client_ui)
endif()
if(NOT TARGET swg_client_ui_data)
    add_subdirectory(${SWG_UIM_ROOT}/src/client/uiData ${CMAKE_BINARY_DIR}/src_client_ui_data)
endif()
if(NOT TARGET swg_client_ui_menu)
    add_subdirectory(${SWG_UIM_ROOT}/src/client/uiMenu ${CMAKE_BINARY_DIR}/src_client_uiMenu)
endif()
if(NOT TARGET swg_shared_file)
    add_subdirectory(${SWG_UIM_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared EXCLUDE_FROM_ALL)   # only the libraries the tests link are built
endif()

enable_testing()

add_executable(ui_menu_unit_test ui_menu_unit_test.cpp)
target_link_libraries(ui_menu_unit_test PRIVATE swg_client_ui_menu)
target_include_directories(ui_menu_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_UIM_ROOT}/tests/foundation)
add_test(NAME ui_menu_unit_test COMMAND ui_menu_unit_test)
set_tests_properties(ui_menu_unit_test PROPERTIES TIMEOUT 120)

foreach(t ui_menu_unit_test)
    if(MSVC AND TARGET ${t})
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
