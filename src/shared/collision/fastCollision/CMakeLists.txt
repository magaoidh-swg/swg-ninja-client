# swg_shared_fast_collision: the switch of [ClientImprovements] fastCollision (FastCollision.h) that the mesh collision code of
# clientGraphics tests, its verification / measurement / recording support, and the conservative triangle tree the fast path asks (TriangleCandidateTree.h).
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
# Integrate from the top level after src/shared/collision and src/shared/clientImprovements:   add_subdirectory(src/shared/collision/fastCollision)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_math swg_shared_client_improvements swg_shared_config swg_shared_debug)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/shared/collision/fastCollision needs ${dep}")
    endif()
endforeach()

add_library(swg_shared_fast_collision STATIC
    FastCollision.cpp
    TriangleCandidateTree.cpp)
target_include_directories(swg_shared_fast_collision PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_fast_collision PUBLIC swg_shared_math swg_shared_config swg_shared_debug PRIVATE swg_shared_client_improvements)
target_compile_features(swg_shared_fast_collision PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_fast_collision PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
