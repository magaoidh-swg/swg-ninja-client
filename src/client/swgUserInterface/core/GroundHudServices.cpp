// GroundHudServices.cpp -- the SwgCuiHudServices (HUD / status windows), SwgCuiGroundRadarHost and CombatHud action bindings of GroundHudBindings.
#include "GroundHudBindings.h"
#include "GroundHudInternal.h"

#include "Camera.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "SwgCuiContainerInterface.h"
#include "GameObjectTypes.h"
#include "ClientProceduralTerrainAppearance.h"
#include "CombatHudHost.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCombatManager.h"
#include "CuiGameColorManager.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "GameLanguageManager.h"
#include "LocalMachineOptionManager.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "Os.h"
#include "CommunityManagerBinding.h"
#include "PlayerObject.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCommandBrowser.h"
#include "SwgCuiCommunityMessages.h"
#include "Transceiver.h"
#include "PortalProperty.h"
#include "StringId.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiHudServices.h"
#include "TangibleObject.h"
#include "TerrainObject.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "CuiManager.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "ClientRegionManager.h"

#include <cmath>
#include <cstring>

namespace
{
    // States::getStateName and Postures::getPostureName
    const char *const cs_stateNames[SwgCuiHudServices::kNumStates] = {
        "cover", "combat", "peace", "aiming", "alert", "berserk", "feignDeath", "combatAttitudeEvasive", "combatAttitudeNormal", "combatAttitudeAggressive", "tumbling",
        "rallied", "stunned", "blinded", "dizzy", "intimidated", "immobilized", "frozen", "swimming", "sittingOnChair", "crafting", "glowingJedi", "maskScent", "poisoned",
        "bleeding", "diseased", "onFire", "ridingMount", "mountedCreature", "pilotingShip", "shipOperations", "shipGunner", "shipInterior", "pilotingPobShip" };
    const int cs_numPostures = 15;
    const char *const cs_postureNames[cs_numPostures] = {
        "upright", "crouched", "prone", "sneaking", "blocking", "climbing", "flying", "lyingDown", "sitting", "skillAnimating", "drivingVehicle", "ridingCreature",
        "knockedDown", "incapacitated", "dead" };

    UIString toUi(const Unicode::String &text) { return UIString(text.begin(), text.end()); }

    std::string lower(std::string text)
    {
        for (size_t i = 0; i < text.size(); ++i)
            if (text[i] >= 'A' && text[i] <= 'Z')
                text[i] = static_cast<char>(text[i] - 'A' + 'a');
        return text;
    }

    Object *objectOf(const NetworkId &id)
    {
        return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    }

    // the targeting range is Game::getTargetingRange ([ClientGame] targetingRangeSpace (2048.0) in the space interface, else targetingRangeGround (160.0),
    // read once by ConfigClientGame::install; this file kept its own copy of the two keys before)
    bool s_hudDisabled = false;

    // CuiPreferences: the byte while the interface is not space
    bool getShowPlayerNames()
    {
        return !Game::isSpaceInterface() && CuiPreferences::getDrawObjectNames();
    }


    // the object under a screen point.  The ray runs from the camera through the point for the targeting range (builds it: Camera::reverseProject
    // InViewportSpace, rotated into the world, normalised, scaled); ClientWorld::collide is asked twice (flags 0x1ff, then 0xd04 up to the
    // terrain hit) and the hit is turned into the object the player can target
    NetworkId pickObject(const UIPoint &screenPoint, const NetworkId &playerId)
    {
        Camera *const camera = dynamic_cast<Camera *>(Game::getCamera());
        if (!camera)
            return NetworkId::cms_invalid;
        const int x = static_cast<int>(screenPoint.x);
        const int y = static_cast<int>(screenPoint.y);
        Vector direction = camera->rotate_o2w(camera->reverseProjectInScreenSpace(x, y));       // Transform::rotate_l2p
        direction.normalize();
        const float range = Game::getTargetingRange();                                          // read per call
        const Vector start = camera->getTransform_o2w().getPosition_p();
        Vector end = start + direction * range;
        const Object *const exclude = objectOf(playerId);

        struct CollideParameters { int quality; int type; };                                      // CollideParameters::cms_default
        const CollideParameters parameters = { 0, 0 };
        CollisionInfo info;
        const CellProperty *const cell = camera->getParentCell();
        const Object *hit = nullptr;
        if (ClientWorld::collide(cell, start, end, &parameters, info, 0x1ffu, exclude))
        {
            if (info.m_object != TerrainObject::getInstance())
                hit = info.m_object;
            else
                end = info.m_point;                                                              // the terrain shortens the ray for the second query
        }
        if (!hit)
        {
            CollisionInfo second;
            if (ClientWorld::collide(cell, start, end, &parameters, second, 0xd04u, exclude))
                hit = second.m_object;
            if (!hit)
                return NetworkId::cms_invalid;
        }

        Object *picked = const_cast<Object *>(hit);
        bool keep = false;
        if (ClientObject *const clientObject = picked->asClientObject())                         // vtable +0x44
        {
            if (CreatureObject *const creature = clientObject->asCreatureObject())               // +0x5c
            {
                if (creature->hasState(0x1b))                                                    // ridingMount
                    keep = true;
                else
                {
                    const int seat = creature->getSeatType();
                    if (seat == 1 || seat == 3)
                    {
                        const Object *const container = SwgCuiContainerInterface::getContainedByObject(*creature);
                        const ClientObject *const containerClient = container ? container->asClientObject() : nullptr;
                        if (containerClient && !containerClient->asShipObject())
                            keep = true;
                    }
                }
            }
        }
        if (!keep)
        {
            while (picked && picked->isChildObject())                                              // up to the first object that is not a child object
                picked = picked->getAttachedTo();
        }
        if (!picked || !picked->getAppearance())
            return NetworkId::cms_invalid;
        ClientObject *const target = picked->asClientObject();
        if (!target)
            return NetworkId::cms_invalid;
        const unsigned int gameObjectType = static_cast<unsigned int>(target->getGameObjectType());
        if (!target->isTargettable() || GameObjectTypes::isTypeOf(gameObjectType, 0x200))     // vtable +0x84
            return NetworkId::cms_invalid;
        TangibleObject *const tangible = target->asTangibleObject();                             // +0x6c
        if (target->getNetworkId() == NetworkId::cms_invalid && tangible && !tangible->hasFootHardpoint())
            return NetworkId::cms_invalid;
        return target->getNetworkId();
    }

    bool describeTarget(const NetworkId &id, SwgCuiHudServices::TargetInfo &out)
    {
        Object *const object = objectOf(id);
        out = SwgCuiHudServices::TargetInfo();
        if (!object)
            return true;
        out.exists = true;
        out.objectType = object->getObjectType();
        CreatureObject *const creature = out.objectType == SwgCuiHudServices::kCreatureObjectType ? dynamic_cast<CreatureObject *>(object) : nullptr;
        out.isCreature = creature != nullptr;
        TangibleObject *const tangible = dynamic_cast<TangibleObject *>(object);
        out.isTangible = tangible != nullptr;
        out.isThePlayer = object == Game::getPlayer();
        out.isPlayerControlled = tangible && tangible->isPlayerOrAttackerFlagged();
        ClientObject *const clientObject = dynamic_cast<ClientObject *>(object);
        if (clientObject)
        {
            out.isVehicle = GameObjectTypes::isTypeOf(static_cast<unsigned int>(clientObject->getGameObjectType()), 0x10000);
            out.name = toUi(clientObject->getLocalizedName());
        }
        if (creature)
        {
            for (int i = 0; i < SwgCuiHudServices::kNumAttributes; ++i)
            {
                out.attributes[i] = creature->getAttribute(i);                           // +0x410
                out.maxAttributes[i] = creature->getMaxAttribute(i);                     // +0x448
                out.wounds[i] = creature->getAttributeWound(i);                          // +0x4b8
            }
            out.posture = creature->getVisualPosture();                                  // +0x3d4
            if (const PlayerObject *const player = creature->getPlayerObject())
            {
                out.hasPlayerObject = true;
                out.forcePower = player->getForcePower();
                out.maxForcePower = player->getMaxForcePower();
            }
            for (int state = 0; state < SwgCuiHudServices::kNumStates; ++state)
                if (creature->hasState(static_cast<uint8_t>(state)))
                    out.activeStates.insert(state);
            if (const CreatureObject *const mount = creature->getMountedCreature())
                out.onVehicle = GameObjectTypes::isTypeOf(static_cast<unsigned int>(mount->getGameObjectType()), 0x10000);
            out.pvpFlags = creature->getPvpFlags();                                       // vtable +0xa0
            UIColor color;
            out.hasDifficultyColor = CuiCombatManager::getConColor(static_cast<const Object *>(creature), &color, nullptr);
            if (out.hasDifficultyColor)
                out.difficultyColor = color;
        }
        // sends a tangible and a vehicle creature (game object type 0x10000, a swoop bike), which reads the hit points from the object (the max, the
        // damage taken) when it is no ship; a vehicle is a CreatureObject, so the earlier "not a creature" test left a vehicle at 0 / 0 hit points
        if (tangible && (!creature || out.isVehicle))
        {
            out.maxHitPoints = tangible->getMaxHitPoints();
            out.hitPoints = tangible->getMaxHitPoints() - tangible->getDamageTaken();
        }
        // the positions
        if (const Object *const player = Game::getPlayer())
        {
            const Vector targetPosition = object->findPosition_w();
            const Vector playerPosition = player->findPosition_w();
            const Vector delta = targetPosition - playerPosition;
            out.distanceToPlayer = delta.magnitude();
            out.hasPosition = true;
            out.x = targetPosition.x;
            out.z = targetPosition.z;
        }
        if (const Object *const camera = Game::getCamera())                               // Game::getCamera
        {
            const Transform &transform = camera->getTransform_o2w();
            out.playerX = transform.getPosition_p().x;                                    // Transform +0xc / +0x2c
            out.playerZ = transform.getPosition_p().z;
            out.playerForwardX = transform.getLocalFrameK_p().x;                          // +0x8 / +0x28
            out.playerForwardZ = transform.getLocalFrameK_p().z;
        }
        return true;
    }
}

void GroundHudBindings::bindHudServices(const ConfigFile &config)
{
    s_hudDisabled = config.getKeyBool("ClientGame", "hudDisabled", 0, false);

    SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
    s.getElapsedTime = []() { return Game::getElapsedTime(); };
    s.getPlayerId = []() -> NetworkId { const Object *const player = Game::getPlayer(); return player ? player->getNetworkId() : NetworkId::cms_invalid; };
    s.isSpace = []() { return Game::isSpace(); };
    // the MFD status update handler of SwgCuiStatusGround
    s.getSceneId = []() { return Game::getSceneId(); };
    s.getPlayerPosition = [](float &x, float &y, float &z) {
        const Object *const player = Game::getPlayer();
        if (!player)
            return false;
        const Vector position = player->findPosition_w();
        x = position.x;
        y = position.y;
        z = position.z;
        return true;
    };
    s.getViewerFrame = [](float &x, float &z, float &forwardX, float &forwardZ) {                                      // the transform
        const Object *const camera = Game::getCamera();
        if (!camera)
            return false;
        const Transform &transform = camera->getTransform_o2w();
        x = transform.getPosition_p().x;                                                                              // +0xc / +0x2c
        z = transform.getPosition_p().z;
        forwardX = transform.getLocalFrameK_p().x;                                                                    // +0x8 / +0x28
        forwardZ = transform.getLocalFrameK_p().z;
        return true;
    };
    s.getPlanetName = [](const std::string &scene) -> UIString { return toUi(StringId("planet_n", scene).localize()); };
    s.describeTarget = &describeTarget;
    s.pickObject = &pickObject;
    s.attributeName = [](int attribute) -> UIString { return toUi(StringId("att_n", SwgCuiHudServices::attributeKey(attribute)).localize()); };
    s.attributeDescription = [](int attribute) -> UIString { return toUi(StringId("att_d", SwgCuiHudServices::attributeKey(attribute)).localize()); };
    s.postureTooltip = [](int posture) -> UIString {                                                                  // StringId("posture_n", lowercase name)
        if (posture < 0 || posture >= cs_numPostures)
            return UIString();
        return toUi(StringId("posture_n", lower(cs_postureNames[posture])).localize());
    };
    s.stateText = [](const std::string &key, bool description) -> UIString {
        return toUi(StringId(description ? "state_d" : "state_n", key).localize());
    };
    s.postureKey = [](int posture) -> std::string { return posture >= 0 && posture < cs_numPostures ? cs_postureNames[posture] : "<posture value out of range>"; };
    s.stateKey = [](int state) -> std::string { return state >= 0 && state < SwgCuiHudServices::kNumStates ? cs_stateNames[state] : "<state value out of range>"; };
    s.postureIconPath = [](int posture) -> std::string {                                                              // ConfigClientUserInterface + '.' + name
        return ConfigClientUserInterface::getIconPathPosture() + "." + (posture >= 0 && posture < cs_numPostures ? cs_postureNames[posture] : "<posture value out of range>");
    };
    s.stateIconPath = [](const std::string &key) -> std::string { return ConfigClientUserInterface::getIconPathState() + "." + key; };
    s.setIconStyle = [](UIWidget &icon, const std::string &stylePath) {                                               // UIImage::SetStyle(GetObjectFromPath(path, TUIImageStyle))
        UIImage *const image = dynamic_cast<UIImage *>(&icon);
        if (!image)
            return;
        UIBaseObject *const style = UIManager::gUIManager().GetObjectFromPath(stylePath.c_str(), TUIImageStyle);
        image->SetStyle(dynamic_cast<UIImageStyle *>(style));
    };
    s.hasTerrain = []() { return TerrainObject::getInstance() != nullptr; };
    s.isShipMode = []() { return Game::isSpaceInterface(); };
    s.getLookAtTarget = [](const NetworkId &player) -> NetworkId {                                                     // CreatureObject +0x598
        const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(objectOf(player));
        if (!creature)
            return NetworkId::cms_invalid;
        const NetworkId target(creature->getLookAtTarget().getValue());
        return objectOf(target) ? target : NetworkId::cms_invalid;
    };
    s.getFirstDefender = [](const NetworkId &player) -> NetworkId {                                                    // TangibleObject::m_defenders first entry (+0x2fc)
        const TangibleObject *const tangible = dynamic_cast<const TangibleObject *>(objectOf(player));
        if (!tangible || tangible->getDefenders().empty())
            return NetworkId::cms_invalid;
        const NetworkId defender = tangible->getDefenders().front();
        return objectOf(defender) ? defender : NetworkId::cms_invalid;
    };
    s.setIntendedTarget = [](const NetworkId &player, const NetworkId &target) {                                       // CreatureObject::setLookAtTarget
        if (CreatureObject *const creature = dynamic_cast<CreatureObject *>(objectOf(player)))
            creature->setLookAtTarget(CachedNetworkId(target));
    };
    s.getTargetingRange = &Game::getTargetingRange;
    s.getMouseLocation = []() -> UIPoint { return UIManager::gUIManager().GetLastMouseCoord(); };                      // UIManager +0x28
    s.getMouseDragThreshold = []() { return UIManager::gUIManager().GetDragThreshold(); };                             // UIManager +0x48
    // SwgCuiHud vtable slot 12 returns "reticle visible" = !(UIManager byte +0x5c DrawCursor || CuiManager::getPointerInputActive):
    // the reticle is the mouselook cursor, so with the pointer up only the UI cursor shows
    s.isReticleSuppressed = []() { return UIManager::gUIManager().GetDrawCursor() || CuiManager::getPointerInputActive(); };
    s.getGameColor = [](int index) -> UIColor { return CuiGameColorManager::getColorForType(static_cast<CuiGameColorManager::Type>(index)); };
    s.getHudDisabled = []() { return s_hudDisabled; };
    s.getTargetNothingUntargets = []() { return CuiPreferences::getTargetNothingUntargets(); };
    s.getShowPlayerNames = &getShowPlayerNames;
    s.getSettingsPath = []() -> std::string {                                                                           // Game::getPlayerPath (its result is not used) -> login id / cluster / player id
        std::string account;
        std::string cluster;
        Unicode::String playerName;
        NetworkId id;
        Game::getPlayerPath(account, cluster, playerName, id);
        return account + "/" + cluster + "/" + id.getValueString();
    };
    s.saveUserSettings = []() {
        CuiSettings::save();
        CurrentUserOptionManager::save();
        LocalMachineOptionManager::save();
    };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void GroundHudBindings::bindRadarHost()
{
    SwgCuiGroundRadarHost::Services &r = SwgCuiGroundRadarHost::services();
    r.getTerrainAppearance = []() -> ClientProceduralTerrainAppearance * {                                              // the dynamic_cast
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain ? dynamic_cast<ClientProceduralTerrainAppearance *>(terrain->getAppearance()) : nullptr;
    };
    r.getGroundRadarTerrainEnabled = []() { return CuiPreferences::getGroundRadarTerrainEnabled(); };
    r.getShowRadarNPCs = []() { return CuiPreferences::getShowRadarNPCs(); };
    r.getShowGameObjectArrowsOnRadar = []() { return CuiPreferences::getShowGameObjectArrowsOnRadar(); };
    r.settingsSaveInteger = [](const std::string &owner, const char *name, int value) { CuiSettings::saveInteger(owner, name, value); };
    r.settingsLoadInteger = [](const std::string &owner, const char *name, int &value) { return CuiSettings::loadInteger(owner, name, value); };
    r.settingsLoadBoolean = [](const std::string &owner, const char *name, bool &value) { return CuiSettings::loadBoolean(owner, name, value); };
    r.addAction = [](const char *name, SwgCuiGroundRadarHost::ActionHandler *action, bool) {
        addAdapterAction(name, action, [action](const std::string &id, const Unicode::String &params) { return action->performAction(id, toUi(params)); });
    };
    r.removeAction = [](SwgCuiGroundRadarHost::ActionHandler *action) { removeAdapterAction(action); };
    r.performAction = [](const char *name, const UIString &params) -> bool {
        return CuiActionManager::performAction(name, Unicode::String(params.begin(), params.end()));
    };
    r.getLastCurrentRegion = [](StringId &out) { out = ClientRegionManager::getLastCurrentRegion(); };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void GroundHudBindings::bindCombatHudActions()
{
    CombatHud::Services &c = CombatHud::services();
    if (!c.addAction)
        c.addAction = [](const std::string &name, CombatHud::Action *action) {
            addAdapterAction(name, action, [action](const std::string &id, const Unicode::String &params) { return action->performAction(id, params); });
        };
    if (!c.removeAction)
        c.removeAction = [](CombatHud::Action *action) { removeAdapterAction(action); };
    if (!c.performAction)
        c.performAction = [](const std::string &id) { CuiActionManager::performAction(id, Unicode::String()); };      // empty parameter string
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the CombatHud::Services queries (the target / combat queue / incap / system message windows of the ground HUD) that
// can be answered here: Game, the player's CreatureObject, the objects by network id, CuiPreferences, the targeting range.  The target bracket seams of
// SwgCuiAllTargets (camera frame, area scan candidates, CuiObjectTextManager's visibility cache, accuracy, clip planes, waypoints), setCommandIcon and createStatusPanel stay
// unbound (logged UNIMPLEMENTED once by their first user).  Entries a caller installed before are kept.
namespace
{
    CreatureObject *playerCreature() { return Game::getPlayerCreature(); }

    CombatHud::ObjectFacts objectFacts(CombatHud::ObjectId id)
    {
        CombatHud::ObjectFacts facts;
        Object *const object = objectOf(NetworkId(id));                                                           // CachedNetworkId::getObject
        if (!object)
            return facts;
        facts.exists = true;
        ClientObject *const clientObject = object->asClientObject();                                             // slot 17
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;              // slot 28
        facts.isTangible = tangible != nullptr;
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(object);
        facts.isCreature = object->getObjectType() == 0x53434f54u || creature != nullptr;                       // 'SCOT'
        facts.isDead = creature && creature->isDead();                                                          // posture 14
        facts.invulnerable = tangible && (tangible->getCondition() & 0x100u) != 0;                              // condition (+0x38c) bit 8
        facts.hasMaxHitPoints = tangible && tangible->getMaxHitPoints() != 0;
        return facts;
    }

    // the player's parent cell belongs to a building (CellProperty +0x20, its owner +4) whose template is the newbie hall
    bool isPlayerInNewbieHall()
    {
        const Object *const player = Game::getPlayer();
        if (!player)
            return false;
        const CellProperty *const cell = player->getParentCell();
        if (!cell || !cell->getPortalProperty())
            return false;
        const char *const templateName = cell->getPortalProperty()->getOwner().getObjectTemplateName();
        return templateName && std::strcmp(templateName, "object/building/general/shared_newbie_hall.iff") == 0;
    }
}

void GroundHudBindings::bindCombatHudServices()
{
    CombatHud::Services &c = CombatHud::services();
    if (!c.hasPlayer)
        c.hasPlayer = []() { return Game::getPlayer() != nullptr; };
    if (!c.hasPlayerCreature)
        c.hasPlayerCreature = []() { return playerCreature() != nullptr; };
    if (!c.isSpace)
        c.isSpace = &Game::isSpaceInterface;
    if (!c.getElapsedTime)
        c.getElapsedTime = &Game::getElapsedTime;
    if (!c.isProfanityFiltered)
        c.isProfanityFiltered = &Game::isProfanityFiltered;
    if (!c.isPlayerInNewbieHall)
        c.isPlayerInNewbieHall = &isPlayerInNewbieHall;
    if (!c.isPlayerIncapacitated)
        c.isPlayerIncapacitated = []() { const CreatureObject *const p = playerCreature(); return p && p->isIncapacitated(); };
    if (!c.getPlayerIncapacitationCount)
        c.getPlayerIncapacitationCount = []() { const CreatureObject *const p = playerCreature(); return p ? p->getCount() : 0; };   // TangibleObject count +0x378
    if (!c.getPlayerLookAtTarget)
        c.getPlayerLookAtTarget = []() -> CombatHud::ObjectId {                                                   // the CachedNetworkId at CreatureObject +0x598
            const CreatureObject *const p = playerCreature();
            return p ? static_cast<CombatHud::ObjectId>(p->getLookAtTarget().getValue()) : CombatHud::InvalidObjectId;
        };
    if (!c.getPlayerPrimaryDefender)
        c.getPlayerPrimaryDefender = []() -> CombatHud::ObjectId {                                                // the defender list (+0x2fc / +0x300), first entry
            const CreatureObject *const p = playerCreature();
            if (!p || p->getDefenders().empty())
                return CombatHud::InvalidObjectId;
            return static_cast<CombatHud::ObjectId>(p->getDefenders().front().getValue());
        };
    if (!c.isPlayerCreature)
        c.isPlayerCreature = [](const void *creature) { return creature != nullptr && creature == static_cast<const void *>(playerCreature()); };   // param == the player
    if (!c.getObjectFacts)
        c.getObjectFacts = &objectFacts;
    if (!c.getObjectLocalizedName)
        c.getObjectLocalizedName = [](CombatHud::ObjectId id) -> Unicode::String {
            Object *const object = objectOf(NetworkId(id));
            ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
            return clientObject ? clientObject->getLocalizedName() : Unicode::String();
        };
    if (!c.getShowSystemMessages)
        c.getShowSystemMessages = &CuiPreferences::getShowSystemMessages;
    if (!c.getSystemMessageDuration)
        c.getSystemMessageDuration = &CuiPreferences::getSystemMessageDuration;
    if (!c.getTargetingRange)
        c.getTargetingRange = &Game::getTargetingRange;
    if (!c.getPlayerCreatureId)
        c.getPlayerCreatureId = []() -> CombatHud::ObjectId {
            const CreatureObject *const p = playerCreature();
            return p ? static_cast<CombatHud::ObjectId>(p->getNetworkId().getValue()) : CombatHud::InvalidObjectId;
        };
    if (!c.getPlayerPosition)
        c.getPlayerPosition = [](float position[3]) {                                                             // the creature's world position
            const CreatureObject *const p = playerCreature();
            const Vector v = p ? p->findPosition_w() : Vector();
            position[0] = v.x;
            position[1] = v.y;
            position[2] = v.z;
        };
    if (!c.getShowWaypointArrows)
        c.getShowWaypointArrows = &CuiPreferences::getShowWaypointArrowsOnscreen;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the hooks of SwgCuiCommandParserDefault (the root of the chat window's command tree) whose originals the reconstruction has.
// Still unbound (the command logs UNIMPLEMENTED once and does nothing): serverhelp (ConGenericMessage), memory / garbage collection reports, the graphics commands
// (brightness, window size, resource flush, texture reload), mail, who / quick match, the date commands (CuiUtils is not linked here), the template reload.
void GroundHudBindings::bindCommandParserHost()
{
    SwgCuiCommandParserDefault::Host &h = SwgCuiCommandParserDefault::host();
    if (!h.performAction)
        h.performAction = [](const std::string &id) { CuiActionManager::performAction(id, Unicode::String()); };
    if (!h.isProfanityFiltered)
        h.isProfanityFiltered = &Game::isProfanityFiltered;
    if (!h.setProfanityFiltered)
        h.setProfanityFiltered = &Game::setProfanityFiltered;
    if (!h.quitBlocked)
        h.quitBlocked = []() { return Game::getInstallArgument() == 1; };
    if (!h.quitGame)
        h.quitGame = &Game::setDone;
    if (!h.localize)
        h.localize = [](const StringId &id) { return id.localize(); };
    if (!h.copyToClipboard)
        h.copyToClipboard = [](const std::string &text) { Os::copyTextToClipboard(text.c_str()); };
    if (!h.hasPlayerCreature)
        h.hasPlayerCreature = []() { return playerCreature() != nullptr; };
    if (!h.getPlayerMood)
        h.getPlayerMood = []() -> uint32_t { const CreatureObject *const p = playerCreature(); return p ? p->getMood() : 0u; };
    if (!h.setPlayerMood)
        h.setPlayerMood = [](uint32_t mood) {
            if (CreatureObject *const p = playerCreature())
                p->setMoodFromClient(static_cast<uint8_t>(mood));
        };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the transceiver emits of PlayerObject::setPlayerSpecificCallbacks.  The original's emits are MessageDispatch::Transceiver messages nested in
// PlayerObject; their listeners (the experience monitor, the skill screens, the command browser, the community pages, CommunityManager) live above the object library,
// so PlayerObject calls these hooks and they emit the tags the screens connect to.
namespace
{
    template <class T> T &once() { static T *const t = new T; return *t; }
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiCommandBrowserMessages::CommandsChanged> BrowserCommandsChanged;
    typedef MessageDispatch::Transceiver<const SwgCuiCommandBrowserMessages::CommandAdded::Payload &, SwgCuiCommandBrowserMessages::CommandAdded> BrowserCommandAdded;
    typedef MessageDispatch::Transceiver<const SwgCuiCommandBrowserMessages::CommandRemoved::Payload &, SwgCuiCommandBrowserMessages::CommandRemoved> BrowserCommandRemoved;
}

void GroundHudBindings::bindPlayerObjectCallbacks()
{
    PlayerObject::Hooks &h = PlayerObject::hooks();
    h.isLocalPlayerObject = [](const PlayerObject &p) { return Game::getPlayerObject() == &p; };
    h.getGameInstallArgument = []() { return Game::getInstallArgument(); };
    h.experienceChanged = [](const PlayerObject &p) { SwgCuiCharacterMessages::emitExperienceChanged(p); };                // PlayerObject::Messages::ExperienceChanged
    h.commandsChanged = [](const PlayerObject &p) {                                                                       // PlayerObject::Messages::CommandsChanged (one message, two listener tags)
        SwgCuiCharacterMessages::emitCommandsChanged(p);
        once<BrowserCommandsChanged>().emitMessage(p);
    };
    h.commandAdded = [](const PlayerObject &p, const std::string &name) {                                                 // PlayerObject::Messages::CommandAdded
        const SwgCuiCommandBrowserMessages::CommandAdded::Payload payload(&p, name);
        once<BrowserCommandAdded>().emitMessage(payload);
    };
    h.commandRemoved = [](const PlayerObject &p, const std::string &name) {                                               // PlayerObject::Messages::CommandRemoved
        const SwgCuiCommandBrowserMessages::CommandRemoved::Payload payload(const_cast<PlayerObject *>(&p), name);
        once<BrowserCommandRemoved>().emitMessage(payload);
    };
    h.friendsChanged = [](const PlayerObject &p) { CommunityManagerBinding::onFriendsChanged(p); };
    h.ignoredChanged = [](const PlayerObject &p) { CommunityManagerBinding::onIgnoredChanged(p); };
    h.whoStatusChanged = [](const PlayerObject &p) {                                                                      // PlayerObject::Messages::WhoStatusChanged
        MatchMakingId id;
        PlayerBitSet128 bits = p.getMatchmakingBits();
        MatchMakingId::IntVector ints;
        for (int i = 0; i < 4; ++i)
            ints.push_back(static_cast<int>(bits.dwords[i]));
        id.setBits(ints);
        SwgCuiCommunityMessages::emitWhoStatusChanged(id);
    };
    h.spokenLanguageChanged = [](const PlayerObject &p) {                                                                 // after its local player test
        Unicode::String languageName;
        GameLanguageManager::getLocalizedLanguageName(p.getLanguage(), languageName);
        CuiStringVariablesData data;
        data.targetName = languageName;                                                                                   // the copy into data +0x20 (%TT)
        Unicode::String message;
        CuiStringVariablesManager::process(StringId("game_language", "language_current"), data, message);
        CuiSystemMessageManager::sendFakeSystemMessage(message, false);
        SwgCuiCommunityMessages::emitSpokenLanguageChanged(1);                                                            // on: the payload is the constant 1
    };
    h.jediStateChanged = [](const PlayerObject &p) { SwgCuiCharacterMessages::emitJediStateChanged(p); };                  // PlayerObject::Messages::JediStateChanged
}
