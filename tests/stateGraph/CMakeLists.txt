# Animation state graph tests (.ash / .lat loaders). Standalone:
#   cmake -S tests/stateGraph -B build/stategraph -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/stategraph && ctest --test-dir build/stategraph --output-on-failure
# As part of the top-level build: add_subdirectory(src/client/skeletalAnimation/stateGraph) and add_subdirectory(tests/stateGraph).
#
# Tests
#   stategraph_unit_test    synthetic .ash (versions 0000 / 0001 / 0002) and .lat files (built in memory from specifications) through the real loaders: tree, groups, actions,
#                           links, logical animation tables, name ids, state paths, list caching / reference counting, the editing interface and every error path
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_state_graph_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SG_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SG_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SG_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_SG_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_client_skeletal_animation)
    add_subdirectory(${SWG_SG_ROOT}/src/client/skeletalAnimation ${CMAKE_BINARY_DIR}/src_client_skeletalAnimation)
endif()
if(NOT TARGET swg_client_animation_state_graph)
    add_subdirectory(${SWG_SG_ROOT}/src/client/skeletalAnimation/stateGraph ${CMAKE_BINARY_DIR}/src_client_stateGraph)
endif()

enable_testing()

add_executable(stategraph_unit_test stategraph_unit_test.cpp)
target_link_libraries(stategraph_unit_test PRIVATE swg_client_animation_state_graph)
target_include_directories(stategraph_unit_test PRIVATE ${SWG_SG_ROOT}/tests/skeletalAnimation)
if(MSVC)
    target_compile_options(stategraph_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME stategraph_unit_test COMMAND stategraph_unit_test)
