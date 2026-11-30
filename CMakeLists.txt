# Star Wars Galaxies Pre-CU client -- top-level build.
# Configure: scripts\build\Configure.ps1 [-Arch x86|x64]   (or: cmake --preset x64-release after dot-sourcing scripts\setup\Enter-DevEnv.ps1 -Arch x64)
cmake_minimum_required(VERSION 3.20)

# Compiler cache (sccache; optional, scripts\setup\Install-Toolchain.ps1 -Sccache installs it into tools\bin\sccache).  A cache hit needs the debug info
# inside the object file: /Z7 (Embedded) instead of /Zi (a shared .pdb per target, which sccache cannot cache).  CMP0141 + the variable
# must be set before project().  Executables and DLLs still get their .pdb: the linker's /DEBUG (added by CMake for Debug, set explicitly
# on SwgClient) writes it from the /Z7 data.  Release objects carry no debug info, so they are unaffected.
cmake_policy(SET CMP0141 NEW)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
option(SWG_USE_SCCACHE "Use sccache as compiler launcher when found (tools/bin/sccache or PATH)" ON)
if(SWG_USE_SCCACHE)
    # This checkout's own tools/bin/sccache first, then the tools\bin directory that Enter-DevEnv.ps1 uses (SWG_BIN: a git worktree has no
    # tools/bin of its own), then PATH.  Searched again at every configure (Build.ps1 configures every time), so installing or removing it
    # needs no -Clean.  Same order as Get-SwgSccache in Sccache-Env.ps1.  -DSWG_USE_SCCACHE=OFF builds without it.
    get_filename_component(_swg_root "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
    unset(SWG_SCCACHE CACHE)
    find_program(SWG_SCCACHE sccache
        HINTS "${_swg_root}/tools/bin/sccache" "$ENV{SWG_BIN}/sccache"
        NO_DEFAULT_PATH)
    if(NOT SWG_SCCACHE)
        find_program(SWG_SCCACHE sccache)
    endif()
    if(SWG_SCCACHE)
        message(STATUS "sccache: ${SWG_SCCACHE}")
        set(CMAKE_C_COMPILER_LAUNCHER "${SWG_SCCACHE}")
        set(CMAKE_CXX_COMPILER_LAUNCHER "${SWG_SCCACHE}")
    endif()
endif()
project(SwgPreCU LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The original client is a 32-bit (x86) binary; this tree builds the x64 port (docs/x64.md).  cmake/SwgArch.cmake derives SWG_ARCH from the compiler
# and refuses a preset that does not match it.  The x86 presets remain for hlslHelper.exe only (scripts\build\Build-HlslHelper.ps1).
if(NOT MSVC)
    message(FATAL_ERROR "SwgPreCU requires MSVC (x86 or x64). Run scripts\\setup\\Enter-DevEnv.ps1 first.")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/SwgArch.cmake")

# Static CRT (/MT, /MTd): exe and plugin DLL run without the VC redistributable. Each module carries its own CRT copy;
# the plugin ABI (GraphicsApi.h) passes no CRT-owned objects across the boundary.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(SWG_BUILD_TESTS "Build and register tests (ctest)" ON)
# Where the things outside the repository are, defined ONCE: the user's game installation (SWG_CLIENT_DIR, optional for the build) and the
# Python of the tests (SWG_PYTHON).  See cmake/SwgInstall.cmake.  Read before the first directory is added.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/SwgInstall.cmake")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# /W4 for the targets that call it (the other libraries set their own flags).
function(swg_target_warnings target)
    target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endfunction()

# The Vulkan renderer choice ([ClientImprovements] renderer=vulkan: the Direct3D 9 plugin on DXVK's library instead of the system's Direct3D 9, see
# src/client/graphics/Direct3d9/Direct3d9Renderer.cpp).  SWG_VULKAN is ON by default.  It builds no Vulkan code:
# DXVK is loaded at run time from the directory dxvk beside the client executable (dxvk/d3d9.dll), where the build copies the vendored third_party/dxvk.
option(SWG_VULKAN "Build the Vulkan (DXVK) renderer choice (x64 only)" ON)

add_subdirectory(third_party/libjpeg-6b)       # IJG libjpeg 6b (swg_libjpeg6b), the JPEG encoder of the Direct3d9 plugin's screenShot (before src/client)
add_subdirectory(src/shared)
add_subdirectory(src/third_party/dpvs)            # swg_third_party_dpvs, the replacement for dpvs.dll in the x64 build (database part; before src/client)
add_subdirectory(src/shared/clientImprovements)   # the one exe-side reader of [ClientImprovements] (enabled, the keys, SWG_CLIENT_IMPROVEMENTS)
add_subdirectory(src/shared/fastAlters)           # the [ClientImprovements] fastAlters switch of the objects' alter paths (sharedObject links it)
add_subdirectory(src/shared/groundLoadWork)       # the [ClientImprovements] fastGroundLoad switch and workers of the shared libraries (sharedCollision links it)
add_subdirectory(src/shared/frameStutter)         # the "[stutter]" lines -- which step / loader took the time of a long frame (diagnostics, both paths)
add_subdirectory(src/shared/file/parallelLoading)   # the faster loading of the client's TreeFile ([ClientImprovements] parallelLoading); links swg_shared_file to it
add_subdirectory(src/shared/foundation)
add_subdirectory(src/shared/memory)               # MemoryManager counters / limit, the counting operator new, the debug heap checks
add_subdirectory(src/shared/runtimeProbe)         # the "[perf]" run time probe (frame time, process memory / handles / threads, object counts)
add_subdirectory(src/shared/boundedCaches)        # [ClientImprovements] boundedCaches, the long session memory growth fixes
add_subdirectory(src/shared/thread)             # sharedThread Thread / runThread / SetupSharedThread (after src/shared/foundation)
add_subdirectory(src/shared/residual)           # class pools, static strings, BoundConfigFile (after src/shared/foundation)
add_subdirectory(src/shared/sharedFile)          # swg_shared_file_bound, the sharedFile library that follows the original implementation (same class names as src/shared/file: never link both)
add_subdirectory(src/shared/random)
add_subdirectory(src/shared/math)
add_subdirectory(src/shared/collision)
add_subdirectory(src/shared/collision/fastCollision)   # the [ClientImprovements] fastCollision switch and the triangle tree of the mesh collision tests
add_subdirectory(src/shared/objectTemplate)
add_subdirectory(src/shared/game/objectTemplate)
add_subdirectory(src/shared/utility)
add_subdirectory(src/shared/utility/services)
add_subdirectory(src/shared/customization)
add_subdirectory(src/shared/container)
add_subdirectory(src/shared/object)
add_subdirectory(src/shared/collision/floor)     # after src/shared/object (Floor uses Object / Appearance)
add_subdirectory(src/shared/collision/world)     # CollisionWorld / CollisionProperty / SpatialDatabase / doors (after collision/floor + game/objectTemplate)
add_subdirectory(src/shared/pathfinding)
add_subdirectory(src/shared/customizationData)
add_subdirectory(src/shared/objectDynamics)   # Dynamics family, MovementTable, VehicleHoverDynamics (after src/shared/object + utility)
add_subdirectory(src/shared/network)
add_subdirectory(src/shared/unicode)
add_subdirectory(src/shared/localization)
add_subdirectory(src/shared/messageDispatch)
add_subdirectory(src/shared/network/connection)
add_subdirectory(src/shared/autoDelta)
add_subdirectory(src/shared/network/messages/chat)   # chat / persistent-message / chat-room / SUI messages (after network + autoDelta)
add_subdirectory(src/shared/skillSystem)        # after src/shared/unicode (GameDataText delegates to sharedUnicode)
add_subdirectory(src/shared/game/data)
add_subdirectory(src/shared/game/resource)       # resource class tree + Universe + crafting data
add_subdirectory(src/shared/game/player)       # after game/data, object, objectTemplate, skillSystem
add_subdirectory(src/shared/game/ship)         # ship chassis / component descriptor / slot ids (after utility, container, unicode, localization, objectTemplate, messageDispatch)
add_subdirectory(src/shared/game/space)        # space managers: nebula, turret, weapon, asteroid, hyperspace, attachment, targeting, ship dynamics (after src/shared/game/ship, object, game/objectTemplate, random)
add_subdirectory(src/shared/game/customization)
add_subdirectory(src/shared/game/packaging)
add_subdirectory(src/shared/game/draftSchematicGroup)   # DraftSchematicGroupManager (after utility, unicode, game/data)
add_subdirectory(src/client/game/customization)
add_subdirectory(src/shared/ioWin)
add_subdirectory(src/shared/inputMap)
add_subdirectory(src/shared/diagnostics)      # sharedDebug tools + remote debug connection
add_subdirectory(src/shared/log)              # sharedLog (needs src/shared/diagnostics, unicode, network)
add_subdirectory(src/shared/image)            # sharedImage (Image, TargaFormat, ImageFormatList, mipmaps; after src/shared/sharedFile and src/shared/diagnostics)
add_subdirectory(src/shared/commandLine)      # sharedFoundation CommandLine
add_subdirectory(src/shared/xml)              # sharedXml (XmlTreeNode / XmlTreeDocument / XmlTreeDocumentList; libxml2 injected)
add_subdirectory(src/shared/regex)            # SetupSharedRegex (PCRE allocator hooks)
add_subdirectory(src/shared/crashReport)      # ExceptionHandler + CrashReportInformation reader
add_subdirectory(src/client/bugReporting)     # SetupClientBugReporting / ToolBugReporting / ClientBugReporting / CrashReporterLauncher
add_subdirectory(src/shared/terrain/appearance)   # ProceduralTerrainAppearance(+Template, Chunk), TerrainAppearance, TerrainQuadTree, shared TerrainObject, SetupSharedTerrain (after src/shared/object, collision, math, diagnostics)
add_subdirectory(src/shared/commandParser)      # sharedCommandParser
add_subdirectory(src/shared/lotManager)         # LotManager, StructureFootprint, NoBuildNotification, LotManagerNotification (after src/shared/object, collision, math, utility, diagnostics)
add_subdirectory(src/client/game/command)       # clientGame command layer (queue, macros, AFK, chat log, alarms)
add_subdirectory(src/client)
add_subdirectory(src/tools/hlslHelper)           # the HLSL compiler helper (hlslHelper, an x86 exe that runs the D3DXCompileShader of the game installation's s207_r.dll for the x64 client) and its client library (after src/client: shader cache, assembler, graphics stand-ins)
add_subdirectory(src/client/game/loadingScreenPace)   # the loading screen's frames not paced by the frame rate limit ([ClientImprovements] fastLoadingScreen); game/core links it
add_subdirectory(src/client/game/fastGroundLoad)      # the work of a ground scene's loading ([ClientImprovements] fastGroundLoad); game/core links it
add_subdirectory(src/client/skeletalAnimation)
add_subdirectory(src/client/skeletalAnimation/mesh)  # after src/client (graphics core + shader)
add_subdirectory(src/client/skeletalAnimation/stateGraph)
add_subdirectory(src/client/directInput)
add_subdirectory(src/third_party/minimp3)    # the vendored MP3 decoder (CC0) of the Miles replacement back end
add_subdirectory(src/client/audio/backend)   # the Miles replacement back end (2D samples, streams, mixer, sinks); src/client/audio links it
add_subdirectory(src/client/audio)
add_subdirectory(src/client/game/crafting)    # ClientUniverse, ResourceIconManager, DraftSchematicManager/Info (after src/shared/game/resource)
add_subdirectory(src/client/game/crafting/bindings)   # ResourceIconBinding, the engine IconAssetProvider of ResourceIconManager (after src/client: objectSpecial, shader, graphics core)
add_subdirectory(src/client/game/manufacture)   # ManufactureSchematicObject, ClientManufactureSchematicSynchronizedUi, MessageQueueCraftFillSlot (after src/client, game/resource, game/packaging, customizationData, autoDelta)
add_subdirectory(src/client/game/datapad)     # PlanetMapManagerClient, QuestJournalManager, ClientRegionManager, ObjectAttributeManager, MoodManagerClient (after src/client)
add_subdirectory(src/client/game/shipComponent)   # client ship component data (after src/shared/game/ship)
add_subdirectory(src/client/environment)   # EnvironmentBlock(Manager), GroundEnvironment, planet / star data, CelestialObject
add_subdirectory(src/client/environment/sky)   # SkyBox / Star / GradientSky / CloudLayer / Celestial / Planet / SkyBox6Sided appearances (after src/client + environment)
add_subdirectory(src/client/game/music)    # GameMusicManager, PlayerMusicManager
add_subdirectory(src/client/water)   # WaterManager, ClientGlobalWaterManager2, ClientLocalWaterManager (after src/client graphics + shader)
add_subdirectory(src/client/flora)   # ClientRadialFloraManager and the radial flora managers (after src/shared/terrain/appearance + src/client/water)
add_subdirectory(src/client/particle/template)
add_subdirectory(src/client/particle/runtime)   # ParticleEmitter / ParticleEffectAppearance / Lightning / Swoosh runtime (after src/client, src/client/object)
add_subdirectory(src/client/object/dynamicMesh) # DynamicMeshAppearance and the plane split of a drawable (MeshSplitter), the pieces of a destroyed ship (after src/client)
add_subdirectory(src/client/animation)          # clientAnimation PlaybackScript framework
add_subdirectory(src/client/game/playback)      # clientGame playback action templates
add_subdirectory(src/client/skeletalAnimation/controller)   # Track / Transform / StateHierarchy controllers, notifications, modifiers (after stateGraph + src/client/animation)
add_subdirectory(src/client/skeletalAnimation/appearance)   # Skeleton, SkeletalAppearanceTemplate, SkeletalAppearance2 logic, CharacterLodManager (after controller + mesh)
add_subdirectory(src/client/game/combatPlayback) # ClientCombatPlaybackManager (after src/client/game/playback and src/client/skeletalAnimation/appearance: it tests for SkeletalAppearance2)
add_subdirectory(src/client/game/effect)        # ClientEffectTemplate(List), ClientEffect, ClientEffectManager, ClientEventManager (after src/client + src/client/particle/runtime)
add_subdirectory(src/client/game/dynamics)   # clientGame dynamics + dead reckoning (after src/shared/objectDynamics + src/client/audio)
add_subdirectory(src/client/game/ship)       # ShipObject client side (after game/dynamics, game/object, shipComponent, shared/game/space, environment)
add_subdirectory(src/client/game/commerce)   # AuctionManagerClient (+Data, Listener, History), ClientSecureTradeManager, shared AuctionManager::separateLocation (after src/shared/network, localization, messageDispatch, object, diagnostics)
add_subdirectory(src/client/game/community)  # community managers, MatchMakingId/Result, ProsePackageManagerClient (after src/shared/network, utility, utility/services, game/packaging, math)
add_subdirectory(src/client/game/residual)    # Species, InputActivityManager, ClientHeadTracking, SunTrackingObject, GameAnimationMessageCallback, DroidProgramSizeManager, PreloadedAssetManager, OverheadMap (after src/shared/object, container, ioWin, utility/services, network, diagnostics)
add_subdirectory(src/client/game/structure)  # ClientInstallationSynchronizedUi, FactoryObject, BattlefieldMarkerObject, TurretObject (after src/client)
add_subdirectory(src/client/game/objectSocial)  # GroupObject, GuildObject, ClientMissionObject
add_subdirectory(src/client/game/gameNetwork)   # GameNetwork hub + connection handlers
add_subdirectory(src/client/game/spaceManagers)   # ShipWeaponGroupManager, MissileManager, ProjectileManager, ClientAsteroidManager, ShipTargetAppearanceManager, CollisionCallbacks, FormManagerClient, SpacePreloadedAssetManager (after game/ship, gameNetwork, music, effect, command, shared/game/player + space)
add_subdirectory(src/client/cuiGame/text)   # CuiStringVariablesManager (prose %-variable expansion) + CuiStringGrammarManager (after src/shared/localization, src/client/ui, src/client/game/community)
add_subdirectory(src/client/game/resource)   # ResourceTypeManager (after game/crafting, game/datapad, game/command, cuiGame/text)
add_subdirectory(src/client/game/clientDataFile)   # ClientDataFile (.cdf), ClientDataTemplateList, GameLight (after src/client, audio, game/effect, game/dynamics, skeletalAnimation/appearance, shared/objectDynamics)
add_subdirectory(src/client/game/player)    # PlayerCreatureController, command C++ functions, camera binding, audio adapter (after game/camera, game/command, game/object, client/audio)
add_subdirectory(src/client/game/audio)    # AudioBindings (the audio seams of particle / clientDataFile / dynamics / datapad / ship; after game/player, particle/runtime, game/clientDataFile, game/dynamics, game/datapad, game/ship)
add_subdirectory(src/client/game/music/performance)   # PlayerMusicManager::Musician / ParticleSystem and the band logic (after game/music, game/object, game/player, particle/runtime, skeletalAnimation/appearance, graphics/renderWorld)
add_subdirectory(src/client/game/combat)    # runtime combat playback actions (animation, particles, lightning, sword throw, hardpoint target, temporary attached object, fire projectile) and the ground projectiles (after game/player, game/playback, game/effect, game/object, game/dynamics, particle/runtime)
add_subdirectory(src/client/swgUserInterface/chat)   # CuiChatManager / CuiChatParser / CuiSpatialChatManager / CuiChatFormatter, chat window tabs, command line dispatch (after src/client, game/community, game/datapad, game/command, shared/game/data)
add_subdirectory(src/client/cuiGame/managers)   # CuiSystemMessageManager, CuiSkillManager, CuiPoiManager and the other network facing CUI managers (after cuiGame/text, swgUserInterface/chat, game/crafting, game/commerce, shared/skillSystem, shared/game/data)
add_subdirectory(src/client/swgUserInterface/character)   # SwgCuiCharacterSheet, SwgCuiSkills2 (pages), CuiDeleteSkillConfirmation, SwgCuiExpMonitor(Box) (after cuiGame/managers, userInterface, uiData, uiMenu)
add_subdirectory(src/client/cuiGame/icons)   # CuiDragInfo, CuiIconManager (+Callback, ObjectProperties, Host/Viewer seams)
add_subdirectory(src/client/swgUserInterface/containers/providers)   # SwgCuiContainerProvider family, SwgCuiInventoryContainerFilter
add_subdirectory(src/client/swgUserInterface/combatHud)   # SwgCuiTargets / SwgCuiAllTargets(Ground) / SwgCuiCombatQueue / SwgCuiIncap / SwgCuiSystemMessage / SwgCuiNetStatus (after swgUserInterface/hud + login, game/command, game/object, game/community, cuiGame/managers)
add_subdirectory(src/client/cuiGame/overlays)   # CuiObjectTextManager (names over heads), CuiChatBubbleManager, CuiSocialsManager / CuiSocialsParser, CuiAnimationManager, CuiConsent, CuiUtils (after src/client/ui, userInterface, cuiGame/text, shared/game/data, shared/commandParser)
add_subdirectory(src/client/cuiGame/sui)   # CuiDataDrivenPageManager / CuiDataDrivenPage / CuiDataDrivenPageListener, the server driven (SUI) pages (after cuiGame/managers, swgUserInterface/hud, game/commerce, game/community, shared/game/packaging, shared/network/messages/chat)
add_subdirectory(src/client/cuiGame/dialogs)   # CuiBackdrop, CuiColorPicker, CuiKeypad, CuiHueObject, CuiTransfer, CuiTransition, CuiInputBox / CuiSetName, CuiNotepad, CuiMoney, CuiConversationMenu (after cuiGame/managers, game/object, userInterface, uiData, uiMenu)
add_subdirectory(src/client/swgUserInterface/toolbar)   # HUD toolbar, button bar, buff window (CuiModifierManager), window managers, hotkey actions, UIVolumePage
add_subdirectory(src/client/swgUserInterface/trade)   # SwgCuiTrade (+Panel), SwgCuiContainerProviderTrade, SwgCuiResourceSplitter (after swgUserInterface/containers/providers, cuiGame/icons + managers + overlays, game/commerce + command + structure)
add_subdirectory(src/client/swgUserInterface/travel)   # SwgCuiTicketPurchase (travel terminal), SwgCuiTravelSetup (WS_TicketPurchase + PopupHelp registrations, popup help seams) (after swgUserInterface/toolbar + hud, cuiGame/managers, shared/game/data, shared/network/messages/world)
add_subdirectory(src/client/swgUserInterface/inventory)   # SwgCuiInventory / SwgCuiInventoryContainer (Icons, Details, details table model) / SwgCuiAttachmentList (after containers/providers, cuiGame/icons, cuiGame/managers, game/world, game/gameNetwork, game/objectSocial)
add_subdirectory(src/client/swgUserInterface/crafting)   # SwgCuiCraftDraft / SwgCuiCraftAssembly (filters) / SwgCuiCraftAssemblyDialogOption / SwgCuiContainerProviderDraft (after swgUserInterface/inventory, containers/providers, game/crafting, game/manufacture, cuiGame/managers)
add_subdirectory(src/client/swgUserInterface/examine)   # SwgCuiExamine / SwgCuiInventoryInfo / SwgCuiInventoryEquipment + the examine text (after cuiGame/icons, cuiGame/managers, game/datapad, game/crafting, game/commerce)
add_subdirectory(src/client/swgUserInterface/craftingResult)   # SwgCuiCraftExperiment (+Attrib) / SwgCuiCraftCustomize / SwgCuiCraftOption / SwgCuiCraftSummary + CraftResultHost seams (after swgUserInterface/examine, cuiGame/overlays, cuiGame/managers, game/crafting, game/manufacture)
add_subdirectory(src/client/game/snapshot)   # WorldSnapshot (.ws + buildout, real building / cell creation), ClientInteriorLayoutManager, PortalProperty cell object hooks (after src/client, src/shared/utility/services)
add_subdirectory(src/client/terrain/appearance)   # ClientProceduralTerrainAppearance proper (LevelOfDetail, appearance, ClientChunk, template; after src/shared/terrain/appearance and src/client)
add_subdirectory(src/client/terrain/space)   # ClientSpaceTerrainAppearance(Template) + SpaceEnvironment, the terrain of the space zones (after shared/terrain/appearance, client/object, environment + sky, renderWorld)
add_subdirectory(src/client/terrain/wiring)   # SetupClientTerrain, the collaborators (flora / water / environment), the water objects, TerrainWiring (linked into SwgClient through swg_client_game_core)
add_subdirectory(src/client/game/structure/placement)   # StructurePlacementCamera (the overhead placement camera; after game/camera, graphics/renderWorld, objectSpecial, terrain + terrain/appearance, shared/lotManager)
add_subdirectory(src/client/game/combatVisuals)   # combat visuals: CombatSpecialMoveVisualData, Bloom, lightsabers, FadingTextAppearance, fly text (after src/shared/foundation, src/shared/file, src/client)
add_subdirectory(src/client/game/mount)      # SaddleManager (tables + mount dressing), RiderSpineTransformModifier, WanderController (after src/client/game/object, skeletalAnimation/appearance + controller, graphics/renderWorld, shared/game/data, shared/diagnostics)
add_subdirectory(src/client/game/vehicle)    # VehicleHoverDynamicsClient, the hover terrain probes and their binding (after game/mount, game/clientDataFile, game/player, particle/runtime, shared/terrain/appearance, shared/collision)
add_subdirectory(src/client/game/spaceVisuals)   # NebulaManagerClient (+ClientNebula, NebulaVisualQuad, NebulaShellShaderPrimitive), DustAppearance, ZoneMapObject (after game/ship, game/effect, game/camera, game/world, particle/runtime, directInput, shared/game/space)
add_subdirectory(src/client/game/spaceControl)   # ship controllers (ShipController / RemoteShipController / PlayerShipController / PlayerShipTurretController), cockpit / turret / fly-by cameras, hyperspace stages, space targeting and death, ship hit / power effects, droid program sizes (after game/ship, game/player, game/gameNetwork, game/effect, game/command, shared/game/player)
add_subdirectory(src/client/game/spaceManagers/spaceCombat)   # the space branches of the scene receiver (SpaceSceneReceiver), Missile, Countermeasure, ShipProjectile, SpaceDeath and the SpaceManagersExternals bindings (after game/spaceControl, spaceVisuals, combat, core)
add_subdirectory(src/client/game/combatPlayback/turret)   # the FireTurret playback action's object part (FireTurretBinding; after game/playback, game/structure, game/object)
add_subdirectory(src/client/cuiWidgets3d)   # CuiWidget3dObjectViewer / ListViewer / Paperdoll, CuiGenericRenderer, CuiObjectDataSource, CuiInventoryState (after userInterface, ui, graphics, renderWorld, objectSpecial, game/object, game/manufacture, skeletalAnimation/appearance)
add_subdirectory(src/client/cuiWidgets/groundRadar)   # CuiWidgetGroundRadar (the HUD radar widget, its loader tag and engine seams; after src/client, game/object, terrain)
add_subdirectory(src/client/swgUserInterface/radar)   # SwgCuiGroundRadar + BlipPane + WaypointPane (after cuiWidgets/groundRadar, swgUserInterface/hud, game/objectSocial, game/community, cuiGame/text)
add_subdirectory(src/client/swgUserInterface/mission)   # SwgCuiMissionBrowser (+TableModel), SwgCuiMissionDetails, CuiMissionManager, mission messages (after swgUserInterface/character, cuiGame/overlays, game/objectSocial, game/gameNetwork, userInterface, uiData, uiMenu)
add_subdirectory(src/client/swgUserInterface/datapad)   # SwgCuiDataStorage, SwgCuiPlanetMap, SwgCuiLocations, SwgCuiWaypointMonitor(Box), SwgCuiQuestJournal (after game/datapad, swgUserInterface/containers/providers, cuiGame/managers, userInterface, uiData, uiMenu)
add_subdirectory(src/client/swgUserInterface/social)   # SwgCuiPersistentMessageBrowser / Composer, SwgCuiGroup, SwgCuiGroupLootLottery, SocialHost (after swgUserInterface/radar, hud, chat, containers/providers, cuiGame/managers + overlays, game/objectSocial + core + object)
add_subdirectory(src/client/cuiGame/settings)   # ConfigClientUserInterface, CuiPreferences, CuiSettings (CuiSettingsExternals seams; after userInterface, ui, game/core, game/object, directInput, graphics core, shared/utility/services)
add_subdirectory(src/client/cuiGame/chat)   # CuiInstantMessageManager (tells, retell, reply, AFK auto response), CuiChatRoomManagerListener, the instant message StringIds and UI sound names; CuiChatRoomManager (room tree, enter / leave / create / destroy, invites, bans, moderators, room messages), CuiChatRoomDataNode, CuiChatAvatarId + the CuiChatHost room bindings (after swgUserInterface/chat, cuiGame/text + managers + settings, game/command + ship, game/core, shared/network/messages/chat)
add_subdirectory(src/client/cuiGame/service)   # CuiCSManagerListener (customer service answers), CuiKnowledgeBaseManager, the category archive + CuiServiceBindings (production Host of CustomerServiceManager; after game/community + commerce, cuiGame/managers + chat + text + overlays + settings, game/core)
add_subdirectory(src/client/swgUserInterface/chat/screens)   # SwgCuiChatRooms (Create / Who / Ban / Invite), SwgCuiChatWindow::TabEditor, SwgCuiCommandParserChatRoom / SwgCuiCommandParserUI, CuiConsoleHelper + SwgCuiChatScreensSetup (after swgUserInterface/chat + hud, cuiGame/chat + settings + managers + overlays, game/camera, uiData, shared/game/packaging)
add_subdirectory(src/client/swgUserInterface/options)   # SwgCuiOpt (the options window), SwgCuiOptBase, the eleven panes, SwgCuiOptSetup (after cuiGame/settings)
add_subdirectory(src/client/swgUserInterface/login/creation)   # character creation flow: SwgCuiAvatarCreationHelper, SwgCuiAvatarSetupProf / Location2 / Summary, SwgCuiBiographyEdit (after swgUserInterface/login + toolbar)
add_subdirectory(src/client/cuiGame/commerce)   # CuiAuctionManager (vendor / auction start, retrieve, withdraw, sell) (after game/commerce, cuiGame/managers + text, userInterface)
add_subdirectory(src/client/swgUserInterface/auction)   # SwgCuiAuctionListBase / SwgCuiAuctionList / SwgCuiAuctionFilter / SwgCuiAuctionPaneTableModel (after cuiGame/commerce + dialogs + overlays, uiData, uiMenu)
add_subdirectory(src/client/swgUserInterface/structure)   # SwgCuiStructurePlacement, SwgCuiPermissionList, SwgCuiStructureHost / Setup / Bindings (after game/structure + placement, swgUserInterface/toolbar + hud, cuiGame/managers + dialogs)
add_subdirectory(src/client/swgUserInterface/controls)   # SwgCuiControlsMenu, CuiControlsMenuBindEntry, CuiKeymap (after swgUserInterface/options, cuiGame/settings, game/camera, userInterface, hud)
add_subdirectory(src/client/swgUserInterface/command)   # SwgCuiCommandBrowser, SwgCuiNewMacro, CommandSetup (after swgUserInterface/controls + toolbar, cuiGame/icons + managers + overlays, game/command)
add_subdirectory(src/client/game/imageDesigner)   # ClientImageDesignerManager + CustomizationManager::MorphParameter (after game/object, game/snapshot, shared/game/customization, shared/customizationData)
add_subdirectory(src/client/swgUserInterface/imageDesigner)   # SwgCuiImageDesignerDesigner / SwgCuiImageDesignerRecipient, the image designer message transceivers, host seam and base class stand-in (after game/imageDesigner, containers/providers, cuiGame/managers + overlays + dialogs, game/community)
add_subdirectory(src/client/swgUserInterface/community)   # SwgCuiCommunity (window) + Personal / History / Character / Search / Friend / Ignore pages, WhoManager, SwgCuiCommunityHost, CommunityManagerBinding (after swgUserInterface/character + social + toolbar + hud + auction, cuiGame/managers + overlays, game/community + object + core + command + gameNetwork + world)
add_subdirectory(src/client/cuiGame/combat)   # CuiCombatManager (combat spam, con colour, intended target, peace / duel), FlyTextRenderer (FadingTextAppearance::render) and the production bindings (after swgUserInterface/combatHud + radar + hud, cuiGame/overlays + text, game/combatVisuals + core + command, graphics/core/render, skeletalAnimation/appearance)
# the combat pane of the options window (SwgCuiOptCombat) edits CuiCombatManager's damage over head values
# swgUserInterface/options is added before cuiGame/combat, so the link is made here
target_link_libraries(swg_client_cui_options PUBLIC swg_client_cui_combat)
# the image designer's host answers the combat test (CuiCombatManager) and the doll's detail level (SkeletalAppearance2) itself; cuiGame/combat is added after
# swgUserInterface/imageDesigner, so the link is made here
target_link_libraries(swg_client_swgcui_image_designer PUBLIC swg_client_cui_combat swg_client_skeletal_appearance)
add_subdirectory(src/client/swgUserInterface/service)   # SwgCuiService (TicketList, AddComment, KnownIssues, KnowledgeBase, HowToSearch), SwgCuiTicketSubmission (NewTicket, Instructions), SwgCuiHarassmentReport / Message, SwgCuiHolocron, ServiceHost (after cuiGame/service + text + overlays, game/community + command, userInterface, uiData, uiMenu)
add_subdirectory(src/client/swgUserInterface/resource)   # SwgCuiSurvey, CuiSurveyManager, CuiResourceManager, SwgCuiResourceExtraction (Hopper, Quantity, SetResource, table models), SwgCuiResourceSetup (after swgUserInterface/crafting + craftingResult + toolbar + hud, cuiWidgets3d, cuiWidgets/groundRadar, cuiGame/managers + dialogs + icons, game/structure + resource + crafting)
add_subdirectory(src/client/swgUserInterface/misc)   # SwgCuiNews, SwgCuiIMEIndicator and their registrations (after userInterface, ui, uiData; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/misc/droidCommand)   # SwgCuiDroidCommand (WS_DroidCommand) + its helper unit, host seam and registration (after userInterface, toolbar, cuiGame/dialogs, game/object + datapad + residual + core, containers/providers; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/chat/ship)   # SwgCuiCommandParserShip + SwgCuiCommandParserShipWeaponGroup (after swgUserInterface/chat, game/ship, game/spaceManagers, game/spaceControl)
add_subdirectory(src/client/swgUserInterface/space)   # SwgCuiShipView / ShipChoose / ShipComponentManagement / ShipComponentDetail / WeaponGroupAssignment + host seam and registration (after toolbar, travel, chat, cuiWidgets3d, cuiWidgets/groundRadar, cuiGame/settings + managers + dialogs; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/space/hud)   # the space HUD (SwgCuiHudSpace, its window manager / actions, ship reticle + arc gauges, missile count, SwgCuiStatusSpace, CuiShipInfo) + SpaceHud::Host (after toolbar, hud, cuiGame/overlays; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/space/navigation)   # SwgCuiHyperspaceMap (WS_HyperspaceMap), SwgCuiSpaceZoneMap (WS_SpaceZoneMap), SwgCuiCommandParserNebula, SwgCuiSpaceNavigationSetup (after game/spaceVisuals + spaceControl, cuiWidgets3d, swgUserInterface/chat + datapad + hud, cuiGame/settings + managers + overlays; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/space/radarGroup)   # the space radar (planar / spherical radars and blip panes), SwgCuiSpaceGroup, SwgCuiSpaceFlyOutPage, SwgCuiSpaceGroupLaunch + GroupSpaceLaunch (GroupManager's second invitation), SwgCuiSpaceAssignPlayerFormation, SwgCuiSpaceConversation and their registration (after droidCommand, swgUserInterface/radar + travel, cuiGame/settings + overlays + text, game/ship + spaceControl + player + gameNetwork; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/space/allTargets)   # SwgCuiAllTargetsSpace, the target screen of the space HUD (after combatHud, space/hud, game/ship + spaceControl + spaceManagers, cuiGame/settings + text + overlays; before swgUserInterface/core)
add_subdirectory(src/client/swgUserInterface/core)   # SwgCuiManager / SwgCuiMediatorFactorySetup / SwgCuiHudFactory / SwgCuiGameMenu / CuiMessageQueueManager / CuiLoadingPicker + the game bindings (after every swgUserInterface screen library, cuiGame/icons + overlays, game/core)
add_subdirectory(src/client/cuiWidgets3d/bindings)   # the 3D object widgets bound to the screens' viewer interfaces and the icon / provider / core host seams (after swgUserInterface/core and containers/providers)
add_subdirectory(src/client/game/player/bindings)   # PlayerMessageBindings: the receivers of PlayerCreatureController::handleMessage bound to the managers (after swgUserInterface/core + toolbar, game/player + commerce + crafting + datapad, cuiGame/managers + overlays)
# The callback manager seams of TangibleObject have one owner, cuiGame/hosts ChatPrefsHooks.
add_subdirectory(src/client/cuiGame/hosts)   # ClientScreenHosts (production hosts of the game screens), RadialMenuRanges, GameObjectTypeNames (after every screen library and swgUserInterface/core)
add_subdirectory(src/game/client/application/SwgClient)
add_subdirectory(src/game/client/application/SwgClientSetup)   # SwgClientSetup_r.exe, the options editor / launcher (the replacement for SWGEmu_Setup.exe)
# The Vulkan renderer is DXVK's d3d9.dll, vendored in third_party/dxvk (version and checksums in its README.md).  The plugin loads it from dxvk\d3d9.dll
# beside SwgClient_r.exe, so the build copies it there together with its licence.  Copied again whenever the vendored file changes.
if(SWG_VULKAN AND SWG_ARCH STREQUAL "x64")
    set(SWG_DXVK_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dxvk")
    set(SWG_DXVK_DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/dxvk")
    add_custom_target(swg_ship_dxvk ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${SWG_DXVK_DESTINATION}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SWG_DXVK_SOURCE}/d3d9.dll" "${SWG_DXVK_DESTINATION}/d3d9.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SWG_DXVK_SOURCE}/LICENSE" "${SWG_DXVK_DESTINATION}/LICENSE.txt"
        COMMENT "DXVK d3d9.dll (third_party/dxvk) into bin/dxvk" VERBATIM)
    add_dependencies(SwgClient swg_ship_dxvk)
endif()

# The tests (ctest).  -DSWG_BUILD_TESTS=OFF configures the product targets only.
if(SWG_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
