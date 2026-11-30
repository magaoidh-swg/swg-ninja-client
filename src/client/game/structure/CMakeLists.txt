# swg_client_game_structure -- clientGame's structure side: ClientInstallationSynchronizedUi (the harvester / installation UI package), FactoryObject,
# BattlefieldMarkerObject, TurretObject, the lot notifications, the three structure outline objects (ClientPathObject, ClientBattlefieldMarkerOutlineObject,
# ClientStructureFootprintObject + their notifications) and the install function that binds them into the object factory / ClientObjectExternals seams.
#
# Top-level integration (after src/client, which provides swg_client_game_object / swg_client_game_object_template):
#     add_subdirectory(src/client/game/structure)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_object_template swg_shared_lot_manager swg_shared_autodelta swg_shared_message_dispatch swg_shared_object swg_shared_diagnostics
            swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/structure needs ${dep}: add src/shared and src/client first")
    endif()
endforeach()

add_library(swg_client_game_structure STATIC
    ClientInstallationSynchronizedUi.cpp
    FactoryObject.cpp
    BattlefieldMarkerObject.cpp
    TurretObject.cpp
    ClientNoBuildNotification.cpp
    ClientClearCollidableFloraNotification.cpp
    ClearNonCollidableFloraNotification.cpp
    ClientLotManagerNotification.cpp
    StructureVisualExternals.cpp
    StructureVisualCommon.cpp
    StructureOutlineNotifications.cpp
    ClientPathObject.cpp
    ClientBattlefieldMarkerOutlineObject.cpp
    ClientStructureFootprintObject.cpp)
target_include_directories(swg_client_game_structure PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_structure PUBLIC
    swg_client_game_client_data_file swg_client_game_object_template swg_client_game_object swg_shared_terrain_appearance swg_shared_lot_manager swg_shared_autodelta swg_shared_message_dispatch swg_shared_object swg_shared_diagnostics
    swg_shared_foundation_core)
target_compile_features(swg_client_game_structure PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_structure PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
