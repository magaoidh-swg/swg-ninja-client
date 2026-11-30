# sharedGamePackaging tests: OutOfBand/ProsePackage/AuctionToken/Location/Waypoint, TextManager,
# PlanetMapManager, GameScheduler, QuestManager, SUI data, SharedObjectAttributes.
# Standalone:  cmake -S tests/sharedGamePackaging -B build/pkg -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/pkg && ctest --test-dir build/pkg
# As part of the top-level build: add_subdirectory(src/shared/game/packaging), add_subdirectory(tests/sharedGamePackaging).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_packaging_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_PT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_PT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_PT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_PT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_game_data)
    add_subdirectory(${SWG_PT_ROOT}/src/shared/game/data ${CMAKE_BINARY_DIR}/src_shared_game_data)
endif()
if(NOT TARGET swg_shared_game_packaging)
    add_subdirectory(${SWG_PT_ROOT}/src/shared/game/packaging ${CMAKE_BINARY_DIR}/src_shared_game_packaging)
endif()

set(PKG_LIBS swg_shared_game_packaging swg_shared_game_data swg_shared_skill_system swg_shared_utility swg_shared_foundation_core swg_shared_config swg_shared_file swg_shared_debug)

enable_testing()

# ---------------------------------------------------------------------------------------------------------------------
# packaging_unit_test: behaviour, error path and synthetic table tests.
add_executable(packaging_unit_test packaging_unit_test.cpp)
target_link_libraries(packaging_unit_test PRIVATE ${PKG_LIBS})
target_include_directories(packaging_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_PT_ROOT}/tests/datatable)
target_compile_features(packaging_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(packaging_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /wd4505)
endif()
add_test(NAME packaging_unit_test COMMAND packaging_unit_test)
set_tests_properties(packaging_unit_test PROPERTIES TIMEOUT 600)
