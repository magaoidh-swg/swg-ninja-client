# swg_shared_ground_load_work: the [ClientImprovements] fastGroundLoad switch of the shared libraries and the worker threads its
# improvements share (GroundLoadWork.h).  sharedCollision (CollisionBuckets::build) and the client's FastGroundLoad (src/client/game/fastGroundLoad) link it.
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
# Top-level integration: add_subdirectory(src/shared/groundLoadWork) before src/shared/collision.
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_ground_load_work STATIC GroundLoadWork.cpp)
target_include_directories(swg_shared_ground_load_work PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_shared_ground_load_work PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_ground_load_work PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
