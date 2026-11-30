# clientGame residual tests.  Standalone
#   cmake -S tests/clientGameResidual -B build/clientGameResidual -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#
# residual_unit_test : known-answer behaviour of Species, InputActivityManager, ClientHeadTracking (a fake NPClient.dll), SunTrackingObject and
#                      GameAnimationMessageCallback (mock host).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_residual_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    get_filename_component(SWG_RES_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    add_subdirectory(${SWG_RES_ROOT}/src/client/game/residual ${CMAKE_BINARY_DIR}/src_client_game_residual)
else()
    get_filename_component(SWG_RES_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()

enable_testing()

add_executable(residual_unit_test residual_unit_test.cpp unit_species_input.cpp unit_head_sun.cpp unit_anim.cpp unit_misc.cpp)
target_link_libraries(residual_unit_test PRIVATE swg_client_game_residual)
target_include_directories(residual_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(residual_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME residual_unit_test COMMAND residual_unit_test)
set_tests_properties(residual_unit_test PROPERTIES TIMEOUT 120)
