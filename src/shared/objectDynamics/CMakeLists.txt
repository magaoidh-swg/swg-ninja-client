# swg_shared_object_dynamics -- the sharedObject Dynamics family (StateDynamics, RotationDynamics, SimpleDynamics, PulseDynamics, TrackingDynamics,
# SpringDynamics, SeesawDynamics), MovementTable and the sharedGame VehicleHoverDynamics base.
# Integrate from the top level with (after src/shared/object and src/shared/utility):
#     add_subdirectory(src/shared/objectDynamics)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_object_dynamics CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_OD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_OD_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_OD_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()

if(NOT TARGET swg_shared_object_dynamics)
    add_library(swg_shared_object_dynamics STATIC
        StateDynamics.cpp
        RotationDynamics.cpp
        SimpleDynamics.cpp
        PulseDynamics.cpp
        TrackingDynamics.cpp
        SpringDynamics.cpp
        SeesawDynamics.cpp
        MovementTable.cpp
        VehicleHoverDynamics.cpp)
    target_include_directories(swg_shared_object_dynamics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_object_dynamics PUBLIC swg_shared_object swg_shared_utility swg_shared_random swg_shared_math swg_shared_foundation_core)
    target_compile_features(swg_shared_object_dynamics PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_object_dynamics PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
