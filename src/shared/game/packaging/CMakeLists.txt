# swg_shared_game_packaging -- sharedGame data helpers: OutOfBand/OutOfBandPackager, ProsePackage, AuctionToken, Location, WaypointData/Waypoint,
# TextManager (+TextIterator), PlanetMapManager, GameScheduler (+Scheduler), QuestManager (+Quest/QuestTask), SUI page/command data,
# SharedObjectAttributes constants.
# Top-level integration (after src/shared/game/data):  add_subdirectory(src/shared/game/packaging)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_packaging CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_GP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_GP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_shared_archive)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_object_template)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_objectTemplate)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()

add_library(swg_shared_game_packaging STATIC
    GameScheduler.cpp
    Location.cpp
    OutOfBandBase.cpp
    OutOfBandPackager.cpp
    PlanetMapManager.cpp
    ProsePackage.cpp
    Quest.cpp
    QuestManager.cpp
    QuestTask.cpp
    Scheduler.cpp
    SharedObjectAttributes.cpp
    SuiCommand.cpp
    SuiPageData.cpp
    TextIterator.cpp
    TextManager.cpp
    Waypoint.cpp
    WaypointData.cpp)
target_include_directories(swg_shared_game_packaging PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_packaging PUBLIC
    swg_shared_unicode_archive swg_shared_localization swg_shared_archive swg_shared_utility swg_shared_object_template
    swg_shared_message_dispatch swg_shared_math swg_shared_foundation_core swg_shared_foundation swg_shared_file)
target_compile_features(swg_shared_game_packaging PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_packaging PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
