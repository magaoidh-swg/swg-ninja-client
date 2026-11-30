# swg_shared_utility -- DataTable/DataTableManager (sharedUtility, DataTableManager part of SetupSharedUtility).
# Top-level integration: add_subdirectory(src/shared/utility) after add_subdirectory(src/shared).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_utility CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SU_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SU_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SU_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()

add_library(swg_shared_utility STATIC
    UtilityDiag.cpp
    IffSource.cpp
    DataTableCell.cpp
    DataTableColumnType.cpp
    DataTable.cpp
    DataTableManager.cpp
    PooledString.cpp
    LocationManager.cpp
    SetupSharedUtility.cpp)
target_include_directories(swg_shared_utility PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_utility PUBLIC swg_shared_foundation_core swg_shared_file swg_shared_foundation swg_shared_debug)
target_compile_features(swg_shared_utility PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_utility PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
