# swg_client_screen_hosts -- the production hosts of the game screens.
#
# The screen libraries (inventory, chat, overlays, datapad, social, dialogs, trade, crafting, mission, character, community, alarm ...) reach the live client through small
# Host interfaces; their defaults answer like a client without a game world.  ClientScreenHosts::installAll binds those hosts to the reconstructed Game, object classes and
# managers (the inventory host, the chat host, the world overlay host, ...); RadialMenuRanges (RadialMenuManager::getRangeForMenuType, table loader) and
# GameObjectTypeNames (GameObjectTypes::getName / getLocalizedName, the table) are two small classes the hosts need.
#
# Integration (top level): add_subdirectory(src/client/cuiGame/hosts) in CMakeLists.txt after src/client/swgUserInterface/core (it needs every screen library) and before
# src/game/client/application/SwgClient; add_subdirectory(screenHosts) in tests/CMakeLists.txt.  The executable links swg_client_screen_hosts and calls
# ClientScreenHosts::installAll(config) from CuiRuntime::install (before the first CuiChatRoomBindings / CuiManager use).
cmake_minimum_required(VERSION 3.16)

add_library(swg_client_screen_hosts STATIC
    AlarmScreenHost.cpp
    AwayFromKeyBoardHost.cpp
    ChatPrefsHooks.cpp
    ChatScreenHost.cpp
    CharacterScreenHost.cpp
    ClientScreenHosts.cpp
    CombatHudSeams.cpp
    CommandHandlerBindings.cpp
    CommandHandlers.cpp
    CommandHandlersAdmin.cpp
    CommerceFlowBindings.cpp
    ConsentBindings.cpp
    CraftScreenHosts.cpp
    CraftSessionBindings.cpp
    CraftingScreenHost.cpp
    DatapadScreenHost.cpp
    DroidCommandScreenHost.cpp
    ShipScreenHost.cpp
    DraftSchematicText.cpp
    FlyTextHost.cpp
    GameColorBinding.cpp
    GroupInviteManager.cpp
    DialogsScreenHost.cpp
    ExamineScreenHost.cpp
    GameObjectTypeNames.cpp
    HudTargeting.cpp
    IconScreenHost.cpp
    ImageDesignerRoutes.cpp
    InventoryScreenHost.cpp
    ManagerStepBindings.cpp
    MediatorHostBindings.cpp
    MiscScreenHosts.cpp
    ManagersServices.cpp
    MissionScreenHost.cpp
    ObjectSocialHost.cpp
    OverlayScreenHost.cpp
    RadialMenuHost.cpp
    RadialMenuRanges.cpp
    SinglePlayerBindings.cpp
    SpaceCommandHandlers.cpp
    SpaceNavigationBindings.cpp
    ResourceCommandBindings.cpp
    SocialChatBinding.cpp
    SocialScreenHost.cpp
    UiSoundHost.cpp
    SpaceRuntimeHosts.cpp
    TradeScreenHost.cpp
    WaypointScreenHost.cpp
    WorldDropHost.cpp)
target_include_directories(swg_client_screen_hosts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_screen_hosts PUBLIC cxx_std_17)
target_compile_definitions(swg_client_screen_hosts PRIVATE NOMINMAX)   # winsock / windows.h arrive through GameNetwork.h and Audio.h
target_link_libraries(swg_client_screen_hosts PUBLIC
    swg_client_cui_droid_command swg_client_cui_ship_management swg_client_game_space_managers
    swg_client_toolbar swg_client_cui_sui swg_client_inventory swg_client_crafting swg_client_crafting_result swg_client_swgcui_trade swg_client_cui_mission swg_client_cui_datapad swg_client_cui_social
    swg_client_swgcui_auction swg_client_cui_community swg_client_cui_character swg_client_game_datapad swg_client_game_resource swg_shared_terrain swg_client_audio
    swg_client_inventory swg_client_cui_chat swg_client_cui_game_chat swg_client_cui_chat_rooms swg_client_cui_overlays swg_client_cui_settings swg_client_cui_managers swg_client_cui_text swg_client_cui_icons
    swg_client_cui_dialogs swg_client_examine swg_client_hud swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_game_player
    swg_client_game_core swg_client_game_object swg_client_game_object_social swg_client_game_world swg_client_game_command swg_client_game_ship swg_client_game_camera
    swg_client_game_game_network swg_client_game_combat_visuals swg_client_object_special swg_client_particle_runtime swg_client_skeletal_appearance
    swg_client_graphics_core swg_client_shader_primitive_set
    swg_client_swgcui_core   # CuiMessageQueueManager (the macro host)
    swg_client_swgcui_login   # SwgCuiLoginHost (the single player scene hook and flag)
    swg_client_swgcui_service   # SwgCuiServiceHost (the holocron / service windows host)
    swg_client_cui_space_navigation swg_client_game_spaceControl   # the space maps, the nebula parser, PlayerShipController for the space commands
    swg_client_game_image_designer swg_client_swgcui_image_designer swg_client_game_residual swg_client_game_player swg_client_swgcui_container_providers swg_client_ui_menu swg_client_cui_mission swg_client_examine swg_client_combat_hud swg_client_cui_combat_install swg_client_radar
    swg_shared_object swg_shared_container swg_shared_utility swg_shared_game_data swg_shared_game_packaging swg_shared_localization swg_shared_config
    swg_shared_foundation swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_screen_hosts)
elseif(MSVC)
    target_compile_options(swg_client_screen_hosts PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
