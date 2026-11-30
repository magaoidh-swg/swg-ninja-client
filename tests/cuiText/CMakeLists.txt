# CuiStringVariablesManager / CuiStringGrammarManager tests.  Standalone:
#   cmake -S tests/cuiText -B build/cuiText -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#
# cuitext_unit_test : behaviour of the managers (CuiStringVariablesManager, CuiStringGrammarManager, CuiGameColorManager) on synthetic string tables (known answers).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_cuitext_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    get_filename_component(SWG_CUT_TROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    add_subdirectory(${SWG_CUT_TROOT}/src/client/cuiGame/text ${CMAKE_BINARY_DIR}/src_client_cuiGame_text)
else()
    get_filename_component(SWG_CUT_TROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()

# TestHarness.h (the check macros) is in tests/localization/lowimage
set(SWG_LOWIMAGE_SRC "${SWG_CUT_TROOT}/tests/localization/lowimage")

enable_testing()

add_executable(cuitext_unit_test cuitext_unit_test.cpp)
target_link_libraries(cuitext_unit_test PRIVATE swg_client_cui_text)
target_include_directories(cuitext_unit_test PRIVATE ${SWG_LOWIMAGE_SRC})
target_compile_options(cuitext_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME cuitext_unit_test COMMAND cuitext_unit_test)
set_tests_properties(cuitext_unit_test PROPERTIES TIMEOUT 120)
