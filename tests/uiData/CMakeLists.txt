# UI library data and list widgets tests. Standalone:
#   cmake -S tests/uiData -B build/uiData -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/uiData && ctest --test-dir build/uiData --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/uiData) and add_subdirectory(uiData) to tests/CMakeLists.txt.
#
#   ui_data_unit_test         the notification server and UIData with hand-derived values
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_ui_data_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_UID_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_ui)
    add_subdirectory(${SWG_UID_ROOT}/src/client/ui ${CMAKE_BINARY_DIR}/src_client_ui)
endif()
if(NOT TARGET swg_client_ui_data)
    add_subdirectory(${SWG_UID_ROOT}/src/client/uiData ${CMAKE_BINARY_DIR}/src_client_ui_data)
endif()
if(NOT TARGET swg_shared_file)
    add_subdirectory(${SWG_UID_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared EXCLUDE_FROM_ALL)
endif()

enable_testing()

add_executable(ui_data_unit_test ui_data_unit_test.cpp)
target_link_libraries(ui_data_unit_test PRIVATE swg_client_ui_data swg_client_ui)
target_include_directories(ui_data_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_UID_ROOT}/tests/foundation)
add_test(NAME ui_data_unit_test COMMAND ui_data_unit_test)
set_tests_properties(ui_data_unit_test PROPERTIES TIMEOUT 120)

foreach(t ui_data_unit_test)
    if(MSVC AND TARGET ${t})
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
