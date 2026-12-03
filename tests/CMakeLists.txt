# The tests, registered with CTest.  Every directory below holds the tests of one subject; the header of its own CMakeLists.txt lists
# and describes them.  Most directories need the libraries of the top-level build and define their tests only when those targets exist.
#
# Directories without a CMakeLists.txt hold support code that the tests of other directories include or compile, and define no targets:
#   common           NoErrorDialogs.cpp (below), ContextRegs.h, StubGraphicsApi.h, SwgTestPrecision.h
#   clientGraphics   GraphicsDiffSupport.h, a Gl_api table that records every call
#   datatable        TestSupport.h
#   gameData         SyntheticTables.h
#   graphics         the tracing Direct3D 9 mock (mock_d3d9.cpp and its headers)
#
# The tests need no file from outside the repository.  The few that can also read a game installation find it through SWG_CLIENT_DIR
# (cmake/SwgInstall.cmake) and skip that part when there is none.

# The no-dialog object: CRT asserts, abort and invalid parameter reports go to stderr and fail the test instead of opening an
# Abort/Retry/Ignore box.  swg_attach_no_error_dialogs (further down) adds it to the test executables and test DLLs of the directories
# that are added before its call; targets linked with /NODEFAULTLIB are skipped.
add_library(swg_test_no_error_dialogs OBJECT common/NoErrorDialogs.cpp)

add_subdirectory(assets)   # ConfigFile and TreeFile start-up on a synthetic client directory
add_subdirectory(network)
add_subdirectory(udpParity)
add_subdirectory(clientShader)
add_subdirectory(customizableShader)   # CustomizableShaderTemplate / CustomizableShader
add_subdirectory(textureRenderer)   # clientTextureRenderer core
add_subdirectory(blueprintTextureRenderer)   # the blueprint texture renderer
add_subdirectory(ui)
add_subdirectory(uiData)
add_subdirectory(uiMenu)
add_subdirectory(uiWidgets8)
add_subdirectory(math)
add_subdirectory(collision)
add_subdirectory(collisionFloor)
add_subdirectory(collisionWorld)
add_subdirectory(foundation)
add_subdirectory(objectTemplate)
add_subdirectory(utilityServices)
add_subdirectory(sharedGamePackaging)
add_subdirectory(skeletalAnimation)
add_subdirectory(particle)
add_subdirectory(particleRuntime)
add_subdirectory(skeletalAnimationMesh)
add_subdirectory(skeletalAnimationVariants)   # the animation variants (src/client/skeletalAnimation/animation)
add_subdirectory(stateGraph)
add_subdirectory(animationController)   # the animation controllers (src/client/skeletalAnimation/controller)
add_subdirectory(skeletalAppearance)   # the skeletal appearance (src/client/skeletalAnimation/appearance)
add_subdirectory(input)
add_subdirectory(audio)
add_subdirectory(object)
add_subdirectory(customizationData)
add_subdirectory(objectDynamics)
add_subdirectory(localization)
add_subdirectory(messageDispatch)
add_subdirectory(networkConnection)
add_subdirectory(playback)   # playback scripts
add_subdirectory(effect)   # client effects, event manager, combat playback manager
add_subdirectory(diagnostics)
add_subdirectory(log)
add_subdirectory(chatMessages)
add_subdirectory(clientObject)
add_subdirectory(objectSocial)   # GroupObject / GuildObject / ClientMissionObject
add_subdirectory(gameNetwork)   # GameNetwork hub and connection classes
add_subdirectory(manufactureSchematics)   # ManufactureSchematicObject / ClientManufactureSchematicSynchronizedUi / DraftSchematicGroupManager
add_subdirectory(worldMessages)
add_subdirectory(sharedFileBound)
add_subdirectory(commerce)
add_subdirectory(commerceManagers)   # AuctionManagerClient / ClientSecureTradeManager
add_subdirectory(communityManagers)   # CommunityManager / ClientTextManager / CustomerServiceManager / MatchMakingManager / ProsePackageManagerClient
add_subdirectory(clientGameResidual)   # the smaller clientGame classes (src/client/game/residual)
add_subdirectory(cuiText)   # CuiStringVariablesManager / CuiStringGrammarManager
add_subdirectory(cuiNetworkManagers)   # the network facing CUI managers (CuiSystemMessageManager, CuiPoiManager, ...)
add_subdirectory(cuiOverlays)   # CuiObjectTextManager / CuiChatBubbleManager / CuiSocialsManager / CuiUtils
add_subdirectory(shipObject)   # ShipObject
add_subdirectory(spaceVisuals)   # nebula quads, zone map, dust
add_subdirectory(spaceControl)   # ship controllers, cameras, targeting, effect managers
add_subdirectory(commandParser)
add_subdirectory(clientCommand)
add_subdirectory(playerControl)   # PlayerCreatureController, CommandCppFuncs, command queue network link, camera binding, audio adapter
add_subdirectory(mount)   # SaddleManager / RiderSpineTransformModifier / WanderController / client building, ship and weapon templates
add_subdirectory(mountLive)   # the mount / seat / rider transitions of CreatureObject, hover vehicle dynamics and probes
add_subdirectory(world)   # Game, Scene / NetworkScene / GroundScene (src/client/game/core)
add_subdirectory(w8_23)   # walk with collision (CollisionResolve / Contact3d / CollisionSlide, ClientCollisionProperty)
add_subdirectory(w16_05)   # collision against oriented shapes
add_subdirectory(w18_05)   # the swept collision tests, the contacts and the 24-bit precision of the collision code
add_subdirectory(w19_04)   # the consent windows, the group invitation window, the chat window senders
add_subdirectory(w20_03)   # the PlayerObject profile functions (biography, badges, flags, title, languages, quests, draft schematics, experience)
add_subdirectory(w9_01)   # GameNetwork as the only client transport: the connections over loopback, the controller payload bridge, the GroundScene receiver branches
add_subdirectory(w9_02)   # controller message dispatch and creature movement
add_subdirectory(structure)   # client structure classes (sync ui, factory, marker, turret), lot manager, footprints
add_subdirectory(skyRender)   # sky appearances (src/client/environment/sky)
add_subdirectory(clientDataFile)   # ClientDataFile (.cdf)
add_subdirectory(image)   # sharedImage
add_subdirectory(commandLine)   # CommandLine
add_subdirectory(xml)   # sharedXml / sharedRegex
add_subdirectory(bugReporting)   # bug / crash reporting
add_subdirectory(snapshot)   # WorldSnapshot / ClientInteriorLayoutManager
add_subdirectory(environment)   # environment and music
add_subdirectory(performance)   # entertainer music: the player performance (Musician, ParticleSystem, the band logic of PlayerMusicManager)
add_subdirectory(setup)   # the setup program (SwgClientSetup)
add_subdirectory(objectSpecial)   # special appearances / objects / shadows
add_subdirectory(sweepShared)   # sharedThread, class pools, static strings, BoundConfigFile
add_subdirectory(cuiCore)   # CuiMediator / CuiMediatorFactory / CuiManagerManager / CuiIoWin state / CuiMessageBox registry / CuiLoadingManager / CuiSoundManager
add_subdirectory(cuiRuntime)   # the CUI runtime (MouseCursor)
add_subdirectory(w10i_04)   # CUI login as the default start-up path
add_subdirectory(w10j_04)   # crash capture and exit diagnostics
add_subdirectory(swgCuiChat)   # CuiChatManager / CuiChatParser / CuiSpatialChatManager / CuiChatFormatter / chat window tabs
add_subdirectory(cuiChatRooms)   # CuiChatRoomManager / CuiChatRoomDataNode / CuiChatAvatarId
add_subdirectory(cuiIcons)   # CuiDragInfo / CuiIconManager
add_subdirectory(containerProviders)   # SwgCuiContainerProvider family
add_subdirectory(toolbar)   # toolbar / button bar / buff window / window manager
add_subdirectory(swgCuiLogin)   # SwgCui login / character select
add_subdirectory(swgCuiCharacter)   # character sheet / skills / experience monitor
add_subdirectory(cuiSuiDialogs)   # SUI pages, generic dialogs and the conversation menu
add_subdirectory(swgCuiMission)   # CuiMissionManager / SwgCuiMissionBrowser (+TableModel) / SwgCuiMissionDetails
add_subdirectory(swgCuiDatapad)   # datapad / planet map / waypoint monitor / locations / quest journal
add_subdirectory(hudGroundChat)   # ground HUD shell, status bars, chat window, command parser default
add_subdirectory(hud)   # CuiWorkspace / CuiMenuInfoHelper / CuiRadialMenuManager
add_subdirectory(groundHud)   # CuiActionManager, the ground HUD window manager / actions / bindings
add_subdirectory(gameMenuKeys)   # the game menu and the window key routes
add_subdirectory(uiEffectors)   # the UI effector classes, UIManager's effector list, the permanent game workspace
add_subdirectory(groundRadar)   # CuiWidgetGroundRadar / SwgCuiGroundRadar (BlipPane, WaypointPane)
add_subdirectory(combatVisuals)   # combat visuals
add_subdirectory(combatHud)   # combat HUD (targets, all targets, combat queue, incap, system message, net status)
add_subdirectory(cuiCombat)   # combat spam / con colour / target finder / fly text / reticle
add_subdirectory(swgCuiTrade)   # secure trade window, trade container provider, resource splitter
add_subdirectory(swgCuiAuction)   # bazaar browse (CuiAuctionManager, list base / list / filter / pane table model)
add_subdirectory(swgCuiAuctionList)   # bazaar list pane / list view / type tree builder (after swgCuiAuction: uses its support header)
add_subdirectory(swgCuiAuctionTransactions)   # bid / buy / details / sell / vendor windows, the structure placement camera mapping and window, the permission list
add_subdirectory(structurePlacementLive)   # placing structures: EnterStructurePlacementModeMessage, SwgCuiStructurePlacement with the StructurePlacementCamera
add_subdirectory(inventory)   # inventory screens (SwgCuiInventory, container, icons, details, details table model, attachment list)
add_subdirectory(crafting)   # crafting draft / assembly pages
add_subdirectory(examine)   # examine screens (SwgCuiExamine, SwgCuiInventoryInfo, SwgCuiInventoryEquipment)
add_subdirectory(swgcuiCore)   # SwgCuiManager / SwgCuiMediatorFactorySetup / SwgCuiHudFactory / SwgCuiGameMenu / CuiMessageQueueManager / CuiLoadingPicker
add_subdirectory(chatSystem)   # tells (CuiInstantMessageManager), the chat room manager listener, the instant message StringIds and UI sound names
add_subdirectory(swgCuiCreation)   # character creation flow (helper, profession / location / summary screens, biography editor)
add_subdirectory(swgCuiCustomization)   # species / appearance customization screens (SwgCuiAvatarCreation, SwgCuiAvatarCustomizationBase, SwgCuiAvatarCustomize2)
add_subdirectory(social)   # mail browser / composer, group window, group loot lottery
add_subdirectory(craftingResult)   # crafting experiment / customize / option / summary
add_subdirectory(w9_10)   # CuiCraftManager + ResourceTypeManager
add_subdirectory(swgCuiOptions)   # ConfigClientUserInterface / CuiPreferences / CuiSettings and the options screens
add_subdirectory(swgCuiTravel)   # travel terminal window (SwgCuiTicketPurchase), popup help (CuiPopupHelp), SwgCuiTravelSetup
add_subdirectory(swgCuiChatScreens)   # chat room screens, /chatRoom and /ui parsers, tab editor, console helper
add_subdirectory(abstractFile)   # the shared AbstractFile class and the chat parser hooks
add_subdirectory(swgCuiControls)   # key mapping window, command browser, macro editor
add_subdirectory(customerService)   # customer service listener, knowledge base manager, category archive, production Host
add_subdirectory(imageDesigner)   # image designer (ClientImageDesignerManager, MorphParameter, SwgCuiImageDesignerDesigner / Recipient)
add_subdirectory(swgCuiCommunity)   # community window (SwgCuiCommunity and its six pages, WhoManager, the player callback bindings)
add_subdirectory(serviceScreens)   # help screens (SwgCuiService + pages, SwgCuiTicketSubmission, SwgCuiHarassmentReport / Message, SwgCuiHolocron)
add_subdirectory(swgCuiResource)   # survey window, CuiSurveyManager, CuiResourceManager, the harvester pages (extraction, hopper, quantity, set resource) and their table models
add_subdirectory(screenHosts)   # production hosts of the game screens (ClientScreenHosts), RadialMenuRanges, GameObjectTypeNames, the remaining mediators
add_subdirectory(w10j_03)   # PlayerObject change callbacks
add_subdirectory(targeting)   # targeting and the radial menu (label table, object projection, ObjectMenuRequest, radial menu host)
add_subdirectory(w10j_01)   # ground input, movement and the chat window's Enter key
add_subdirectory(w11_02)   # the inventory code (ContainerInterface transfers, CuiInventoryManager equip / unequip / pickup / drop, CuiDragManager)
add_subdirectory(w12_02)   # combat playback actions, ground projectiles, client effect messages, animation message events, blob shadows
add_subdirectory(w13_06)   # visible shadows
add_subdirectory(w12_04)   # the world overlays (CuiTextManager, fly text, the target bracket seams)
add_subdirectory(w13_04)   # running structures and harvesters
add_subdirectory(w13_01)   # entering buildings: the cell permission
add_subdirectory(uiTreeView)   # UITreeView / UITreeViewStyle / DataNode, the UIDeformer classes
add_subdirectory(w16_03)   # UI library classes and render paths: UIEllipse, UIProgressbar(+Style), UIBoundaryPolygon and others
add_subdirectory(w14_01)   # the crafting session: the server messages, the production crafting host, the draft schematic text builders
add_subdirectory(w14_04)   # music and UI sounds
add_subdirectory(w15c_02)   # world and object wiring
add_subdirectory(w14_02)   # crafting stations, tools and results
add_subdirectory(w15c_01)   # chat and CUI manager wiring
add_subdirectory(w15c_03)   # build flags, defaults, cleanup
add_subdirectory(w16_01)   # UI drag and drop end to end
add_subdirectory(droidCommand)   # the droid command screen (SwgCuiDroidCommand)
add_subdirectory(shipManagement)   # the ship management screens (SwgCuiShipView / ShipChoose / WeaponGroupAssignment / ShipComponentDetail / ShipComponentManagement), the "/ship" parsers and the production host
add_subdirectory(w17_01)   # the start-up wiring: the managers the scene drives, the hosts and hooks the start-up installs
add_subdirectory(w17_02)   # the combat flow
add_subdirectory(w17_03)   # crafting and resources connected end to end
add_subdirectory(w17_07)   # the message routing audit
add_subdirectory(w17_06)   # travel, structure and entertainer flows
add_subdirectory(w17_04)   # missions, groups, mail and waypoints connected end to end
add_subdirectory(w17_05)   # commerce end to end: secure trade, bazaar, vendors, bank
add_subdirectory(w18_01)   # the chat window: callbacks and receivers, tab drag, popup menu, settings
add_subdirectory(w18_02)   # the client command functions and the NPC conversation
add_subdirectory(w18_03)   # the datapad locations, radar tooltips
add_subdirectory(w18_04)   # world remainders: the terrain layer property of an object, the client path, banners and flags, the CuiManager update steps
add_subdirectory(w19_01)   # asynchronous loading and preloading
add_subdirectory(w20_01)   # combat visuals: the ground combat playback actions
add_subdirectory(w20_02)   # the animation template writers, ui factories and garbageCollect
add_subdirectory(w20_04)   # terrain, water and environment
add_subdirectory(w21_01)   # the single player scene
add_subdirectory(w21_02)   # UI and CUI remainders: the NetworkStatusManager listener of CuiManager, CuiManager::playUiEffect, the CuiManagerManager steps
add_subdirectory(w21_03)   # missions and the image designer
add_subdirectory(w21_04)   # engine core: the TCP transport, MultiShape / Triangle3d / MultiFractal members, the CrashReportInformation lists
add_subdirectory(w22_01)   # memory: Game's memory limit collection, the MemoryManager counters, the reference counts of MeshGeneratorTemplate
add_subdirectory(w22_02)   # the client's profile root
add_subdirectory(w22_final)   # Texture reference counts
add_subdirectory(w23_02)   # the space HUD core (SwgCuiHudSpace, the ship reticle and its arc gauges, the missile counter, the ship info)
add_subdirectory(w23_06)   # space combat: the space branches of the scene receiver, Missile, Countermeasure, ShipProjectile, SpaceDeath
add_subdirectory(w23_05)   # navigation and the cockpit: the hyperspace stages, the space command functions
add_subdirectory(w23_03)   # the space radar and group windows
add_subdirectory(w24_03)   # the particle description classes
add_subdirectory(w25_02)   # command abbreviations in the chat window
add_subdirectory(w25_04)   # vehicles: the hover vehicle dynamics, the condition of a vehicle in the status window
add_subdirectory(w25_03)   # the 3D object icons of the datapad and of containers
add_subdirectory(w25_05)   # the machine options of a profile root
add_subdirectory(w26_05)   # the ticket terminal's interplanetary purchase
add_subdirectory(w26_03)   # a click on nothing clears the target; the camera collides with the terrain
add_subdirectory(w26_02)   # the UI clock's pacing
add_subdirectory(w26_07)   # the run time probe; the attribute requests of a large datapad
add_subdirectory(w29_01)   # the space messages of a Core3 server
add_subdirectory(golden)   # the x87 routines (inline assembly on x86, ml64 on x64) and the setup program's memory figures
add_subdirectory(networkWire)   # the wire type guards of the network code
add_subdirectory(x87Precision)   # the x87 control word on x64, a software word
add_subdirectory(sharedLibraries)   # the shared libraries on x64: PathSearch
add_subdirectory(audioBackend)   # the Miles replacement back end (src/client/audio/backend)

function(swg_attach_no_error_dialogs dir)
    get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(t IN LISTS targets)
        get_target_property(type ${t} TYPE)
        if(type STREQUAL "EXECUTABLE" OR type STREQUAL "SHARED_LIBRARY" OR type STREQUAL "MODULE_LIBRARY")
            get_target_property(opts ${t} LINK_OPTIONS)
            if(NOT "${opts}" MATCHES "NODEFAULTLIB")
                target_sources(${t} PRIVATE $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
            endif()
        endif()
    endforeach()
    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(sub IN LISTS subdirs)
        swg_attach_no_error_dialogs("${sub}")
    endforeach()
endfunction()
# The call covers the directories added above it.  The directories added below it do not get the object.
add_subdirectory(houseCollision)   # the statics inside a player house: the IsPlayerHouseHook of the client
add_subdirectory(doorEffect)   # the door open / close effects: the PlayEffectHook of the client
add_subdirectory(uiScale)   # [ClientImprovements] uiScale: the reader, the conversions and the mouse
swg_attach_no_error_dialogs("${CMAKE_CURRENT_SOURCE_DIR}")

add_subdirectory(w26_06)   # the starting location window
add_subdirectory(w27_10)   # shuttle boarding
add_subdirectory(w27_09)   # robustness: the shared dbghelp lock, atomic live counters, a crash in a profiled region
add_subdirectory(w29_07)   # GroundScene's debug flags
add_subdirectory(w29_05)   # smaller space UI items
add_subdirectory(w29_03)   # the space weapon messages
add_subdirectory(w29_06)   # ConfigClientGame::getShowClientRegionChanges
add_subdirectory(w30_03)   # start-up install steps: PooledString, LocationManager and others
add_subdirectory(w29_02)   # ship destruction and debris: DynamicMeshAppearance, MeshSplitter, DynamicDebrisObject
add_subdirectory(w30_02)   # the space runtime bindings
add_subdirectory(w31_03)   # the Direct3D 9Ex device and the flip model presentation of recon_s207_r.dll
add_subdirectory(w31_05)   # the bounded caches and the memory census tools
add_subdirectory(w31_final)   # the shared [ClientImprovements] reader
add_subdirectory(w32_02)   # the Direct3D 9Ex device and display mode changes
add_subdirectory(w33_02)   # lower input latency: [ClientImprovements] maxFrameLatency
add_subdirectory(w31_01)   # smooth high frame rates with the original's real-time game behaviour
add_subdirectory(w33_06)   # per monitor DPI awareness: [ClientImprovements] dpiAware
add_subdirectory(w33_04)   # the work against stutters during play
add_subdirectory(w33_05)   # the loading screen's pace: [ClientImprovements] fastLoadingScreen
add_subdirectory(w33_07)   # anisotropic filtering: [ClientImprovements] anisotropicFiltering
add_subdirectory(w33_final)   # the throttle key at high frame rates
add_subdirectory(w34_00)   # every per-frame rule behaves as at the original's 30 frames a second
add_subdirectory(w34_01)   # cheaper per-frame object alters: [ClientImprovements] fastAlters
add_subdirectory(w34_05)   # the Direct3D 9Ex device of a client started while the display is off
add_subdirectory(w34_04)   # cheaper x87 control word reads: [ClientImprovements] fastFpuControl
add_subdirectory(w35_03)   # the work of a ground scene's loading: [ClientImprovements] fastGroundLoad
add_subdirectory(w35_04)   # the first window openings under [ClientImprovements] smoothPlay
add_subdirectory(w35_01)   # the per-object alter work: [ClientImprovements] fastObjectWork
add_subdirectory(w35_02)   # fast mesh collision: [ClientImprovements] fastCollision
add_subdirectory(w64a_01)   # the build system: the presets and the architecture gate
add_subdirectory(layoutAsserts)   # the layout assert macros (src/shared/foundation/LayoutAssert.h)
add_subdirectory(memoryX64)   # the memory manager on x64
add_subdirectory(w64c_01)   # the client libraries on x64
add_subdirectory(hlslHelper)   # the HLSL compiler helper's client library and the in-process compiler
add_subdirectory(w64d_01c)   # the x64 DpvsBridge bound to src/third_party/dpvs
add_subdirectory(w64d_03)   # the crash paths of the x64 build that no crash test reaches
add_subdirectory(graphicsAbi)   # the graphics plugin ABI: export names per architecture
add_subdirectory(vkd_01)   # SwgClientSetup's renderer choice
add_subdirectory(dxvkConfig)   # the DXVK_CONFIG text of a dpiAware=0 client
add_subdirectory(dxvk_visuals/k1)   # the settings of every visual upgrade of the Direct3D 9 plugin, the game's markers Recon_SceneLayer / Recon_ShadowAlpha
add_subdirectory(dxvk_visuals/hdr)   # the HDR output's display state, DXVK's extension interfaces and the route choice
add_subdirectory(dxvk-visuals/smaa)   # SMAA 1x: its tables, the CPU reference of its passes, its programs
add_subdirectory(dxv_fl)   # the frame lock SWG_REPLAY_FIXED_STEP and --bloom-ab of the client's offline runs: the command line
add_subdirectory(dxvk_visuals/vq)   # SwgClientSetup's Visual quality page: the options file
add_subdirectory(dxvk_visuals/st2)   # the scene target's composite programs, their bytecode against the source
add_subdirectory(dxvk_visuals/ss2)   # [ClientImprovements] shadowSoftness: the soft passes' programs, their bytecode against the source
add_subdirectory(dxvk_visuals/hdr3a)   # the HDR measurement's pixel program census
add_subdirectory(dxvk_visuals/hdr23)   # the HDR swap chain, the convert pass and the highlights
