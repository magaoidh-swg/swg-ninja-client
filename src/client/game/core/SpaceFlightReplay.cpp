// see SpaceFlightReplay.h
#include "SpaceFlightReplay.h"

#include "AlterScheduler.h"
#include "Appearance.h"
#include "Archive.h"
#include "AutoCommManager.h"
#include "AutoDeltaByteStream.h"
#include "ByteStream.h"
#include "CelestialObject.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectTemplate.h"
#include "ClientSpaceTerrainAppearance.h"
#include "Clock.h"
#include "CockpitCamera.h"
#include "CoreDiag.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "Game.h"
#include "GroundScene.h"
#include "GameNetworkBindings.h"
#include "GroupObject.h"
#include "HighFrameRate.h"
#include "HyperspaceIoWin.h"
#include "InputMap.h"
#include "InputScheme.h"
#include "IoWin.h"
#include "IoWinManager.h"
#include "Light.h"
#include "Log.h"
#include "MessageQueue.h"
#include "NetworkController.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "OfflineScene.h"
#include "PlayerShipController.h"
#include "RenderWorld.h"
#include "ShipController.h"
#include "ShipDynamicsModel.h"
#include "ShipMessages.h"
#include "ShipObject.h"
#include "ShipObjectEffects.h"
#include "ShipSlotIdManager.h"
#include "SkyBox6SidedAppearance.h"
#include "SkyBoxAppearance.h"
#include "SlottedContainmentProperty.h"
#include "SpaceControlMessages.h"
#include "SpaceEnvironment.h"
#include "SpaceTargetBracketOverlay.h"
#include "CachedNetworkId.h"
#include "SpaceTerrainAppearanceTemplate.h"
#include "StarAppearance.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "TreeFile.h"
#include "UniverseObject.h"
#include "Vector.h"
#include "WalkReplay.h"
#include "WorldReplay.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <typeinfo>

namespace
{
    // the single player has no server to give ids: the host's ship ids are fixed (the range of the other offline probes)
    const int64_t kShipIdFirst = INT64_C(9876543212400);

    struct FlightState
    {
        std::string captureBase;                                            // "<base>" of the shot the next afterDraw writes ("" = none)
        bool captured = false;
        const SpaceFlightOptions *options = nullptr;
        std::string base;                                                   // the shot base of the run ("<out>/flight")
        bool inFlight = false;                                              // the frames of the scripted flight are counted (runFrame)
    };

    // the loading screens run: the loading page is photographed in this frame of its scene's load (the CUI drew it a few times by then)
    const int kLoadingShotFrame = 5;
    FlightState *s_state = nullptr;

    void afterDraw()
    {
        if (!s_state || s_state->captureBase.empty())
            return;
        Graphics::setScreenShotFormat(GSSF_tga);
        s_state->captured = Graphics::screenShot(s_state->captureBase.c_str());
        Log::write("SpaceFlight: screenshot %s %s", s_state->captureBase.c_str(), s_state->captured ? "written" : "FAILED");
        s_state->captureBase.clear();
    }

    bool s_fixedStep = false;                                               // SWG_REPLAY_FIXED_STEP=1 (WalkReplay::fixedStepRequested) for this run

    void runFrame(SpaceFlightReport &report)
    {
        if (s_fixedStep)
            WalkReplay::waitForFixedFrame();
        ShaderPrimitiveSorter::resetNumberOfAdds();
        Game::runGameLoopOnce(false, nullptr, 0, 0);
        ++report.framesRun;
        if (s_state && s_state->inFlight)
        {
            ++report.flightFrames;
            if (Clock::frameTime() < 0.001f)                                // the frame's time (Game::runGameLoopOnce reads it once a frame)
                ++report.flightFramesUnder1ms;
        }
    }

    ClientSpaceTerrainAppearance *spaceAppearance()
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain ? dynamic_cast<ClientSpaceTerrainAppearance *>(terrain->getAppearance()) : nullptr;
    }

    bool isIoWinOpen(const IoWin *window)
    {
        for (const IoWin *w = IoWinManager::top; w; w = w->getNext())
            if (w == window)
                return true;
        return false;
    }

    HyperspaceIoWin *findHyperspaceIoWin()
    {
        for (IoWin *w = IoWinManager::top; w; w = const_cast<IoWin *>(w->getNext()))
            if (HyperspaceIoWin *const hyperspace = dynamic_cast<HyperspaceIoWin *>(w))
                return hyperspace;
        return nullptr;
    }

    // the arrangement of the creature's slotted containment whose slots name the ship pilot slot (ShipSlotIdManager): the arrangement an UpdateContainmentMessage
    // for the pilot seat carries
    int findPilotArrangement(CreatureObject &creature)
    {
        const SlottedContainmentProperty *const containment = static_cast<const SlottedContainmentProperty *>(creature.getProperty(SlottedContainmentProperty::getClassPropertyId()));
        if (!containment)
            return -1;
        const SlotId &pilot = ShipSlotIdManager::getShipPilotSlotId();
        for (int i = 0; i < containment->getNumberOfArrangements(); ++i)
        {
            const SlottedContainmentProperty::SlotArrangement &slots = containment->getSlotArrangement(i);
            for (size_t j = 0; j < slots.size(); ++j)
                if (slots[j] == pilot)
                    return i;
        }
        return -1;
    }

    // a ship object as GroundSceneMessages::createRealObject and handleEndBaselines make one; the ShipObject constructor gives it the single
    // player X-Wing baselines because Game::getSinglePlayer is set
    ShipObject *createShip(const std::string &templateName, const NetworkId &id, const Vector &position)
    {
        Object *const object = ObjectTemplate::createObject(templateName.c_str());
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;
        if (!ship)
        {
            delete object;
            return nullptr;
        }
        RenderWorld::addObjectNotifications(*ship);
        CellProperty::addPortalCrossingNotification(*ship);
        Transform transform;
        transform.setPosition_p(position);
        ship->setTransform_o2p(transform);
        ship->createDefaultController();                                    // RemoteShipController
        ship->setNetworkId(id);
        if (NetworkController *const controller = dynamic_cast<NetworkController *>(ship->getController()))
            controller->setAuthoritative(false);
        ship->beginBaselines();
        ship->endBaselines();                                               // ShipObject::endBaselines
        if (!ship->isInWorld())
            ship->addToWorld();                                             // ShipObject::addToWorld
        return ship;
    }

    // the server's UpdateContainmentMessage of the pilot seat (ClientObject::updateContainment)
    bool seatPilot(CreatureObject &player, ShipObject &ship, SpaceFlightReport &report)
    {
        const int arrangement = findPilotArrangement(player);
        report.pilotArrangement = arrangement >= 0 ? std::to_string(arrangement) : std::string("none");
        if (arrangement < 0)
            return false;
        player.updateContainment(ship.getNetworkId(), arrangement);
        report.seatType = player.getSeatType();
        report.pilotSeated = report.seatType == 1 && ShipObject::getPilotedShip(player) == &ship;
        report.playerShipController = dynamic_cast<PlayerShipController *>(ship.getController()) != nullptr;
        return report.pilotSeated;
    }

    // the input scheme of the space interface, as SwgCuiHudFactory::createHud resets it (GroundScene::resetGroundInputScheme): the hooks the CUI binds
    // (CommandSetup / SwgCuiCoreBindings) are bound here only when nothing bound them
    bool selectSpaceInputScheme(GroundScene &scene)
    {
        InputScheme::Hooks &hooks = InputScheme::hooks();
        if (!hooks.getSceneType)
            hooks.getSceneType = []() { return Game::isSpaceInterface() ? 1 : 0; };
        if (!hooks.getPlayerPath)
            hooks.getPlayerPath = [](InputScheme::PlayerPath &path) -> bool {
                Unicode::String playerName;
                return Game::getPlayerPath(path.station, path.cluster, playerName, path.characterId);
            };
        InputScheme::install();
        scene.resetGroundInputScheme();
        // the scene holds the scheme's map -- either just now, or since SwgCuiHudFactory::createHud reset it (then the reset above released it and built it
        // again, as the scene's own fetch does).  The held map is read directly: a second fetch while the scene holds it answers null (InputScheme::fetchGroundInputMap never assigns its held path)
        InputMap *const scheme = InputScheme::getGroundInputMap();
        return scheme && scheme == scene.getGroundInputMap();
    }

    float yawOf(const Transform &t)
    {
        const Vector k = t.getLocalFrameK_p();
        return static_cast<float>(std::atan2(static_cast<double>(k.x), static_cast<double>(k.z)));
    }

    void environmentCensus(SpaceFlightReport &report)
    {
        ClientSpaceTerrainAppearance *const appearance = spaceAppearance();
        report.spaceAppearance = appearance != nullptr;
        TerrainObject *const terrain = TerrainObject::getInstance();
        if (terrain && terrain->getAppearance())
            report.appearanceClass = typeid(*terrain->getAppearance()).name();
        if (!appearance)
            return;
        report.mapWidth = terrain->getMapWidthInMeters();
        const swg::terrain::PackedRgb clear = terrain->getClearColor();
        report.clearR = clear.r;
        report.clearG = clear.g;
        report.clearB = clear.b;
        const SpaceEnvironment &environment = appearance->getSpaceEnvironment();
        report.environmentLights = static_cast<int>(environment.getLightVector().size());
        report.parallelLights = static_cast<int>(environment.getParallelLights().size());
        report.environmentObjects = static_cast<int>(environment.getObjectVector().size());
        report.distantObjects = static_cast<int>(environment.getObjectsToDisableForHyperspace().size());
        for (size_t i = 0; i < environment.getObjectVector().size(); ++i)
        {
            const Object *const object = environment.getObjectVector()[i];
            if (dynamic_cast<const CelestialObject *>(object))
                ++report.celestials;
            const Appearance *const a = object ? object->getAppearance() : nullptr;
            if (dynamic_cast<const SkyBoxAppearance *>(a) || dynamic_cast<const SkyBox6SidedAppearance *>(a))
                report.skyBox = true;
            if (dynamic_cast<const StarAppearance *>(a))
                report.stars = true;
        }
        report.fogEnabled = CellProperty::getWorldCellProperty()->isFogEnabled();
    }

    bool takeShot(FlightState &state, const std::string &base, SpaceFlightReport &report, std::string &png, double &coverage, int &colors)
    {
        state.captureBase = base;
        state.captured = false;
        runFrame(report);
        if (!state.captured)
            return false;
        const unsigned char clear[3] = { report.clearR, report.clearG, report.clearB };
        return convertWorldReplayShot(base, clear, png, coverage, colors, report.width, report.height);
    }

    std::string describeLoadingPage()
    {
        return s_state && s_state->options && s_state->options->describeLoadingPage ? s_state->options->describeLoadingPage() : std::string();
    }

    // "page=<mediator>;..." -> "<mediator>"
    std::string loadingMediatorOf(const std::string &description)
    {
        if (description.compare(0, 5, "page=") != 0)
            return description;
        const size_t end = description.find(';');
        return description.substr(5, end == std::string::npos ? std::string::npos : end - 5);
    }

    // one frame of a scene; while it loads and a loading case watches it, the page the CUI shows is noted (and photographed once)
    void loadingFrame(GroundScene *scene, SpaceFlightLoadingCase *watch, SpaceFlightReport &report)
    {
        if (!watch || !s_state || !scene || !scene->isLoading())
        {
            runFrame(report);
            return;
        }
        ++watch->framesLoading;
        const std::string page = describeLoadingPage();
        if (!page.empty())
        {
            ++watch->framesWithPage;
            const std::string mediator = loadingMediatorOf(page);
            const size_t last = watch->pagesSeen.rfind(',');
            const std::string lastSeen = last == std::string::npos ? watch->pagesSeen : watch->pagesSeen.substr(last + 1);
            if (lastSeen != mediator)
                watch->pagesSeen += (watch->pagesSeen.empty() ? "" : ",") + mediator;
            if (watch->framesWithPage == kLoadingShotFrame && watch->shot.empty())
            {
                watch->page = page;
                takeShot(*s_state, s_state->base + "_loading_" + watch->name, report, watch->shot, watch->coverage, watch->colors);
                return;
            }
        }
        runFrame(report);
    }

    // frames until the scene is loaded and the intro spin ended (the camera of the posture is selected)
    bool runUntilReady(GroundScene *scene, int maxFrames, SpaceFlightReport &report, int &frames, SpaceFlightLoadingCase *watch = nullptr)
    {
        for (frames = 0; frames < maxFrames && !Game::isDone(); ++frames)
        {
            loadingFrame(scene, watch, report);
            if (dynamic_cast<GroundScene *>(Game::getScene()) != scene)
                return false;
            if (!scene->isLoading() && !GroundScene::getLoadingScreenRender())
                return true;
        }
        return false;
    }

    // one key held for `seconds` of game time (the input map turns the key into its level / repeat messages every frame); `during` receives the UI's input
    // state (describeUi("keys")) after the first frame with the key down
    // `minFrames` -- and for at least that many frames (holdFrames below)
    void holdKey(int key, float seconds, int maxFrames, SpaceFlightReport &report, std::string *during = nullptr, int minFrames = 0)
    {
        IoWinManager::queueKeyDown(0, key);
        const float start = Game::getElapsedTime();
        for (int i = 0; i < maxFrames && !Game::isDone() && (Game::getElapsedTime() - start < seconds || i < minFrames); ++i)
        {
            runFrame(report);
            if (i == 0 && during && s_state && s_state->options && s_state->options->describeUi)
                *during = s_state->options->describeUi("keys");
        }
        IoWinManager::queueKeyUp(0, key);
        runFrame(report);
    }

    // the frames the original's 30 frames a second give `seconds` of game time.  The throttle key's repeat steps once a frame (PlayerShipController
    // on the improved path once a frame of the original's pacing), so the throttle after the W key follows the frames, not the seconds: an automated
    // run whose presents are slowed (the flip model presents of a hidden window with the displays in standby: ~4 a second) opened it to 0.31 .. 0.45 in 3 s of
    // game time where the original at 30 opens it fully (w24_05_space_group_replay).  The key is held for the seconds and at least these frames.
    int holdFrames(float seconds) { return static_cast<int>(std::ceil(static_cast<double>(seconds) / OriginalPacing::kFrameSeconds)); }

    void runSeconds(float seconds, int maxFrames, SpaceFlightReport &report)
    {
        const float start = Game::getElapsedTime();
        for (int i = 0; i < maxFrames && !Game::isDone() && Game::getElapsedTime() - start < seconds; ++i)
            runFrame(report);
    }

    // the same steps through the controller queue directly (the messages the space input map would append: CM_shipThrottleChange 0x403 / CM_yawButton 0x405)
    void holdMessage(int message, float value, float seconds, int maxFrames, SpaceFlightReport &report, int minFrames = 0)
    {
        const float start = Game::getElapsedTime();
        for (int i = 0; i < maxFrames && !Game::isDone() && (Game::getElapsedTime() - start < seconds || i < minFrames); ++i)
        {
            if (MessageQueue *const queue = Game::getGameMessageQueue())
                queue->appendMessage(message, value, 0u);
            runFrame(report);
        }
    }

    // the loading screens run: a planet scene as the player meets it -- the first scene of the session (the scene selection's start) or a zoning to another
    // planet (the Locations dialog's single player teleport) -- loaded to the end while the page the CUI shows is watched
    bool runPlanetLoadingCase(const char *name, const std::string &terrainFile, bool first, const SpaceFlightOptions &options, SpaceFlightReport &report)
    {
        SpaceFlightLoadingCase watch;
        watch.name = name;
        watch.terrainFile = terrainFile;
        watch.started = first ? OfflineScene::startScene(terrainFile, options.playerTemplate, nullptr) : OfflineScene::teleport(terrainFile, std::string(), false, Vector::zero);
        GroundScene *const scene = watch.started ? dynamic_cast<GroundScene *>(Game::getScene()) : nullptr;
        int frames = 0;
        watch.loaded = scene && runUntilReady(scene, options.maxFrames, report, frames, &watch);
        if (watch.loaded)
            runSeconds(0.5f, 300, report);
        watch.pageAfter = describeLoadingPage();
        Log::write("SpaceFlight: loading case %s (%s): %s, page while loading [%s], pages seen [%s], after [%s]", name, terrainFile.c_str(), watch.loaded ? "loaded" : "NOT LOADED",
                   watch.page.c_str(), watch.pagesSeen.c_str(), watch.pageAfter.c_str());
        report.loadingCases.push_back(watch);
        return watch.loaded;
    }
}

namespace
{
    // ---- the cockpit frame at a shot ---------------------------------------------------------------------------------------------------------------------
    void frameCensus(GroundScene &scene, const ShipObject &ship, SpaceFlightReport &report, bool second)
    {
        CockpitCamera *const cockpit = dynamic_cast<CockpitCamera *>(scene.getCamera(GroundScene::CI_cockpit));
        const Object *const camera = scene.getCurrentCamera();
        Object *const frame = cockpit ? cockpit->getFrameObject() : nullptr;
        if (!camera)
            return;
        const Vector c = camera->getPosition_w();
        bool &rendered = second ? report.frameRendered2 : report.frameRendered1;
        float &renderToCamera = second ? report.frameRenderToCamera2 : report.frameRenderToCamera1;
        float &objectToCamera = second ? report.frameObjectToCamera2 : report.frameObjectToCamera1;
        float &shipToCamera = second ? report.shipToCamera2 : report.shipToCamera1;
        if (frame)
        {
            report.frameObject = true;
            objectToCamera = (frame->getPosition_w() - c).magnitude();
            if (const Appearance *const appearance = frame->getAppearance())
            {
                const char *const name = appearance->getAppearanceTemplateName();
                report.frameTemplate = name ? name : "";
                rendered = appearance->getRenderedThisFrame() || appearance->getRenderedLastFrame();
                renderToCamera = (appearance->getTransform_w().getPosition_p() - c).magnitude();
            }
        }
        shipToCamera = (ship.getPosition_w() - c).magnitude();
    }

    // ---- --space-group: the group, the mission critical objects, the enemies, the station --------------------------------------------------------------
    // a delta of one variable of a package (the DeltasMessage payload: the update count, then the variable index and its delta)
    void applyDelta(ClientObject &object, uint8_t package, uint16_t index, const Archive::ByteStream &value)
    {
        Archive::ByteStream payload;
        Archive::put(payload, static_cast<uint16_t>(1));
        Archive::put(payload, index);
        payload.put(value.getBuffer(), value.getSize());
        object.applyDeltas(package, payload);
    }

    // the GroupObject as its baseline makes it (the shared_np package: the UniverseObject variables, then members, ship formation members, name, level, formation crc,
    // loot master, loot rule; the wire layout)
    GroupObject *makeGroup(const NetworkId &id, const std::vector<GroupObject::GroupMember> &members, const std::vector<GroupObject::GroupShipFormationMember> &ships)
    {
        Object *const object = ObjectTemplate::createObject("object/group/shared_group_object.iff");
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        GroupObject *const group = dynamic_cast<GroupObject *>(clientObject);
        if (!group)
        {
            delete object;
            return nullptr;
        }
        group->setNetworkId(id);
        // the bytes of the UniverseObject variables in front of the group's seven (a plain UniverseObject's package; it stays alive: the template is not released here)
        UniverseObject *const universe = new UniverseObject(new ClientObjectTemplate("object/universe/shared_w24_05_base.iff"));
        const Archive::AutoDeltaByteStream *const base = universe->getPackage(ClientObject::PI_sharedNp);
        Archive::ByteStream packed;
        base->pack(packed);
        Archive::ByteStream bytes;
        Archive::put(bytes, static_cast<uint16_t>(base->getVariableCount() + 7));
        bytes.put(packed.getBuffer() + 2, packed.getSize() - 2);
        Archive::put(bytes, static_cast<uint32_t>(members.size()));
        Archive::put(bytes, static_cast<uint32_t>(members.size()));
        for (size_t i = 0; i < members.size(); ++i)
        {
            Archive::put(bytes, members[i].first);
            Archive::put(bytes, members[i].second);
        }
        Archive::put(bytes, static_cast<uint32_t>(ships.size()));
        Archive::put(bytes, static_cast<uint32_t>(ships.size()));
        for (size_t i = 0; i < ships.size(); ++i)
        {
            Archive::put(bytes, ships[i].first);
            Archive::put(bytes, static_cast<int32_t>(ships[i].second));
        }
        Archive::put(bytes, std::string("w24-05 wing"));
        Archive::put(bytes, static_cast<int16_t>(10));
        Archive::put(bytes, static_cast<uint32_t>(0));
        Archive::put(bytes, members.empty() ? NetworkId::cms_invalid : members[0].first);
        Archive::put(bytes, static_cast<uint32_t>(0));
        group->beginBaselines();
        Archive::ReadIterator ri = bytes.begin();
        group->applyBaselines(ClientObject::PI_sharedNp, ri);
        return group;
    }

    std::string hex8(uint32_t v)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "%08x", v);
        return text;
    }
}

bool runSpaceFlight(const SpaceFlightOptions &options, const TreeFile &files, SpaceFlightReport &report)
{
    report = SpaceFlightReport();
    report.zone = options.zone;
    report.terrainFile = "terrain/" + options.zone + ".trn";
    report.shipTemplate = options.shipTemplate;
    const auto fail = [&report](const std::string &text) -> bool
    {
        report.failure = text;
        Log::write("SpaceFlight: FAIL (%s)", text.c_str());
        return false;
    };

    Game::Data gameData;
    gameData.config = options.config;
    Game::install(gameData);
    if (options.afterGameInstall)
        options.afterGameInstall();                                         // the CUI's game dependents (the loading screens run)
    // Game::install installs GameNetwork in the original whatever the mode (GameNetworkBindings::install here): the single player has the network object, no
    // connection (the ship controller asks it for the server sync stamp, and sends its transform into nothing)
    if (options.config && !GameNetworkBindings::isInstalled())
        GameNetworkBindings::install(*options.config);
    Game::setSinglePlayer(true);                                            // the login screen's "local" button
    // the replays' frame lock (SWG_REPLAY_FIXED_STEP=1): every frame of the flight lasts 1/60 s of game time, the loader drained before it
    s_fixedStep = WalkReplay::fixedStepRequested();
    const float maxFrameTimeBeforeFlight = s_fixedStep ? WalkReplay::beginFixedFrameTime() : 0.0f;
    if (!OfflineScene::getFiles())
        OfflineScene::setFiles(&files);
    if (!files.exists(report.terrainFile))
        return fail("the zone's terrain file does not exist: " + report.terrainFile);

    FlightState state;
    s_state = &state;
    Game::Hooks hooks = { nullptr, nullptr, &afterDraw };
    hooks.uiUpdate = options.uiUpdate;
    Game::setHooks(hooks);
    std::string base = options.screenshotPath;
    if (base.size() > 4 && base.compare(base.size() - 4, 4, ".png") == 0)
        base.resize(base.size() - 4);
    state.options = &options;
    state.base = base;
    const bool loadingScreens = options.loadingScreens && options.describeLoadingPage;

    bool ok = false;
    do
    {
        //-- the loading screens run: the planets first, then the space zone is entered by a zoning from the second planet
        SpaceFlightLoadingCase spaceWatch;
        spaceWatch.name = "space";
        spaceWatch.terrainFile = report.terrainFile;
        if (loadingScreens)
        {
            if (!runPlanetLoadingCase("first", "terrain/" + options.groundZone + ".trn", true, options, report) ||
                !runPlanetLoadingCase("ground", "terrain/" + options.secondGroundZone + ".trn", false, options, report))
            {
                fail("a planet scene of the loading screens run did not load");
                break;
            }
            spaceWatch.started = OfflineScene::teleport(report.terrainFile, std::string(), false, Vector::zero);
            if (!spaceWatch.started)
            {
                report.loadingCases.push_back(spaceWatch);
                fail("the zoning into the space zone was refused");
                break;
            }
        }
        // the single player scene of the space zone
        else if (!OfflineScene::startScene(report.terrainFile, options.playerTemplate, nullptr))
        {
            fail("OfflineScene::startScene refused the zone");
            break;
        }
        GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
        if (!scene || !scene->isValid())
        {
            fail("the single player scene of the space zone is not valid");
            break;
        }
        environmentCensus(report);
        if (!report.spaceAppearance)
        {
            fail("the terrain of the zone is no ClientSpaceTerrainAppearance");
            break;
        }

        //-- the ship and its pilot
        Object *const playerObject = scene->getPlayer();
        ClientObject *const clientPlayer = playerObject ? playerObject->asClientObject() : nullptr;
        CreatureObject *const player = clientPlayer ? clientPlayer->asCreatureObject() : nullptr;
        if (!player)
        {
            fail("the single player scene has no creature player");
            break;
        }
        ShipObject *ship = createShip(options.shipTemplate, NetworkId(kShipIdFirst), player->getPosition_w());
        report.shipCreated = ship != nullptr;
        if (!ship)
        {
            fail("the ship template did not create a ShipObject: " + options.shipTemplate);
            break;
        }
        Watcher<ShipObject> shipWatcher(ship);
        report.shipInWorld = ship->isInWorld();
        report.engineSpeedMaximum = ship->getEngineSpeedMaximum();
        report.shipActualSpeedMaximum = ship->getShipActualSpeedMaximum();
        for (int slot = 0; slot < ShipObject::cms_numChassisSlots; ++slot)
            if (ship->isSlotInstalled(slot))
                ++report.componentCount;
        if (!seatPilot(*player, *ship, report))
        {
            fail("the player could not be seated in the pilot slot of the ship");
            break;
        }

        //-- --space-target: a second ship ahead that the player looks at (the ship target indicator and the radar have something to show)
        Watcher<ShipObject> targetWatcher;
        if (options.targetShip)
        {
            ShipObject *const target = createShip(options.shipTemplate, NetworkId(kShipIdFirst + 2), player->getPosition_w() + Vector(60.0f, 15.0f, 400.0f));
            report.targetCreated = target != nullptr;
            if (target)
                targetWatcher = target;
        }

        // the scene loads, the intro spin ends on the camera of the pilot seat (the cockpit camera)
        spaceWatch.loaded = runUntilReady(scene, options.maxFrames, report, report.framesToReady, loadingScreens ? &spaceWatch : nullptr);
        if (!spaceWatch.loaded)
        {
            if (loadingScreens)
                report.loadingCases.push_back(spaceWatch);
            fail("the space scene did not finish loading");
            break;
        }
        runSeconds(1.0f, 600, report);
        if (loadingScreens)
        {
            spaceWatch.pageAfter = describeLoadingPage();
            report.loadingCases.push_back(spaceWatch);
        }
        report.cameraIndex = scene->getCurrentCameraIndex();
        CockpitCamera *const cockpit = dynamic_cast<CockpitCamera *>(scene->getCamera(GroundScene::CI_cockpit));
        report.cockpitCameraTargetsShip = cockpit && cockpit->getShipTarget() == ship;
        report.nebulas = 0;
        if (ShipObject *const target = targetWatcher.getPointer())
        {
            // the player looks at the target once the scene is up (what a click on it or the target key does: CreatureObject::setLookAtTarget)
            player->setLookAtTarget(CachedNetworkId(target->getNetworkId()));
            runFrame(report);
        }
        takeShot(state, base, report, report.shot1, report.coverage1, report.colors1);
        frameCensus(*scene, *ship, report, false);
        if (ShipObject *const target = targetWatcher.getPointer())
            report.lookAtTargetSet = player->getLookAtTarget().getNetworkId() == target->getNetworkId();     // still the look-at target in the frame of the shot
        report.overlayInstalled = SpaceTargetBracketOverlay::isInstalled();
        report.overlayDisabled = SpaceTargetBracketOverlay::isDisabled();
        if (options.targetShip)
        {
            const std::vector<SpaceTargetBracketOverlay::Bracket> &brackets = SpaceTargetBracketOverlay::getLastBrackets();
            report.brackets1 = static_cast<int>(brackets.size());
            for (size_t i = 0; i < brackets.size(); ++i)
                if (brackets[i].active)
                {
                    report.activeBracket1 = true;
                    report.bracketX = brackets[i].x;
                    report.bracketY = brackets[i].y;
                    report.bracketSize = brackets[i].size;
                    report.bracketColor = brackets[i].color;
                }
            if (!report.overlayDisabled)
            {
                // the same picture without the overlay (the ship stands still before the scripted flight)
                SpaceTargetBracketOverlay::setDisabled(true);
                double coverage = 0.0;
                int colors = 0;
                takeShot(state, base + "_nobrackets", report, report.shotNoBrackets, coverage, colors);
                SpaceTargetBracketOverlay::setDisabled(false);
            }
        }

        //-- --space-group: the group, the mission critical objects and the enemies around the ship; every bracket, the HUD's boxes, the off-screen arrow, the
        // planet map key in a ship and the station registration of AutoCommManager
        if (options.groupScene)
        {
            const Vector p = player->getPosition_w();
            int64_t nextId = kShipIdFirst + 10;
            ShipObject *const leaderShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(-150.0f, 20.0f, 500.0f));
            ShipObject *const wingShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(-60.0f, -30.0f, 450.0f));
            ShipObject *const criticalShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(80.0f, 30.0f, 520.0f));
            ShipObject *const enemyShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(150.0f, -20.0f, 480.0f));
            ShipObject *const enemyCriticalShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(0.0f, 70.0f, 600.0f));
            ShipObject *const otherShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(40.0f, -50.0f, 380.0f));
            ShipObject *const behindShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(0.0f, 0.0f, -400.0f));
            ShipObject *const station = createShip("object/ship/shared_spacestation_neutral.iff", NetworkId(nextId++), p + Vector(0.0f, -3000.0f, -3000.0f));
            const NetworkId groupId(nextId++);
            if (leaderShip && wingShip && criticalShip && enemyShip && enemyCriticalShip && otherShip && behindShip)
            {
                // the enemies: the pvp flags of UpdatePvpStatusMessage with the enemy bit (TangibleObject::isEnemyFlagSet: bit 5)
                enemyShip->setPvpStatus(0x20u, 0u);
                enemyCriticalShip->setPvpStatus(0x20u, 0u);
                behindShip->setPvpStatus(0x20u, 0u);
                // the group: the leader is the first member (here the id of a ship, so that the bracket overlay's leader / member tests -- which compare the id of the bracketed
                // object with the member ids -- have a ship to answer for), the player, a wing man; the ship formation member of each (mapped by member index)
                std::vector<GroupObject::GroupMember> members;
                members.push_back(GroupObject::GroupMember(leaderShip->getNetworkId(), "Leader Ship"));
                members.push_back(GroupObject::GroupMember(player->getNetworkId(), "Player"));
                members.push_back(GroupObject::GroupMember(wingShip->getNetworkId(), "Wing Ship"));
                std::vector<GroupObject::GroupShipFormationMember> formation;
                formation.push_back(GroupObject::GroupShipFormationMember(leaderShip->getNetworkId(), 0));
                formation.push_back(GroupObject::GroupShipFormationMember(ship->getNetworkId(), 1));
                formation.push_back(GroupObject::GroupShipFormationMember(wingShip->getNetworkId(), 2));
                GroupObject *const group = makeGroup(groupId, members, formation);
                if (group)
                {
                    // CreatureObjectDeltaMessage6, update 6: the group id (m_group, +0x7a8)
                    Archive::ByteStream groupValue;
                    Archive::put(groupValue, groupId);
                    applyDelta(*player, ClientObject::PI_sharedNp, 6, groupValue);
                    // CreatureObjectDeltaMessage4, the last variable: the mission critical set (pairs of group id and object; the object is the second)
                    const Archive::AutoDeltaByteStream *const package = player->getPackage(ClientObject::PI_clientServerNp);
                    const NetworkId critical[2] = { criticalShip->getNetworkId(), enemyCriticalShip->getNetworkId() };
                    for (int i = 0; i < 2 && package; ++i)
                    {
                        Archive::ByteStream setDelta;
                        Archive::put(setDelta, static_cast<uint32_t>(1));
                        Archive::put(setDelta, static_cast<uint32_t>(i + 1));
                        Archive::put(setDelta, static_cast<uint8_t>(1));
                        Archive::put(setDelta, groupId);
                        Archive::put(setDelta, critical[i]);
                        applyDelta(*player, ClientObject::PI_clientServerNp, static_cast<uint16_t>(package->getVariableCount() - 1), setDelta);
                    }
                    report.groupCreated = player->getGroup().getObject() == group;
                    report.groupMembers = static_cast<int>(group->getGroupMembers().size());
                    report.missionCritical = static_cast<int>(player->getMissionCriticalObjects().size());
                }
            }
            // every ship's bracket, the HUD's boxes in the same frame
            runSeconds(1.0f, 600, report);
            report.autoCommStations = static_cast<int>(AutoCommManager::getStations().size());
            report.autoCommEntries = static_cast<int>(AutoCommManager::getEntries().size());
            if (station)
                Log::write("SpaceFlight: station %s in world %d, AutoCommManager stations %d entries %d", station->getNetworkId().getValueString().c_str(),
                           station->isInWorld() ? 1 : 0, report.autoCommStations, report.autoCommEntries);
            const bool showAll = SpaceTargetBracketOverlay::getShowTargetStatusForAllShips();
            SpaceTargetBracketOverlay::setShowTargetStatusForAllShips(true);
            double coverage = 0.0;
            int colors = 0;
            takeShot(state, base + "_group", report, report.shotGroup, coverage, colors);
            std::vector<std::string> bracketColors;
            const std::vector<SpaceTargetBracketOverlay::Bracket> &brackets = SpaceTargetBracketOverlay::getLastBrackets();
            for (size_t i = 0; i < brackets.size(); ++i)
                bracketColors.push_back(hex8(brackets[i].color));
            std::sort(bracketColors.begin(), bracketColors.end());
            for (size_t i = 0; i < bracketColors.size(); ++i)
                report.groupBracketColors += (i ? "," : "") + bracketColors[i];
            if (options.describeUi)
                report.hudBoxes = options.describeUi("hud");
            SpaceTargetBracketOverlay::setShowTargetStatusForAllShips(showAll);
            // the arrow towards a look-at target behind the ship
            if (behindShip)
            {
                const CachedNetworkId previous = player->getLookAtTarget();
                player->setLookAtTarget(CachedNetworkId(behindShip->getNetworkId()));
                SpaceTargetBracketOverlay::clearLastArrow();
                runFrame(report);
                takeShot(state, base + "_arrow", report, report.shotArrow, coverage, colors);
                const SpaceTargetBracketOverlay::Arrow &arrow = SpaceTargetBracketOverlay::getLastArrow();
                report.arrowCount = arrow.count;
                report.arrowX = arrow.x;
                report.arrowY = arrow.y;
                report.arrowSize = arrow.size;
                report.arrowColor = arrow.color;
                player->setLookAtTarget(previous);
                runFrame(report);
            }
            // the planet map key in a ship opens the space zone map; the second press closes it again
            if (options.performUiAction && options.describeUi)
            {
                report.planetMapHandled = options.performUiAction("planetMap", "");
                runFrame(report);
                report.zoneMapAfterKey = options.describeUi("zonemap");
                options.performUiAction("planetMap", "");
                runFrame(report);
                report.zoneMapAfterSecondKey = options.describeUi("zonemap");
            }
            // the target screen (SwgCuiAllTargetsSpace): the gun convergence point is the screen centre; a look-at ship within the gun range (at most 128 m without
            // weapons) gets the lead indicator.  The ship is removed again before the scripted flight.
            if (options.describeUi)
            {
                report.allTargetsGroup = options.describeUi("alltargets");
                ShipObject *const nearShip = createShip(options.shipTemplate, NetworkId(nextId++), p + Vector(20.0f, 10.0f, 90.0f));
                if (nearShip)
                {
                    const CachedNetworkId previous = player->getLookAtTarget();
                    player->setLookAtTarget(CachedNetworkId(nearShip->getNetworkId()));
                    runSeconds(1.0f, 600, report);
                    report.allTargetsLead = options.describeUi("alltargets");
                    const std::vector<SpaceTargetBracketOverlay::Bracket> &leadBrackets = SpaceTargetBracketOverlay::getLastBrackets();
                    for (size_t i = 0; i < leadBrackets.size(); ++i)
                        if (leadBrackets[i].active)
                        {
                            report.leadBracketActive = true;
                            report.leadBracketX = leadBrackets[i].x;
                            report.leadBracketY = leadBrackets[i].y;
                        }
                    double leadCoverage = 0.0;
                    int leadColors = 0;
                    takeShot(state, base + "_lead", report, report.shotLead, leadCoverage, leadColors);
                    player->setLookAtTarget(previous);
                    nearShip->kill();
                    runFrame(report);
                    runFrame(report);
                }
            }
        }

        //-- the scripted flight
        const Transform startTransform = ship->getTransform_o2w();

        report.startX = startTransform.getPosition_p().x;
        report.startY = startTransform.getPosition_p().y;
        report.startZ = startTransform.getPosition_p().z;
        report.startYaw = yawOf(startTransform);
        const float flightStart = Game::getElapsedTime();
        const AlterScheduler::ScheduleTime flightStartTicks = AlterScheduler::getCurrentTime();
        state.inFlight = true;
        PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());
        if (options.describeUi)
            report.uiKeysBefore = options.describeUi("keys");                // the UI's input state before the keys
        if (selectSpaceInputScheme(*scene))
        {
            report.inputPath = "keys";
            holdKey(0x11, options.throttleSeconds, 6000, report, &report.uiKeysDuring, holdFrames(options.throttleSeconds));   // W: CMD_shipThrottleUp
        }
        if (!controller || controller->getThrottlePosition() <= 0.0f)
        {
            // the space input map did not reach the controller (no scheme / no command table): the same messages go to the controller queue directly
            report.inputPath = "messages";
            holdMessage(SpaceControllerMessage::CM_setThrottlePosition, 1.0f, options.throttleSeconds, 6000, report, holdFrames(options.throttleSeconds));
        }
        report.throttleAfter = controller ? controller->getThrottlePosition() : 0.0f;
        if (const ShipObjectEffects::Backend *const effects = ShipObjectEffects::getBackend())
            report.effectsAfterThrottle = effects->describe(*ship);
        runSeconds(options.cruiseSeconds, 6000, report);
        if (report.inputPath == "keys")
            holdKey(0x20, options.turnSeconds, 6000, report);               // D: CMD_shipYawRight
        else
            holdMessage(SpaceControllerMessage::CM_yawButton, 1.0f, options.turnSeconds, 6000, report);
        runSeconds(0.5f, 600, report);
        const Transform endTransform = ship->getTransform_o2w();
        report.endX = endTransform.getPosition_p().x;
        report.endY = endTransform.getPosition_p().y;
        report.endZ = endTransform.getPosition_p().z;
        report.endYaw = yawOf(endTransform);
        report.flightSeconds = Game::getElapsedTime() - flightStart;
        report.flightSchedulerSeconds = static_cast<float>(static_cast<double>(AlterScheduler::getCurrentTime() - flightStartTicks) * 0.001);
        state.inFlight = false;
        const Vector moved = endTransform.getPosition_p() - startTransform.getPosition_p();
        report.distance = moved.magnitude();
        report.forwardDistance = moved.dot(startTransform.getLocalFrameK_p());
        if (const ShipController *const shipController = dynamic_cast<const ShipController *>(ship->getController()))
        {
            report.finalSpeed = shipController->getCurrentSpeed();
            const ShipDynamicsModel *const model = shipController->getShipDynamicsModel();
            report.transformMatchesModel = model && (model->getTransform().getPosition_p() - ship->getTransform_o2p().getPosition_p()).magnitude() < 0.001f;
        }
        takeShot(state, base + "_turned", report, report.shot2, report.coverage2, report.colors2);
        frameCensus(*scene, *ship, report, true);
        // --space-group: the ship from behind (the cockpit camera at its farthest zoom: the third person view) -- the thrusters, the engine glows
        if (options.groupScene && cockpit && !cockpit->getZoomSettings().empty())
        {
            const int setting = cockpit->getZoomSetting();
            const float zoom = cockpit->getZoom();
            const float currentZoom = cockpit->getCurrentZoom();
            const float farthest = cockpit->getMaximumZoomOutSetting();
            cockpit->setZoomSettingForTesting(static_cast<int>(cockpit->getZoomSettings().size()) - 1, farthest, farthest);
            runSeconds(0.25f, 120, report);
            double coverage = 0.0;
            int colors = 0;
            takeShot(state, base + "_external", report, report.shotExternal, coverage, colors);
            if (const ShipObjectEffects::Backend *const effects = ShipObjectEffects::getBackend())
                report.effectsExternal = effects->describe(*ship);
            cockpit->setZoomSettingForTesting(setting, zoom, currentZoom);
            runFrame(report);
        }
        if (options.targetShip)
            report.brackets2 = static_cast<int>(SpaceTargetBracketOverlay::getLastBrackets().size());

        //-- --space-target: the server's HyperspaceMessage for the target ship, delivered as a captured stream delivers it (GroundScene::receiveMessage ->
        // SpaceSceneReceiver -> ShipObject::onLeaveByHyperspace -> RemoteShipController::leaveByHyperspace: 1200 m ahead, then the ship is killed)
        if (ShipObject *const target = targetWatcher.getPointer())
        {
            const Vector before = target->getPosition_w();
            const Archive::ByteStream bytes = HyperspaceMessage(target->getNetworkId().getValue()).pack();
            scene->receiveMessage(bytes.getBuffer(), bytes.getSize());
            report.targetHyperspaceSent = true;
            const float sentAt = Game::getElapsedTime();
            for (int frame = 0; frame < 6000 && !Game::isDone() && targetWatcher.getPointer() && Game::getElapsedTime() - sentAt < 15.0f; ++frame)
            {
                report.targetHyperspaceMove = (targetWatcher->getPosition_w() - before).magnitude();
                runFrame(report);
            }
            report.targetGone = targetWatcher.getPointer() == nullptr;
        }
        report.difference12 = worldReplayShotDifference(base, base + "_turned");

        //-- the jump to hyperspace and the arrival in another zone
        if (options.hyperspace && cockpit)
        {
            report.hyperspaceRan = true;
            report.hyperspaceDataLoaded = HyperspaceIoWin::getEnterCockpitStageData().cockpitStageTime > 0.0f;
            const Vector beforeJump = ship->getPosition_w();
            HyperspaceIoWin *const jump = new HyperspaceIoWin(cockpit, ship, HyperspaceIoWin::S_enter, false);   // opens itself
            report.playBeforeSceneChangeAfterEnter = HyperspaceIoWin::getPlayHyperspaceBeforeSceneChange();
            for (int frame = 0; frame < 6000 && !Game::isDone() && isIoWinOpen(jump); ++frame)
            {
                runFrame(report);
                ++report.hyperspaceFrames;
                if (!isIoWinOpen(jump))
                    break;
                if (const HyperspaceIoWin::Stage *const stage = jump->getCurrentStageToRender())
                    if (report.stagesSeen.empty() || report.stagesSeen.back() != stage->getName())
                        report.stagesSeen.push_back(stage->getName());
                if (!report.environmentDisabled && spaceAppearance())
                {
                    const SpaceEnvironment::ObjectVector &planets = spaceAppearance()->getSpaceEnvironment().getObjectsToDisableForHyperspace();
                    bool allInactive = !planets.empty();
                    for (size_t i = 0; i < planets.size(); ++i)
                        allInactive = allInactive && !planets[i]->isActive();
                    report.environmentDisabled = allInactive;
                }
                if (report.stagesSeen.size() == 2 && report.stagesSeen.back() == "ThirdPersonStage" && report.hyperspaceFrames % 30 == 0 && report.shot3.empty())
                    takeShot(state, base + "_hyperspace", report, report.shot3, report.coverage3, report.colors3);
            }
            report.hyperspaceShipMove = shipWatcher.getPointer() ? (shipWatcher->getPosition_w() - beforeJump).magnitude() : 0.0f;

            // the arrival: the next zone, the ship again, the end of loading of the scene starts HyperspaceIoWin(S_leave)
            report.arrivalZone = options.arrivalZone;
            const std::string arrivalTerrain = "terrain/" + options.arrivalZone + ".trn";
            if (files.exists(arrivalTerrain) && OfflineScene::teleport(arrivalTerrain, std::string(), false, Vector::zero))
            {
                GroundScene *const arrivalScene = dynamic_cast<GroundScene *>(Game::getScene());
                Object *const arrivalPlayerObject = arrivalScene ? arrivalScene->getPlayer() : nullptr;
                CreatureObject *const arrivalPlayer = arrivalPlayerObject && arrivalPlayerObject->asClientObject() ? arrivalPlayerObject->asClientObject()->asCreatureObject() : nullptr;
                ShipObject *const arrivalShip = arrivalPlayer ? createShip(options.shipTemplate, NetworkId(kShipIdFirst + 1), arrivalPlayer->getPosition_w()) : nullptr;
                SpaceFlightLoadingCase arrivalWatch;
                arrivalWatch.name = "hyperspace";
                arrivalWatch.terrainFile = arrivalTerrain;
                arrivalWatch.started = arrivalScene != nullptr;
                if (arrivalShip && seatPilot(*arrivalPlayer, *arrivalShip, report))
                {
                    HyperspaceIoWin *arrival = nullptr;
                    for (int frame = 0; frame < options.maxFrames && !Game::isDone(); ++frame)
                    {
                        loadingFrame(arrivalScene, loadingScreens ? &arrivalWatch : nullptr, report);
                        if (!arrival && (arrival = findHyperspaceIoWin()) != nullptr)
                        {
                            report.arrivalStarted = true;
                            report.pageWhenArrivalStarted = describeLoadingPage();
                        }
                        if (arrival && !isIoWinOpen(arrival))
                        {
                            report.arrivalFinished = true;
                            break;
                        }
                    }
                }
                if (loadingScreens)
                {
                    arrivalWatch.loaded = arrivalScene && !arrivalScene->isLoading();
                    arrivalWatch.pageAfter = describeLoadingPage();
                    report.loadingCases.push_back(arrivalWatch);
                }
            }
            report.hyperspaceOk = report.stagesSeen.size() == 2 && report.stagesSeen[0] == "CockpitStage" && report.stagesSeen[1] == "ThirdPersonStage" &&
                                  report.playBeforeSceneChangeAfterEnter && report.arrivalStarted && report.arrivalFinished;
        }

        ok = true;
    } while (false);

    report.unimplemented = CoreDiag::getUnimplemented();
    if (s_fixedStep)
        WalkReplay::endFixedFrameTime(maxFrameTimeBeforeFlight);
    s_fixedStep = false;
    Game::setHooks(Game::Hooks{ nullptr, nullptr, nullptr });
    s_state = nullptr;
    // the scene goes before the exit chain tears the systems down (as runWorldReplay does): Game::setScene(0) announces the change (a HyperspaceIoWin still open closes
    // itself), then ~GroundScene deletes the player, the cameras, the terrain and the world with the ship
    if (GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene()))
    {
        Game::setScene(nullptr);
        delete scene;
    }
    if (!ok)
        return false;

    // the verdict: the space environment, a seated pilot under PlayerShipController, the cockpit view, a ship that flew forward and turned, the pictures
    if (report.environmentLights < 1 || report.environmentObjects < 1 || !report.skyBox || !report.stars)
        return fail("the space environment is incomplete (lights / objects / sky box / stars)");
    if (!report.pilotSeated || !report.playerShipController || report.cameraIndex != GroundScene::CI_cockpit || !report.cockpitCameraTargetsShip)
        return fail("the pilot is not seated, the ship has no PlayerShipController or the cockpit camera is not the scene's camera");
    if (report.forwardDistance < 5.0f || std::fabs(report.endYaw - report.startYaw) < 0.05f)
        return fail("the ship did not fly forward and turn");
    if (!report.transformMatchesModel)
        return fail("the ship's transform is not the transform of its dynamics model");
    if (report.shot1.empty() || report.shot2.empty())
        return fail("the shots were not written");
    if (options.hyperspace && !report.hyperspaceOk)
        return fail("the jump to hyperspace or the arrival did not run their stages");
    if (loadingScreens)
    {
        // the loading pages themselves are judged by the test (check_w23_01_loading_screens.py); here: every scene change of the run happened and loaded
        const size_t expected = options.hyperspace ? 4u : 3u;
        bool allLoaded = report.loadingCases.size() == expected;
        for (size_t i = 0; i < report.loadingCases.size(); ++i)
            allLoaded = allLoaded && report.loadingCases[i].started && report.loadingCases[i].loaded;
        if (!allLoaded)
            return fail("a scene change of the loading screens run did not start or load");
    }
    report.ok = true;
    Log::write("SpaceFlight: PASS (%s, %d frames)", report.zone.c_str(), report.framesRun);
    return true;
}

bool writeSpaceFlightReport(const std::string &path, const SpaceFlightOptions &options, const SpaceFlightReport &r)
{
    FILE *f = std::fopen(path.c_str(), "w");
    if (!f)
        return false;
    std::fprintf(f, "ok=%d\nfailure=%s\nzone=%s\nterrain_file=%s\nappearance_class=%s\nframes_run=%d\nframes_to_ready=%d\n", r.ok ? 1 : 0, r.failure.c_str(),
                 r.zone.c_str(), r.terrainFile.c_str(), r.appearanceClass.c_str(), r.framesRun, r.framesToReady);
    std::fprintf(f, "space_appearance=%d\nmap_width=%.1f\nclear_color=%d %d %d\nenvironment_lights=%d\nparallel_lights=%d\nenvironment_objects=%d\ndistant_objects=%d\n"
                    "celestials=%d\nsky_box=%d\nstars=%d\nfog_enabled=%d\n", r.spaceAppearance ? 1 : 0, r.mapWidth, r.clearR, r.clearG, r.clearB, r.environmentLights,
                 r.parallelLights, r.environmentObjects, r.distantObjects, r.celestials, r.skyBox ? 1 : 0, r.stars ? 1 : 0, r.fogEnabled ? 1 : 0);
    std::fprintf(f, "ship_template=%s\nship_created=%d\nship_in_world=%d\ncomponents=%d\nengine_speed_maximum=%.3f\nship_actual_speed_maximum=%.3f\npilot_arrangement=%s\n"
                    "seat_type=%d\npilot_seated=%d\nplayer_ship_controller=%d\ncamera_index=%d\ncockpit_camera_targets_ship=%d\n", r.shipTemplate.c_str(), r.shipCreated ? 1 : 0,
                 r.shipInWorld ? 1 : 0, r.componentCount, r.engineSpeedMaximum, r.shipActualSpeedMaximum, r.pilotArrangement.c_str(), r.seatType, r.pilotSeated ? 1 : 0,
                 r.playerShipController ? 1 : 0, r.cameraIndex, r.cockpitCameraTargetsShip ? 1 : 0);
    std::fprintf(f, "input_path=%s\nthrottle_after=%.3f\nstart=%.3f %.3f %.3f\nend=%.3f %.3f %.3f\nstart_yaw=%.4f\nend_yaw=%.4f\ndistance=%.3f\nforward_distance=%.3f\n"
                    "flight_seconds=%.3f\nfinal_speed=%.3f\ntransform_matches_model=%d\n", r.inputPath.c_str(), r.throttleAfter, r.startX, r.startY, r.startZ, r.endX, r.endY,
                 r.endZ, r.startYaw, r.endYaw, r.distance, r.forwardDistance, r.flightSeconds, r.finalSpeed, r.transformMatchesModel ? 1 : 0);
    std::fprintf(f, "flight_scheduler_seconds=%.3f\nflight_frames=%d\nflight_frames_under_1ms=%d\n", r.flightSchedulerSeconds, r.flightFrames, r.flightFramesUnder1ms);
    std::fprintf(f, "shot1=%s\ncoverage1=%.4f\ncolors1=%d\nshot2=%s\ncoverage2=%.4f\ncolors2=%d\ndifference12=%.3f\nshot3=%s\ncoverage3=%.4f\ncolors3=%d\nwidth=%d\nheight=%d\n",
                 r.shot1.c_str(), r.coverage1, r.colors1, r.shot2.c_str(), r.coverage2, r.colors2, r.difference12, r.shot3.c_str(), r.coverage3, r.colors3, r.width, r.height);
    std::string stages;
    for (size_t i = 0; i < r.stagesSeen.size(); ++i)
        stages += (i ? "," : "") + r.stagesSeen[i];
    std::fprintf(f, "hyperspace_requested=%d\nhyperspace_ran=%d\nhyperspace_ok=%d\nhyperspace_data_loaded=%d\nhyperspace_stages=%s\nhyperspace_frames=%d\n"
                    "play_before_scene_change_after_enter=%d\nenvironment_disabled=%d\nhyperspace_ship_move=%.3f\narrival_zone=%s\narrival_started=%d\narrival_finished=%d\n",
                 options.hyperspace ? 1 : 0, r.hyperspaceRan ? 1 : 0, r.hyperspaceOk ? 1 : 0, r.hyperspaceDataLoaded ? 1 : 0, stages.c_str(), r.hyperspaceFrames,
                 r.playBeforeSceneChangeAfterEnter ? 1 : 0, r.environmentDisabled ? 1 : 0, r.hyperspaceShipMove, r.arrivalZone.c_str(), r.arrivalStarted ? 1 : 0,
                 r.arrivalFinished ? 1 : 0);
    std::fprintf(f, "target_requested=%d\ntarget_created=%d\nlook_at_target_set=%d\noverlay_installed=%d\noverlay_disabled=%d\nbrackets1=%d\nbrackets2=%d\n"
                    "active_bracket1=%d\nbracket=%.2f %.2f %.2f\nbracket_color=%08x\nshot_nobrackets=%s\n", options.targetShip ? 1 : 0, r.targetCreated ? 1 : 0,
                 r.lookAtTargetSet ? 1 : 0, r.overlayInstalled ? 1 : 0, r.overlayDisabled ? 1 : 0, r.brackets1, r.brackets2, r.activeBracket1 ? 1 : 0, r.bracketX, r.bracketY,
                 r.bracketSize, r.bracketColor, r.shotNoBrackets.c_str());
    std::fprintf(f, "target_hyperspace_sent=%d\ntarget_hyperspace_move=%.3f\ntarget_gone=%d\n", r.targetHyperspaceSent ? 1 : 0, r.targetHyperspaceMove, r.targetGone ? 1 : 0);
    std::fprintf(f, "ui_keys_before=%s\nui_keys_during=%s\n", r.uiKeysBefore.c_str(), r.uiKeysDuring.c_str());
    std::fprintf(f, "effects_after_throttle=%s\neffects_external=%s\nshot_external=%s\n", r.effectsAfterThrottle.c_str(), r.effectsExternal.c_str(), r.shotExternal.c_str());
    std::fprintf(f, "frame_template=%s\nframe_object=%d\nframe_rendered1=%d\nframe_rendered2=%d\nframe_render_to_camera1=%.3f\nframe_render_to_camera2=%.3f\n"
                    "frame_object_to_camera1=%.3f\nframe_object_to_camera2=%.3f\nship_to_camera1=%.3f\nship_to_camera2=%.3f\n", r.frameTemplate.c_str(), r.frameObject ? 1 : 0,
                 r.frameRendered1 ? 1 : 0, r.frameRendered2 ? 1 : 0, r.frameRenderToCamera1, r.frameRenderToCamera2, r.frameObjectToCamera1, r.frameObjectToCamera2,
                 r.shipToCamera1, r.shipToCamera2);
    std::fprintf(f, "group_requested=%d\ngroup_created=%d\ngroup_members=%d\nmission_critical=%d\ngroup_bracket_colors=%s\nshot_group=%s\nhud_boxes=%s\n"
                    "shot_arrow=%s\narrow_count=%d\narrow=%.2f %.2f %.2f\narrow_color=%08x\nplanet_map_handled=%d\nzone_map_after_key=%s\nzone_map_after_second_key=%s\n"
                    "autocomm_stations=%d\nautocomm_entries=%d\n", options.groupScene ? 1 : 0, r.groupCreated ? 1 : 0, r.groupMembers, r.missionCritical,
                 r.groupBracketColors.c_str(), r.shotGroup.c_str(), r.hudBoxes.c_str(), r.shotArrow.c_str(), r.arrowCount, r.arrowX, r.arrowY, r.arrowSize, r.arrowColor,
                 r.planetMapHandled ? 1 : 0, r.zoneMapAfterKey.c_str(), r.zoneMapAfterSecondKey.c_str(), r.autoCommStations, r.autoCommEntries);
    std::fprintf(f, "alltargets_group=%s\nalltargets_lead=%s\nshot_lead=%s\nlead_bracket_active=%d\nlead_bracket=%.2f %.2f\n", r.allTargetsGroup.c_str(), r.allTargetsLead.c_str(),
                 r.shotLead.c_str(), r.leadBracketActive ? 1 : 0, r.leadBracketX, r.leadBracketY);
    std::fprintf(f, "loading_screens=%d\npage_when_arrival_started=%s\nloading_cases=%d\n", options.loadingScreens ? 1 : 0, r.pageWhenArrivalStarted.c_str(),
                 static_cast<int>(r.loadingCases.size()));
    for (size_t i = 0; i < r.loadingCases.size(); ++i)
    {
        const SpaceFlightLoadingCase &c = r.loadingCases[i];
        const char *const n = c.name.c_str();
        std::fprintf(f, "loading_%s_terrain=%s\nloading_%s_started=%d\nloading_%s_loaded=%d\nloading_%s_page=%s\nloading_%s_pages_seen=%s\nloading_%s_page_after=%s\n"
                        "loading_%s_frames=%d\nloading_%s_frames_with_page=%d\nloading_%s_shot=%s\nloading_%s_coverage=%.4f\nloading_%s_colors=%d\n",
                     n, c.terrainFile.c_str(), n, c.started ? 1 : 0, n, c.loaded ? 1 : 0, n, c.page.c_str(), n, c.pagesSeen.c_str(), n, c.pageAfter.c_str(), n, c.framesLoading, n,
                     c.framesWithPage, n, c.shot.c_str(), n, c.coverage, n, c.colors);
    }
    for (size_t i = 0; i < r.unimplemented.size(); ++i)
        std::fprintf(f, "unimplemented=%s\n", r.unimplemented[i].c_str());
    std::fclose(f);
    return true;
}
