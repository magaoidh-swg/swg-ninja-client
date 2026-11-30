# customizationData tests.  Standalone:
#   cmake -S tests/customizationData -B build/customizationData -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/customizationData && ctest --test-dir build/customizationData --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/customizationData) and add_subdirectory(tests/customizationData).
#
#   customization_data_unit_test  behavioural tests of CustomizationData / variables / property (hand-derived expectations)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_customization_data_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CDT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_customization_data)
    add_subdirectory(${SWG_CDT_ROOT}/src/shared/customizationData ${CMAKE_BINARY_DIR}/src_shared_customizationData)
endif()

enable_testing()

add_executable(customization_data_unit_test customization_data_unit_test.cpp)
target_link_libraries(customization_data_unit_test PRIVATE swg_shared_customization_data)
target_include_directories(customization_data_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CDT_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(customization_data_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME customization_data_unit_test COMMAND customization_data_unit_test)
set_tests_properties(customization_data_unit_test PROPERTIES TIMEOUT 120)
