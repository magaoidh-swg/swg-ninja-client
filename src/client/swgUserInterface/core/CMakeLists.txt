# swgUserInterface/core: the layer that owns the game flow.
#   SwgCuiManager (listener of the scene change / connection loss / loading page messages, install / remove / update), SwgCuiMediatorFactorySetup (the 94 mediator registrations),
#   SwgCuiHudFactory (HudGround / HudSpace), SwgCuiGameMenu (the Esc menu), CuiMessageQueueManager (the action listener + command execution), CuiLoadingPicker
#   (the loading page datatable picker) and SwgCuiCoreHost (the seams to the packages it calls).
#   swg_client_swgcui_core_bindings binds those seams to Game and the managers (SwgCuiCoreBindings::install).
foreach(dep swg_client_userinterface swg_client_ui swg_client_hud swg_client_swgcui_login swg_client_swgcui_creation swg_client_cui_dialogs swg_client_cui_character swg_client_combat_hud
            swg_client_cui_datapad swg_client_examine swg_client_inventory swg_client_cui_mission swg_client_cui_travel swg_client_cui_social swg_client_cui_command swg_client_cui_controls swg_client_cui_icons swg_client_cui_overlays
            swg_client_swgcui_trade swg_client_crafting swg_client_crafting_result swg_client_cui_options swg_client_swgcui_auction swg_client_swgcui_image_designer swg_client_swgcui_structure swg_client_swgcui_service swg_client_cui_chat_screens_bindings swg_client_swgcui_resource swg_client_swgcui_misc
            swg_shared_inputMap swg_shared_utility swg_shared_random swg_shared_localization swg_shared_message_dispatch swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/core needs ${dep}: add it first")
    endif()
endforeach()

if(NOT TARGET swg_client_cui_ship_management)   # the ship management windows (SwgCuiShipManagementSetup::installMediators)
    message(FATAL_ERROR "src/client/swgUserInterface/core needs swg_client_cui_ship_management: add src/client/swgUserInterface/space first")
endif()

if(NOT TARGET swg_client_cui_droid_command)   # SwgCuiDroidCommand + its registration (SwgCuiDroidCommandSetup::installMediators)
    message(FATAL_ERROR "src/client/swgUserInterface/core needs swg_client_cui_droid_command: add src/client/swgUserInterface/misc/droidCommand first")
endif()

if(NOT TARGET swg_client_space_radar_group)   # the space windows (WS_SpaceGroupLaunch, WS_SpaceAssignPlayerFormation, WS_SpaceConversation) + their registration (SpaceRadarGroupSetup::installMediators)
    message(FATAL_ERROR "src/client/swgUserInterface/core needs swg_client_space_radar_group: add src/client/swgUserInterface/space/radarGroup first")
endif()

add_library(swg_client_swgcui_core STATIC
    CuiLoadingPicker.cpp
    CuiMessageQueueManager.cpp
    SwgCuiCoreHost.cpp
    SwgCuiGameMenu.cpp
    SwgCuiCredits.cpp
    SwgCuiHudFactory.cpp
    SwgCuiManager.cpp
    SwgCuiMediatorFactorySetup.cpp
    SwgCuiMediatorRegistrations.cpp)
target_include_directories(swg_client_swgcui_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_core PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_core PUBLIC
    swg_client_userinterface swg_client_ui swg_client_hud swg_client_swgcui_login swg_client_swgcui_creation swg_client_cui_dialogs swg_client_cui_character swg_client_combat_hud
    swg_client_cui_datapad swg_client_examine swg_client_inventory swg_client_cui_mission swg_client_cui_travel swg_client_cui_social swg_client_cui_command swg_client_cui_controls swg_client_cui_icons swg_client_cui_overlays
    swg_client_swgcui_trade swg_client_crafting swg_client_crafting_result swg_client_cui_options swg_client_swgcui_auction swg_client_swgcui_image_designer swg_client_swgcui_structure swg_client_swgcui_service swg_client_cui_chat_screens_bindings swg_client_swgcui_resource swg_client_swgcui_misc
    swg_shared_inputMap swg_shared_utility swg_shared_random swg_shared_localization swg_shared_message_dispatch swg_shared_unicode swg_shared_foundation_core)
target_link_libraries(swg_client_swgcui_core PUBLIC swg_client_cui_droid_command)
target_link_libraries(swg_client_swgcui_core PUBLIC swg_client_cui_ship_management)   # the ship management windows + the ship parsers (SwgCuiShipManagementSetup::installMediators)
if(NOT TARGET swg_client_swgcui_space_hud)   # SwgCuiHudSpace / CuiShipSelfInfo / CuiShipTargetInfo + their registrations (SwgCuiSpaceHudSetup::installMediators)
    message(FATAL_ERROR "src/client/swgUserInterface/core needs swg_client_swgcui_space_hud: add src/client/swgUserInterface/space/hud first")
endif()
target_link_libraries(swg_client_swgcui_core PUBLIC swg_client_swgcui_space_hud)
if(NOT TARGET swg_client_cui_space_navigation)   # SwgCuiHyperspaceMap + SwgCuiSpaceZoneMap + their registrations (SwgCuiSpaceNavigationSetup::installMediators)
    message(FATAL_ERROR "src/client/swgUserInterface/core needs swg_client_cui_space_navigation: add src/client/swgUserInterface/space/navigation first")
endif()
target_link_libraries(swg_client_swgcui_core PUBLIC swg_client_cui_space_navigation)
target_link_libraries(swg_client_swgcui_core PUBLIC swg_client_space_radar_group)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_core)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_core PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the game bindings: Game (src/client/game/core) and the managers whose reset / start entry points the scene change calls
if(TARGET swg_client_game_core AND TARGET swg_client_game_datapad AND TARGET swg_client_game_crafting AND TARGET swg_client_game_community
   AND TARGET swg_client_game_command AND TARGET swg_client_game_space_managers AND TARGET swg_client_cui_managers)
    add_library(swg_client_swgcui_core_bindings STATIC SwgCuiCoreBindings.cpp)
    target_include_directories(swg_client_swgcui_core_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_client_swgcui_core_bindings PUBLIC cxx_std_17)
    target_link_libraries(swg_client_swgcui_core_bindings PUBLIC swg_client_swgcui_core swg_client_game_core swg_client_game_datapad swg_client_game_crafting
        swg_client_game_community swg_client_game_command swg_client_game_space_managers swg_client_cui_managers swg_shared_utility_services
        swg_client_cui_chat_rooms)   # resetChatRooms is CuiChatRoomManager::reset
    if(COMMAND swg_target_warnings)
        swg_target_warnings(swg_client_swgcui_core_bindings)
    elseif(MSVC)
        target_compile_options(swg_client_swgcui_core_bindings PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# space-hud-core: SpaceHudBindings -- the production SpaceHud::Host of the space HUD (ShipObject, PlayerShipController, CockpitCamera, ClientShipTargeting, NebulaManagerClient
# CuiPreferences, ClientCommandQueue, CuiSpatialChatManager, CuiWidget3dObjectListViewer, the ship station HUD table).  GroundHudBindings::install installs it when it is built.
set(SWG_SPACE_HUD_DEPS swg_client_swgcui_space_hud swg_client_game_ship swg_client_game_spaceControl swg_client_game_space_visuals swg_client_cui_widgets3d swg_client_cui_chat
    swg_client_cui_combat swg_client_cui_settings swg_client_cui_managers swg_client_game_command swg_client_game_core swg_client_game_object swg_shared_game_space swg_shared_game_ship
    swg_shared_utility swg_shared_localization
    swg_client_game_space_combat   # train 3: the SpaceCombatExternals ends of the user interface (CuiActionManager::performAction, CuiDamageManager::handleShipDamage)
    swg_client_space_radar_group   # train 5: setSpaceConversation -> SwgCuiSpaceConversation::setTauntInfo
    swg_client_cui_ship_management   # setShipComponentDetail -> SwgCuiShipComponentDetail::setShip
    swg_client_game_object_social swg_client_radar swg_client_hud   # the HUD's space mode hooks (GroupObject, the colour type, SwgCuiHudServices)
    swg_client_swgcui_space_targets   # SwgCuiAllTargetsSpace (the "AllTargets" screen the space HUD's window manager asks for)
    swg_client_music)   # GameMusicManager::startCombatMusic of the ship damage message
set(SWG_SPACE_HUD_MISSING "")
foreach(dep ${SWG_SPACE_HUD_DEPS})
    if(NOT TARGET ${dep})
        list(APPEND SWG_SPACE_HUD_MISSING ${dep})
    endif()
endforeach()
if(SWG_SPACE_HUD_MISSING)
    message(STATUS "swg_client_space_hud_bindings skipped: missing ${SWG_SPACE_HUD_MISSING}")
else()
    add_library(swg_client_space_hud_bindings STATIC SpaceHudBindings.cpp)
    target_include_directories(swg_client_space_hud_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_client_space_hud_bindings PUBLIC cxx_std_17)
    target_link_libraries(swg_client_space_hud_bindings PUBLIC ${SWG_SPACE_HUD_DEPS})
    if(MSVC)
        target_compile_definitions(swg_client_space_hud_bindings PRIVATE NOMINMAX)
        target_compile_options(swg_client_space_hud_bindings PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# GroundHudBindings -- the live ground HUD (SwgCuiHudGround's window manager / action handler, the HUD / toolbar / radar host records, the
# CuiActionManager, the CuiPreferences / CuiSettings / ConfigClientUserInterface start-up chain) bound to the game.
set(SWG_GROUND_HUD_DEPS swg_client_swgcui_core swg_client_toolbar swg_client_radar swg_client_hud swg_client_cui_settings swg_client_combat_hud swg_client_cui_social swg_client_inventory
    swg_client_cui_managers swg_client_cui_community swg_client_cui_character swg_client_cui_controls swg_client_cui_combat swg_client_cui_text swg_client_cui_chat swg_client_game_core swg_client_game_object
    swg_client_game_datapad swg_client_game_player swg_client_game_world swg_client_swgcui_container_providers swg_client_terrain swg_client_userinterface swg_client_ui)
set(SWG_GROUND_HUD_MISSING "")
foreach(dep ${SWG_GROUND_HUD_DEPS})
    if(NOT TARGET ${dep})
        list(APPEND SWG_GROUND_HUD_MISSING ${dep})
    endif()
endforeach()
if(SWG_GROUND_HUD_MISSING)
    message(STATUS "swg_client_ground_hud_bindings skipped: missing ${SWG_GROUND_HUD_MISSING}")
else()
    add_library(swg_client_ground_hud_bindings STATIC
        ControllerMessageBindings.cpp
        GroundHudBindings.cpp
        GroundHudRoutes.cpp
        GroundHudServices.cpp
        GroundHudToolbar.cpp
        SpaceLaunchBindings.cpp)   # the ship terminal's "shipChoose" seams
    target_include_directories(swg_client_ground_hud_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_client_ground_hud_bindings PUBLIC cxx_std_17)
    target_link_libraries(swg_client_ground_hud_bindings PUBLIC ${SWG_GROUND_HUD_DEPS})
    if(TARGET swg_client_space_hud_bindings)   # GroundHudBindings::install also installs the space HUD's host
        target_link_libraries(swg_client_ground_hud_bindings PUBLIC swg_client_space_hud_bindings)
        target_compile_definitions(swg_client_ground_hud_bindings PRIVATE SWG_SPACE_HUD_BINDINGS=1)
    endif()
    # the chat window needs the single AbstractFile of (SwgCuiCommandParserDefault pulls StdioFile into the link)
    if(TARGET swg_shared_abstract_file)
        target_compile_definitions(swg_client_ground_hud_bindings PRIVATE SWG_GROUND_HUD_CHAT_WINDOW=1)
    endif()
    if(COMMAND swg_target_warnings)
        swg_target_warnings(swg_client_ground_hud_bindings)
    elseif(MSVC)
        target_compile_options(swg_client_ground_hud_bindings PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
