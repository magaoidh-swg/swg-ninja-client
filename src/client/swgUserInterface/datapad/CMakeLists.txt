# swg_client_cui_datapad -- the datapad, planet map, waypoint and quest journal screens: SwgCuiDataStorage (the datapad
# window), SwgCuiPlanetMap, SwgCuiLocations, SwgCuiWaypointMonitor / SwgCuiWaypointMonitorBox, SwgCuiQuestJournal.
#
# Integration: add_subdirectory(src/client/swgUserInterface/datapad) in the top-level CMakeLists.txt after src/client/swgUserInterface/radar; add_subdirectory(swgCuiDatapad)
# in tests/CMakeLists.txt.  The data managers are the ones of src/client/game/datapad (PlanetMapManagerClient, QuestJournalManager, DatapadExternals); the widgets that no package
# provides (UITreeView, UIVolumePage, effectors), the container viewers and the player / camera queries go through SwgCuiDatapadHost.
foreach(dep swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_game_datapad swg_client_game_object
            swg_client_swgcui_container_providers swg_shared_game_packaging swg_shared_localization swg_shared_unicode swg_shared_message_dispatch swg_shared_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/datapad needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_datapad STATIC
    SwgCuiDataStorage.cpp
    SwgCuiDatapadHost.cpp
    SwgCuiDatapadMessages.cpp
    SwgCuiDatapadSetup.cpp
    SwgCuiDatapadStringIds.cpp
    SwgCuiLocations.cpp
    SwgCuiPlanetMap.cpp
    # improved, [ClientImprovements] smoothPlay: the planet map's texture read ahead for its first draw
    SwgCuiPlanetMapReadAhead.cpp
    SwgCuiQuestJournal.cpp
    SwgCuiWaypointMonitor.cpp
    SwgCuiWaypointMonitorBox.cpp)
target_include_directories(swg_client_cui_datapad PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_datapad PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_datapad PUBLIC swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_game_datapad
    swg_client_game_object swg_client_swgcui_container_providers swg_shared_game_packaging swg_shared_localization swg_shared_unicode swg_shared_message_dispatch swg_shared_object
    swg_shared_utility swg_shared_diagnostics swg_shared_debug)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_datapad)
elseif(MSVC)
    target_compile_options(swg_client_cui_datapad PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
