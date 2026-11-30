# swg_shared_container -- SlotId/SlotIdManager, SlotDescriptor(List), ArrangementDescriptor(List), SetupSharedObject slot part.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_container CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()
get_filename_component(SWG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_customization)
    add_subdirectory(${SWG_ROOT}/src/shared/customization ${CMAKE_BINARY_DIR}/src_shared_customization)
endif()
add_library(swg_shared_container STATIC
    SlotId.cpp
    SlotIdManager.cpp
    SlotDescriptor.cpp
    SlotDescriptorList.cpp
    ArrangementDescriptor.cpp
    ArrangementDescriptorList.cpp
    SetupSharedObject.cpp)
target_include_directories(swg_shared_container PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_container PUBLIC swg_shared_utility swg_shared_customization)
if(MSVC)
    target_compile_options(swg_shared_container PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
