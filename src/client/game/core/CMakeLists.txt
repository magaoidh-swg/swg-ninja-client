# swg_client_game_core -- the clientGame application layer on top of the object / world / camera / terrain libraries:
#   Game (install / run / runGameLoopOnce / setScene / cleanupScene), Scene -> NetworkScene -> GroundScene, the SetupClientGame subset, the captured stream
#   replay connection and the terrain seams (TerrainSeams.cpp; retired the TerrainObject / ClientTerrainWorld / SetupSharedTerrain stand-in: the terrain is the reconstructed
#   shared + client procedural terrain, wired by src/client/terrain/wiring).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_network swg_client_game_world swg_client_game_object swg_client_game_object_template swg_client_game_camera
            swg_client_render_world swg_client_object swg_client_terrain swg_client_graphics_render swg_client_graphics_core swg_client_shader
            swg_shared_ioWin swg_shared_inputMap swg_shared_object swg_shared_terrain swg_shared_file)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/core needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_core STATIC
    CoreDiag.cpp
    StandInAppearance.cpp
    NetworkScene.cpp
    GroundScene.cpp
    Game.cpp
    SetupClientGame.cpp
    ReplayConnection.cpp
    TerrainSeams.cpp
    WalkSeams.cpp
    WalkReplay.cpp
    WorldReplay.cpp
    # the long session soak of the world replay (SWG_W31_05_SOAK: windows, chat, scene changes, a census after every cycle)
    WorldReplaySoak.cpp
    # improved: the stutter replay of the world replay (SWG_W33_04_STUTTER: windows, chat, a crowd, new creature types, a ride; the long frames per phase)
    WorldReplayStutter.cpp
    GroundSceneReceiver.cpp
    GameNetworkBindings.cpp
    CombatEffectBindings.cpp
    InteriorBindings.cpp
    StructureSeams.cpp
    GameMusicBindings.cpp
    WorldObjectBindings.cpp
    WorldRemaindersBindings.cpp
    AsynchronousLoaderBindings.cpp
    PreloadedAssetHost.cpp
    # the single player scene changes (SwgCuiSceneSelection::loadScene tail, the offline teleport of SwgCuiLocations)
    OfflineScene.cpp
    # the jump to / the arrival from hyperspace and the offline space flight host
    HyperspaceIoWin.cpp
    SpaceFlightReplay.cpp
    # the live path into space (the ship cases of the object stream, the space controller messages 0x3fe / 0x42d / 0x42e / 0x42f)
    SpaceLiveBindings.cpp
    SpaceRuntimeStubBindings.cpp)
target_include_directories(swg_client_game_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_core PUBLIC
    # DebugFlags (the ClientGame debug flags of Game::install / GroundScene::install)
    swg_shared_diagnostics
    # CrashReportInformation::addStaticText (Game::setGameFeatureBits / setSubscriptionFeatureBits)
    swg_shared_crash_report
    # the MemoryManager counters (Game's memory limit collection, the preload report) and the debug heap checks of the replays' teardowns
    swg_shared_memory
    # the "[perf]" run time probe sampled from Game::runGameLoopOnce, the scene change timings
    swg_shared_runtime_probe
    # improved: the [ClientImprovements] boundedCaches state in the log
    swg_shared_bounded_caches
    # improved: the "[stutter]" lines of the main loop's long frames, the stutter replay; [ClientImprovements] smoothPlay
    swg_shared_frame_stutter swg_shared_client_improvements
    # improved: the loading frames' parts and the loading screen's pacing of [ClientImprovements] fastLoadingScreen (src/client/game/loadingScreenPace)
    swg_client_game_loading_screen_pace
    # improved: the work of a ground scene's loading, [ClientImprovements] fastGroundLoad, and its measurement (src/client/game/fastGroundLoad)
    swg_client_game_fast_ground_load
    swg_client_game_network swg_client_game_world swg_client_game_object swg_client_game_object_template swg_client_game_camera swg_client_object_special
    swg_client_render_world swg_client_object swg_client_terrain swg_client_graphics_render swg_client_graphics_core swg_client_shader
    swg_shared_ioWin swg_shared_inputMap swg_shared_object swg_shared_terrain swg_shared_file swg_shared_network_messages swg_shared_config swg_shared_utility_services swg_shared_collision
    # the real terrain (shared + client procedural terrain appearance, flora, water, sky, environment) and its wiring
    swg_client_terrain_wiring swg_client_terrain_appearance swg_client_terrain_space swg_shared_terrain_appearance swg_client_flora swg_client_flora_radial swg_client_water swg_client_sky swg_client_environment swg_client_ui
    # WanderController (the terrain height seam of TerrainSeams)
    swg_client_game_mount
    # libraries installed by Game::install / SetupClientGame::install / the game loop (targets defined later in the tree; resolved at generate time)
    swg_client_game_effect swg_client_game_combat_playback swg_client_game_playback swg_client_animation swg_client_particle_runtime swg_client_game_command
    swg_client_game_customization swg_client_game_dynamics swg_client_skeletal_appearance swg_client_skeletal_animation swg_shared_collision_floor swg_client_music
    swg_client_game_crafting swg_client_game_performance
    # ResourceIconBinding (the engine provider of ResourceIconManager), installed by Game::install
    swg_client_game_crafting_bindings
    # the datapad managers and QuestManager installed by Game::install, LocalizationManager users
    swg_client_game_datapad swg_shared_game_packaging swg_shared_localization
    # ShipObjectInstall::installShipObject (ShipObject, DynamicDebrisObject, ShipObjectDestruction, the K_Ship factory function)
    swg_client_game_ship
    # AudioBindings (the audio seams of the game libraries, bound to clientAudio through the Object -> AudioObject adapter)
    swg_client_game_audio_live
    # CustomizableShaderTemplate::install registers the 'CSHD' shader template type (replaces CustomizableShaderStandIn)
    swg_client_customizable_shader
    # TextureRendererManager::alter in the game loop; the clientGame WorldSnapshot in SetupClientGame / GroundScene
    swg_client_texture_renderer swg_client_game_snapshot
    # CommandCppFuncs::install and the PlayerCommandQueueHost of the command queue in Game::install
    swg_client_game_player
    # CollisionWorld::install / update (SetupClientGame / GroundScene), the MouseCursor mouse tracker of the GroundScene
    swg_shared_collision_world swg_client_userinterface
    # ClientDataTemplateList / ClientDataFile installs and the client data seams in SetupClientGame
    swg_client_game_client_data_file
    # StructureInstall::installStructures, TurretObject::install, LotManagerInstall::install
    swg_client_game_structure swg_shared_lot_manager
    # CombatVisualsInstall (lightsabers, Bloom, the special move visuals) called by SetupClientGame and GroundScene
    swg_client_game_combat_visuals_install
    # the space combat managers installed by SetupClientGame and SpaceManagers::bindShipObjectExternals
    swg_client_game_space_managers
    # NebulaManagerClient, DustAppearance and ZoneMapObject installed by SetupClientGame and the SpaceVisualsExternals hooks
    swg_client_game_space_visuals
    # the ship controllers, CockpitCamera, ClientShipTargeting and the ship effect managers installed by SetupClientGame and the
    # SpaceControlExternals hooks; DroidProgramSizeManager / ClientHeadTracking of the residual library
    swg_client_game_spaceControl swg_client_game_residual
    # SaddleManager::install and WanderController::install of the mount layer in SetupClientGame
    swg_client_game_mount swg_client_game_mount_tables
    # VehicleHoverBinding::install (the hover terrain probes, the customization access and the VehicleHoverDynamicsClient of hover vehicle saddles)
    swg_client_game_vehicle
    # GameNetwork is the transport (GameNetworkBindings: NetworkHandler, GameNetwork, GameMessageRouter, the GameNetwork::send seams)
    swg_client_game_game_network swg_shared_network_connection swg_shared_message_dispatch swg_shared_network_messages_world
    # the runtime combat playback actions / ground projectiles (CombatActionBindings) and the client effect + animation message bindings (CombatEffectBindings)
    swg_client_game_combat_actions
    # camera 6 of the GroundScene is the StructurePlacementCamera; StructureSeams binds the structure outline objects to the terrain / render world / ribbon
    swg_client_game_structure_placement
    # WorldObjectBindings (CollisionCallbackManager -> CollisionWorld, the slotted container of SlotCustomizationVariable, the Guild / ManufactureSchematic create
    # functions, the rotating dynamics, the resource container icon, the customization installs handed to SetupSharedGame)
    swg_shared_game_player swg_shared_game_customization swg_client_game_object_social swg_client_game_manufacture swg_client_game_resource swg_shared_object_dynamics
    # GroundScene::alter runs CommunityManager::alter / MatchMakingManager::alter (and AwayFromKeyBoardManager, PlaybackScriptManager)
    swg_client_game_community
    # the asynchronous loader on the client TreeFile (Game::install / runGameLoopOnce, the GroundScene ready test) and the PreloadedAssetManager host
    swg_shared_asynchronous_loader_tree_file
    # SpaceCombatInstall::install (SetupClientGame), the SpaceSceneReceiver of the GroundScene, FireTurretBinding::install (SetupClientGame)
    swg_client_game_space_combat swg_client_game_fire_turret)
target_compile_features(swg_client_game_core PUBLIC cxx_std_17)
swg_target_warnings(swg_client_game_core)
