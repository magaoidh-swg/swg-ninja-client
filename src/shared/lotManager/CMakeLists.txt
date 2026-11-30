# swg_shared_lot_manager -- sharedObject's lot grid: LotManager (no-build sphere tree, structure footprint entries, canPlace / getLotType), StructureFootprint
# (.sfp), and the sharedGame notifications that feed them (NoBuildNotification, LotManagerNotification).
#
# Top-level integration (after src/shared/object, src/shared/collision, src/shared/math, src/shared/utility, src/shared/diagnostics):
#     add_subdirectory(src/shared/lotManager)
# and, to give World its lot manager: LotManagerInstall::install() (LotManagerInstall.h).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_object swg_shared_collision swg_shared_math swg_shared_utility swg_shared_diagnostics swg_shared_file swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/shared/lotManager needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

add_library(swg_shared_lot_manager STATIC
    StructureFootprint.cpp
    LotManager.cpp
    NoBuildNotification.cpp
    LotManagerNotification.cpp)
target_include_directories(swg_shared_lot_manager PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_lot_manager PUBLIC
    swg_shared_object swg_shared_collision swg_shared_math swg_shared_utility swg_shared_diagnostics swg_shared_file swg_shared_foundation_core)
target_compile_features(swg_shared_lot_manager PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_lot_manager PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
