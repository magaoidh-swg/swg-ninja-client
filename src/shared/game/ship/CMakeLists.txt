# swg_shared_game_ship -- sharedGame space data: ShipChassis(+Writable), ShipChassisSlot(+Type), ShipComponentDescriptor(+Writable),
# ShipComponentType, ShipComponentData (base), ShipSlotIdManager.
# Top-level integration (after src/shared/unicode, localization, objectTemplate, container, messageDispatch, utility):
#     add_subdirectory(src/shared/game/ship)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_ship CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SHIP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared/terrain (pulled in by src/shared) links it
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_shared_object_template)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_objectTemplate)
endif()
if(NOT TARGET swg_shared_container)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/container ${CMAKE_BINARY_DIR}/src_shared_container)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_SHIP_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()

if(NOT TARGET swg_shared_game_ship)
    add_library(swg_shared_game_ship STATIC
        ShipChassis.cpp
        ShipChassisSlot.cpp
        ShipChassisSlotType.cpp
        ShipChassisWritable.cpp
        ShipComponentData.cpp
        ShipComponentDescriptor.cpp
        ShipComponentDescriptorWritable.cpp
        ShipComponentType.cpp
        ShipDataHooks.cpp
        ShipSlotIdManager.cpp)
    target_include_directories(swg_shared_game_ship PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_game_ship PUBLIC swg_shared_container swg_shared_object_template swg_shared_localization swg_shared_message_dispatch
                          swg_shared_utility swg_shared_unicode swg_shared_foundation_core swg_shared_file swg_shared_foundation)
    target_compile_features(swg_shared_game_ship PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_game_ship PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
