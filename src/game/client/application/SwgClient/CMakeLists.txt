add_library(swg_client_creation_flow_bindings STATIC CreationFlowBindings.cpp CuiAvatarViewerBindings.cpp)
target_include_directories(swg_client_creation_flow_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_creation_flow_bindings PUBLIC swg_client_creation_player_bindings swg_client_creation_network_bindings swg_client_creation_presentation_bindings swg_client_cui_widgets3d_bindings swg_client_cui_character
    swg_client_game_core swg_client_game_object swg_client_cui_settings swg_client_cui_managers swg_client_game_image_designer swg_client_cui_combat_install)
swg_target_warnings(swg_client_creation_flow_bindings)

# the MemoryManager limit WinMain sets first (SWGCLIENT_MEMORY_SIZE_MB / the physical memory); a library of its own for the tests
add_library(swg_client_memory_limit STATIC ClientMemoryLimit.cpp)
target_include_directories(swg_client_memory_limit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_memory_limit PUBLIC swg_shared_memory)
swg_target_warnings(swg_client_memory_limit)

add_executable(SwgClient WIN32 CrashTestSwitch.cpp AutomatedRunErrorReporting.cpp ProfileRoot.cpp ClientMain.cpp ClientGraphicsSetup.cpp CommandLine.cpp EngineExports.cpp GameScene.cpp SmokeDraw.cpp CuiRuntime.cpp CuiLoginNetwork.cpp CuiSelfTestServer.cpp ClientGameHosts.cpp CuiInputScript.cpp CuiTargetScript.cpp FlowProbe.cpp CuiRenderCheck.cpp CuiFadeProbe.cpp
    RuntimeProbeCounters.cpp)   # the counts of the "[perf]" run time probe
set_target_properties(SwgClient PROPERTIES OUTPUT_NAME SwgClient_r)
target_link_libraries(SwgClient PRIVATE swg_shared_client_improvements swg_shared_runtime_probe swg_client_game_core swg_client_object_setup swg_client_object swg_client_graphics swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_shared_utility_services swg_shared_utility swg_shared_file swg_shared_config swg_shared_debug swg_shared_foundation swg_client_game_network
    swg_client_creation_flow_bindings
    swg_client_game_camera swg_client_directInput swg_shared_ioWin swg_shared_inputMap swg_shared_object swg_shared_container swg_shared_customization swg_shared_math
    swg_client_game_effect swg_client_game_combat_playback    # client effects / combat playback (installed by SetupClientGame / Game::install)
    # the WinMain installs of SetupSharedPathfinding, SetupClientAnimation, SetupClientSkeletalAnimation (complete), SetupClientParticle and the
    # customization data / TrackingDynamics steps of SetupSharedObject
    swg_shared_pathfinding swg_client_animation swg_client_skeletal_appearance swg_client_particle_runtime swg_shared_customization_data swg_shared_object_dynamics swg_client_audio swg_shared_diagnostics
    swg_client_blueprint_texture_renderer   # SetupClientTextureRenderer with its ConfigClientTextureRenderer / BlueprintTextureRendererTemplate hooks
    # the CUI runs in the client (CuiManager, the UI library and the SwgCui login / character-select screens)
    swg_client_userinterface swg_client_swgcui_login swg_client_ui_data swg_client_ui_menu swg_client_ui swg_shared_localization ws2_32
    # Intro::leaveIntro (CuiRuntime) reaches the CuiBackdrop mediator
    swg_client_cui_dialogs
    # SwgCuiManager (CuiManager's implementation install / remove / update), SwgCuiMediatorFactorySetup, the HUD factory, CuiMessageQueueManager and the game bindings
    swg_client_swgcui_core swg_client_swgcui_core_bindings
    # the HUD radar widget's loader token and its real terrain texture binding (CuiRuntime::install)
    swg_client_cui_widget_ground_radar swg_client_cui_widget_ground_radar_terrain
    # OverheadMapHost::install (the overhead map draw, CuiRuntime::install)
    swg_client_radar
    # the instant message manager's CuiManagerManager steps and the four instantMessage* command functions (CuiRuntime::install)
    swg_client_cui_game_chat
    # the toolbar library (GameNetwork-bound command paths)
    swg_client_toolbar
    # CuiWidgets3dBindings::install (the 3D object widget loader tags + the screens' viewer seams)
    swg_client_cui_widgets3d_bindings
    # PlayerMessageBindings (the receivers of PlayerCreatureController::handleMessage)
    swg_client_player_message_bindings
    # CuiServiceBindings (the customer service listener / knowledge base CuiManagerManager steps, the production CustomerServiceManager host)
    swg_client_cui_service_bindings
    # CuiCraftManager's CuiManagerManager steps, the crafting page hosts bound to it, ResourceTypeManager (clear hook, icon type parent lookup)
    swg_client_cui_managers swg_client_crafting swg_client_crafting_result swg_client_game_resource
    # ClientImageDesignerManager::install, the image designer windows' host (Game, the paper doll helper) and their GameNetwork send sink
    swg_client_game_image_designer swg_client_swgcui_image_designer swg_client_swgcui_creation
    # the community managers' Hosts (CommunityManagerBinding) and MatchMakingManager / ClientTextManager / CommunityManager::install after Game::install
    swg_client_cui_community swg_client_game_community
    # CuiCombatBindings::install (the combat manager services, the prose text hosts, the reticle, the combat HUD / radar seams, the fly text renderer)
    swg_client_cui_combat_install
    # CombatFlowBindings::install (the unbound links of the combat flow: the playback hooks, the command queue messages, the posture messages)
    swg_client_combat_flow_bindings
    # CuiResourceManager / CuiSurveyManager CuiManagerManager steps, the empty hopper sender (SwgCuiResourceHost), the survey map's terrain source
    swg_client_swgcui_resource
    # SetupSharedLog (WinMain); one AbstractFile (sharedFile's) shared by sharedLog, localization and the command parser
    swg_shared_log swg_shared_abstract_file
    # the production CuiManagersHost and the ClientSecureTradeManager host (ClientGameHosts), the chat rooms through the listener
    # (CuiChatRoomBindings), the bazaar client (AuctionManagerClientBinding, CuiAuctionManager)
    swg_client_cui_chat_rooms_bindings swg_client_cui_commerce_binding swg_client_cui_settings swg_client_cui_text swg_client_game_commerce swg_client_game_command
    swg_client_swgcui_structure_bindings   # the structure placement window's GroundScene / Game services (SwgCuiStructureBindings)
    # the production hosts of the game screens (ClientScreenHosts::installAll in CuiRuntime::install)
    swg_client_screen_hosts
    # GroundHudBindings (the live ground HUD: window manager, actions, host records, CuiActionManager, the CuiPreferences / CuiSettings start-up chain)
    swg_client_ground_hud_bindings
    # CrashCapture (unhandled exception filter, terminate / abort handlers, exit trace) and the --crash-test switch
    swg_shared_crash_report
    # sharedXml (SetupSharedXml::install in WinMain).  The callback manager seams are owned by swg_client_screen_hosts (ChatPrefsHooks)
    swg_shared_xml
    # the MemoryManager counters fed by the client's global operator new / delete (an object library: its operators replace the CRT's), the limit
    swg_shared_memory swg_shared_memory_operator_new swg_client_memory_limit)
add_dependencies(SwgClient recon_s207_r)
if(TARGET swg_ship_hlsl_helper)
    add_dependencies(SwgClient swg_ship_hlsl_helper)   # x64 tree only: the x86 hlslHelper.exe beside the x64 exe (src/tools/hlslHelper/ShipHlslHelper.cmake)
endif()
target_link_options(SwgClient PRIVATE /DEBUG /MAP /LARGEADDRESSAWARE)   # pdb in Release too, so Package.ps1 can ship it; /MAP: SwgClient_r.map names every function, also the ones with internal linkage, for the module+offset lines of crash reports
swg_target_warnings(SwgClient)
