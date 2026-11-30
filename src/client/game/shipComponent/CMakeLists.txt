# swg_client_game_ship_component -- clientGame ship component data: ClientShipComponentData, the eleven ShipComponentDataXxx classes and
# ShipComponentDataManager.
# Top-level integration (after src/shared/game/ship):   add_subdirectory(src/client/game/shipComponent)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_ship_component CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SHIPC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_game_ship)
    add_subdirectory(${SWG_SHIPC_ROOT}/src/shared/game/ship ${CMAKE_BINARY_DIR}/src_shared_game_ship)
endif()

if(NOT TARGET swg_client_game_ship_component)
    add_library(swg_client_game_ship_component STATIC
        ClientShipComponentData.cpp
        ShipComponentDataArmor.cpp
        ShipComponentDataBooster.cpp
        ShipComponentDataBridge.cpp
        ShipComponentDataCapacitor.cpp
        ShipComponentDataDroidInterface.cpp
        ShipComponentDataEngine.cpp
        ShipComponentDataHangar.cpp
        ShipComponentDataManager.cpp
        ShipComponentDataReactor.cpp
        ShipComponentDataShield.cpp
        ShipComponentDataTargetingStation.cpp
        ShipComponentDataWeapon.cpp)
    target_include_directories(swg_client_game_ship_component PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_game_ship_component PUBLIC swg_shared_game_ship)
    target_compile_features(swg_client_game_ship_component PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_game_ship_component PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
