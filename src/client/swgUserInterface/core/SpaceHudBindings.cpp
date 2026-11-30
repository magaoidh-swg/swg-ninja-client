// SpaceHudBindings.cpp -- see SpaceHudBindings.h.
#include "SpaceHudBindings.h"

#include "CachedNetworkId.h"
#include "Callback.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientShipTargeting.h"
#include "Clock.h"
#include "CockpitCamera.h"
#include "CreatureObject.h"
#include "CuiChatTypes.h"
#include "CuiActionManager.h"
#include "CuiCombatManager.h"
#include "CuiDamageManager.h"
#include "CuiPreferences.h"
#include "CuiSpatialChatManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWidget3dObjectListViewer.h"
#include "DataTable.h"
#include "Game.h"
#include "GameMusicManager.h"
#include "GroupObject.h"
#include "Iff.h"
#include "IffSource.h"
#include "NebulaManagerClient.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerShipController.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"
#include "SpaceCombatExternals.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "SpaceHudHost.h"
#include "SpaceVisualsExternals.h"
#include "SwgCuiAllTargetsSpace.h"
#include "SwgCuiGroundRadarColors.h"
#include "SwgCuiHudServices.h"
#include "StringId.h"
#include "SwgCuiShipComponentDetail.h"
#include "SwgCuiSpaceConversation.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"
#include "Colors.h"

#include <cstring>
#include <map>
#include <memory>

namespace
{
    bool s_installed = false;

    Object *obj(SpaceHud::ObjectHandle o) { return static_cast<Object *>(o); }

    ShipObject *ship(SpaceHud::ObjectHandle o)
    {
        Object *const object = obj(o);
        ClientObject *const client = object ? object->asClientObject() : nullptr;
        return client ? client->asShipObject() : nullptr;
    }

    CreatureObject *creature(SpaceHud::ObjectHandle o)
    {
        Object *const object = obj(o);
        ClientObject *const client = object ? object->asClientObject() : nullptr;
        return client ? client->asCreatureObject() : nullptr;
    }

    TangibleObject *tangible(SpaceHud::ObjectHandle o)
    {
        Object *const object = obj(o);
        ClientObject *const client = object ? object->asClientObject() : nullptr;
        return client ? client->asTangibleObject() : nullptr;
    }

    // CuiPreferences::getReticleSelectCallback: one receiver per screen (the original receiver is the screen's +0x84)
    class FunctionReceiver : public CallbackReceiver
    {
    public:
        explicit FunctionReceiver(const std::function<void()> &f) : m_function(f) {}
        virtual void performCallback() { if (m_function) m_function(); }
    private:
        std::function<void()> m_function;
    };
    std::map<const void *, std::unique_ptr<FunctionReceiver> > s_reticleReceivers;

    class ProductionHost : public SpaceHud::Host
    {
    public:
        // ---- Game ----------------------------------------------------------------------------------------------------------------------------------
        virtual SpaceHud::ObjectHandle getPlayer() { return Game::getPlayer(); }
        virtual SpaceHud::ObjectHandle getPlayerCreature() { return static_cast<Object *>(Game::getPlayerCreature()); }
        virtual SpaceHud::ObjectHandle getPlayerContainingShip() { return static_cast<Object *>(ShipObject::getPlayerContainingShip()); }
        virtual SpaceHud::ObjectHandle getPlayerPilotedShip() { return static_cast<Object *>(ShipObject::getPlayerPilotedShip()); }
        virtual bool isSinglePlayer() { return Game::getSinglePlayer(); }
        virtual bool isFreeCameraActive() { return Game::isFreeCameraActive(); }
        virtual float getElapsedTime() { return Game::getElapsedTime(); }
        virtual int getTimeMs() { return static_cast<int>(Clock::timeMs()); }                                                      // the low 32 bits
        virtual bool getCockpitCameraLockTarget(bool &locked)
        {
            CockpitCamera *const camera = dynamic_cast<CockpitCamera *>(Game::getCamera());
            locked = camera && camera->getCameraLockTarget();
            return camera != nullptr;
        }
        virtual void setCockpitCameraLockTarget(bool locked)
        {
            if (CockpitCamera *const camera = dynamic_cast<CockpitCamera *>(Game::getCamera()))
                camera->setCameraLockTarget(locked);
        }
        virtual void getNebulaCameraHue(float argb[4])
        {
            const VectorArgb &hue = NebulaManagerClient::getCurrentNebulaCameraHue();
            argb[0] = hue.a;
            argb[1] = hue.r;
            argb[2] = hue.g;
            argb[3] = hue.b;
        }

        // ---- objects -------------------------------------------------------------------------------------------------------------------------------
        virtual SpaceHud::ObjectHandle findObject(const NetworkId &id) { return id.isValid() ? NetworkIdManager::getObjectById(id) : nullptr; }
        virtual NetworkId getNetworkId(SpaceHud::ObjectHandle object) { return object ? obj(object)->getNetworkId() : NetworkId::cms_invalid; }
        virtual SpaceHud::ObjectHandle asShip(SpaceHud::ObjectHandle object) { return static_cast<Object *>(ship(object)); }       // +0x40 -> +0x74
        virtual SpaceHud::ObjectHandle asTangible(SpaceHud::ObjectHandle object) { return static_cast<Object *>(tangible(object)); }   // +0x40 -> +0x6c
        virtual SpaceHud::ObjectHandle asCreature(SpaceHud::ObjectHandle object) { return static_cast<Object *>(creature(object)); }   // +0x5c
        virtual SpaceHud::ObjectHandle getContainingShip(SpaceHud::ObjectHandle object)
        {
            Object *const o = obj(object);
            ClientObject *const client = o ? o->asClientObject() : nullptr;
            return client ? static_cast<Object *>(ShipObject::getContainingShip(*client)) : nullptr;
        }
        virtual UIString getLocalizedName(SpaceHud::ObjectHandle object)
        {
            Object *const o = obj(object);
            ClientObject *const client = o ? o->asClientObject() : nullptr;
            return client ? client->getLocalizedName() : UIString();
        }
        virtual UIString getObjectName(SpaceHud::ObjectHandle object)
        {
            Object *const o = obj(object);
            ClientObject *const client = o ? o->asClientObject() : nullptr;
            return client ? client->getObjectName() : UIString();
        }
        virtual bool getPosition_w(SpaceHud::ObjectHandle object, float position[3])
        {
            if (!object)
                return false;
            const Vector p = obj(object)->getPosition_w();                                                                          // getTransform_o2w translation
            position[0] = p.x;
            position[1] = p.y;
            position[2] = p.z;
            return true;
        }
        virtual uint32_t getCondition(SpaceHud::ObjectHandle object) { TangibleObject *const t = tangible(object); return t ? t->getCondition() : 0; }   // +0x38c
        virtual bool isPlayerCharacter(SpaceHud::ObjectHandle object) { TangibleObject *const t = tangible(object); return t && t->isPlayerOrAttackerFlagged(); }
        virtual void getConColor(SpaceHud::ObjectHandle object, UIColor &color)
        {
            if (CreatureObject *const c = creature(object))
                CuiCombatManager::getConColor(static_cast<const Object *>(c), &color, nullptr);
        }

        // ---- the creature --------------------------------------------------------------------------------------------------------------------------
        virtual int getShipStation(SpaceHud::ObjectHandle object) { CreatureObject *const c = creature(object); return c ? c->getSeatType() : 0; }
        virtual int getLookAtTargetSlot(SpaceHud::ObjectHandle object)
        {
            CreatureObject *const c = creature(object);
            return c ? c->getLookAtTargetFlags() : static_cast<int>(ShipChassisSlotType::SCST_num_types);
        }
        virtual NetworkId getLookAtTarget(SpaceHud::ObjectHandle object)                                                           // +0x598
        {
            CreatureObject *const c = creature(object);
            return c ? c->getLookAtTarget().getNetworkId() : NetworkId::cms_invalid;
        }
        virtual void setLookAtTarget(SpaceHud::ObjectHandle object, const NetworkId &target)
        {
            if (CreatureObject *const c = creature(object))
                c->setLookAtTarget(CachedNetworkId(target));
        }

        // ---- the ship ------------------------------------------------------------------------------------------------------------------------------
        virtual uint32_t getChassisType(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getChassisType() : 0; }
        virtual bool isSlotInstalled(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s && s->isSlotInstalled(slot); }
        virtual uint32_t getComponentCrc(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentCrc(slot) : 0; }
        virtual bool isComponentDemolished(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s && s->isComponentDemolished(slot); }
        virtual float getComponentEfficiencyGeneral(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentEfficiencyGeneral(slot) : 0.0f; }
        virtual float getComponentHitpointsCurrent(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentHitpointsCurrent(slot) : 0.0f; }
        virtual float getComponentHitpointsMaximum(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentHitpointsMaximum(slot) : 0.0f; }
        virtual float getComponentArmorHitpointsCurrent(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentArmorHitpointsCurrent(slot) : 0.0f; }
        virtual float getComponentArmorHitpointsMaximum(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getComponentArmorHitpointsMaximum(slot) : 0.0f; }
        virtual float getChassisSpeedMaximumModifier(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getChassisSpeedMaximumModifier() : 0.0f; }
        virtual float getEngineSpeedMaximum(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getEngineSpeedMaximum() : 0.0f; }
        virtual float getCurrentSpeed(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getCurrentSpeed() : 0.0f; }
        virtual bool getThrottlePosition(SpaceHud::ObjectHandle o, float &throttle)
        {
            throttle = 0.0f;
            ShipObject *const s = ship(o);
            PlayerShipController *const controller = s ? dynamic_cast<PlayerShipController *>(s->getController()) : nullptr;
            if (!controller)
                return false;
            throttle = controller->getThrottlePosition();
            return true;
        }
        virtual float getCapacitorEnergyCurrent(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getCapacitorEnergyCurrent() : 0.0f; }
        virtual float getCapacitorEnergyMaximum(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getCapacitorEnergyMaximum() : 0.0f; }
        virtual float getBoosterEnergyCurrent(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getBoosterEnergyCurrent() : 0.0f; }
        virtual float getBoosterEnergyMaximum(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getBoosterEnergyMaximum() : 0.0f; }
        virtual bool isBoosterActive(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s && s->isBoosterActive(); }
        virtual void clientSetComponentActive(SpaceHud::ObjectHandle o, int slot, bool active) { if (ShipObject *const s = ship(o)) s->clientSetComponentActive(slot, active); }
        virtual int getWeaponAmmoCurrent(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getWeaponAmmoCurrent(slot) : 0; }
        virtual int getWeaponAmmoMaximum(SpaceHud::ObjectHandle o, int slot) { ShipObject *const s = ship(o); return s ? s->getWeaponAmmoMaximum(slot) : 0; }
        virtual void getWeaponRefireTimeRemaining(SpaceHud::ObjectHandle o, int weaponIndex, float &remaining, float &total)
        {
            remaining = total = 0.0f;
            if (ShipObject *const s = ship(o))
                s->getWeaponRefireTimeRemaining(weaponIndex, remaining, total);
        }
        virtual bool hasMissileTargetAcquisition(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s && s->hasMissileTargetAcquisition(); }
        virtual float getTimeUntilMissileTargetAcquisition(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getTimeUntilMissileTargetAcquisition() : 0.0f; }
        virtual std::vector<SpaceHud::ObjectHandle> getShipsTargetingPlayer()
        {
            std::vector<SpaceHud::ObjectHandle> result;
            const ShipObject::ShipVector &ships = ShipObject::getShipsTargetingPlayer();
            for (size_t i = 0; i < ships.size(); ++i)
                result.push_back(static_cast<Object *>(ships[i]));
            return result;
        }
        virtual float getShieldHitpointsFrontCurrent(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getShieldHitpointsFrontCurrent() : 0.0f; }
        virtual float getShieldHitpointsFrontMaximum(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getShieldHitpointsFrontMaximum() : 0.0f; }
        virtual float getShieldHitpointsBackCurrent(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getShieldHitpointsBackCurrent() : 0.0f; }
        virtual float getShieldHitpointsBackMaximum(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getShieldHitpointsBackMaximum() : 0.0f; }
        virtual float getCurrentChassisHitPoints(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getCurrentChassisHitPoints() : 0.0f; }
        virtual float getMaximumChassisHitPoints(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getMaximumChassisHitPoints() : 0.0f; }
        virtual bool isValidTargetableSlot(SpaceHud::ObjectHandle o, int slot)
        {
            ShipObject *const s = ship(o);
            return s && slot >= 0 && slot < static_cast<int>(ShipChassisSlotType::SCST_num_types) && s->isValidTargetableSlot(static_cast<ShipChassisSlotType::Type>(slot));
        }
        virtual bool isPobShip(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s && s->isPobShip(); }
        virtual bool isPlayerControlledShip(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s && s->isPlayerControlled(); }
        virtual SpaceHud::ObjectHandle getPilot(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? static_cast<Object *>(s->getPilot()) : nullptr; }
        virtual std::string getSpaceMobileType(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getTypeName() : std::string(); }
        virtual std::string getSpaceDifficulty(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getDifficulty() : std::string(); }
        virtual std::string getSpaceFaction(SpaceHud::ObjectHandle o) { ShipObject *const s = ship(o); return s ? s->getFaction() : std::string(); }
        virtual bool isAmmoConsuming(uint32_t crc) { return ShipComponentWeaponManager::isAmmoConsuming(crc); }
        virtual bool isMissile(uint32_t crc) { return ShipComponentWeaponManager::isMissile(crc); }
        virtual bool isCountermeasure(uint32_t crc) { return ShipComponentWeaponManager::isCountermeasure(crc); }
        virtual std::string getSlotName(int slot) { return ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(slot)); }
        virtual SpaceHud::ObjectHandle closestCapShip(SpaceHud::ObjectHandle o) { return ClientShipTargeting::closestCapShip(obj(o)); }
        virtual void engageAutopilotFullyLevel(SpaceHud::ObjectHandle o)
        {
            ShipObject *const s = ship(o);
            if (PlayerShipController *const controller = s ? dynamic_cast<PlayerShipController *>(s->getController()) : nullptr)   // the ship's controller +0x2c
                controller->engageAutopilotFullyLevel();
        }
        // the byte +0x18 of the message (1 only for the client's own projectile hits, bound below; the network unpack leaves it 0)
        virtual bool isShipDamageLocalHit(const ShipDamageMessage &message) { return message.localHit; }

        // ---- the command queue, chat and system messages ---------------------------------------------------------------------------------------------
        virtual void enqueueCommand(const std::string &command, const NetworkId &target, const UIString &params)
        {
            ClientCommandQueue::enqueueCommand(command, target, params);                                                            // by name
        }
        virtual void sendSystemMessage(const UIString &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }
        virtual void showSpatialChat(const NetworkId &source, const NetworkId &listener, const UIString &text)
        {
            MessageQueueSpatialChat chat;                                                                                           // source, listener, text, 0xff, 0, 0, 0, 0, "", ""
            chat.sourceId = source.getValue();
            chat.targetId = listener.getValue();
            chat.text = text;
            chat.volume = 0xff;
            CuiSpatialChatManager::processMessage(chat, true, false);
        }
        // train 5: the dogfight taunt of shows the text in the comm window:(taunter, text, appearance template crc)
        virtual bool setSpaceConversation(CuiMediator &window, const NetworkId &target, const UIString &text, int value)
        {
            SwgCuiSpaceConversation *const conversation = dynamic_cast<SwgCuiSpaceConversation *>(&window);
            return conversation && conversation->setTauntInfo(target, text, static_cast<uint32_t>(value));
        }
        // the component detail window the space HUD's window manager toggles (the "shipComponentDetail" action) gets the ship
        virtual bool setShipComponentDetail(CuiMediator &window, SpaceHud::ObjectHandle object)
        {
            SwgCuiShipComponentDetail *const detail = dynamic_cast<SwgCuiShipComponentDetail *>(&window);
            ShipObject *const s = ship(object);
            if (!detail || !s)
                return false;
            detail->setShip(s);
            return true;
        }

        // ---- preferences and the user interface --------------------------------------------------------------------------------------------------------
        virtual int getReticleSelect() { return CuiPreferences::getReticleSelect(); }
        virtual void connectReticleSelectChanged(const void *owner, const std::function<void()> &changed)
        {
            std::unique_ptr<FunctionReceiver> &receiver = s_reticleReceivers[owner];
            if (receiver)
                CuiPreferences::getReticleSelectCallback().detachReceiver(*receiver);
            receiver.reset(new FunctionReceiver(changed));
            CuiPreferences::getReticleSelectCallback().attachReceiver(*receiver);
        }
        virtual void disconnectReticleSelectChanged(const void *owner)
        {
            const std::map<const void *, std::unique_ptr<FunctionReceiver> >::iterator i = s_reticleReceivers.find(owner);
            if (i == s_reticleReceivers.end())
                return;
            CuiPreferences::getReticleSelectCallback().detachReceiver(*i->second);
            s_reticleReceivers.erase(i);
        }
        virtual bool getUseSpaceDebugWindows() { return CuiPreferences::getUseSpaceDebugWindows(); }
        virtual UIString localize(const std::string &table, const std::string &key) { return StringId(table, key).localize(); }
        virtual bool isObjectViewer(UIWidget &widget) { return dynamic_cast<CuiWidget3dObjectListViewer *>(&widget) != nullptr; }
        virtual void setObjectViewerPaused(UIWidget &widget, bool paused)
        {
            if (CuiWidget3dObjectListViewer *const viewer = dynamic_cast<CuiWidget3dObjectListViewer *>(&widget))
                viewer->setPaused(paused);
        }
        virtual void setObjectViewerObject(UIWidget &widget, SpaceHud::ObjectHandle object, bool setup)
        {
            CuiWidget3dObjectListViewer *const viewer = dynamic_cast<CuiWidget3dObjectListViewer *>(&widget);
            if (!viewer)
                return;
            if (setup)
            {
                viewer->SetDragable(false);
                viewer->setRotateSpeed(1.0f);
                viewer->setCameraForceTarget(true);
                viewer->setCameraLookAtCenter(true);
                viewer->setCameraAutoZoom(true);
                viewer->setAlterObjects(false);
                viewer->setOverrideTexture("shader/ui_membrane.sht", true);
            }
            viewer->setSingleObject(obj(object));
        }
        virtual bool loadStationHudElements(std::vector<SpaceHud::StationHudElement> &rows)
        {
            rows.clear();
            Iff iff;
            if (!IffSource::open("datatables/space/ship_station_hud_elements.iff", iff, true))
                return false;
            DataTable table;
            table.load(iff);
            for (int row = 0; row < table.getNumRows(); ++row)
            {
                SpaceHud::StationHudElement element;
                element.chassis = static_cast<uint32_t>(table.getIntValue("chassis", row));
                element.station = table.getIntValue("station", row);
                element.element = table.getStringValue("element", row);
                element.enabled = table.getIntValue("enabled", row) != 0;
                rows.push_back(element);
            }
            return true;
        }
    };

    ProductionHost s_productionHost;

    // the space mode of SwgCuiHud::updateObjectTags (the mission critical and group ship boxes) -
    Object *objectOf(const NetworkId &id) { return id.isValid() ? NetworkIdManager::getObjectById(id) : nullptr; }       // CachedNetworkId::getObject

    // the ShipObject that contains the player creature (Game::getPlayerCreature, up the containment until asShipObject answers)
    NetworkId hudGetPlayerShip(const NetworkId &)
    {
        const ShipObject *const ship = ShipObject::getPlayerContainingShip();
        return ship ? ship->getNetworkId() : NetworkId::cms_invalid;
    }

    // on the player creature: every pair of the set, in set order; the object is the SECOND id (node +0x18); it exists when CachedNetworkId::getObject
    // finds it and its vtable +0x44 (asClientObject) answers; the colour is CuiGameColorManager(asTangibleObject (+0x6c), ignoreTarget 1) (the colour
    // type), 12 when the object is not tangible
    void hudGetMissionCriticalObjects(const NetworkId &, std::vector<SwgCuiHudServices::TaggedObject> &objects)
    {
        objects.clear();
        const CreatureObject *const player = Game::getPlayerCreature();
        if (!player)
            return;
        const std::set<CreatureObject::NetworkIdPair> &critical = player->getMissionCriticalObjects();
        for (std::set<CreatureObject::NetworkIdPair>::const_iterator i = critical.begin(); i != critical.end(); ++i)
        {
            SwgCuiHudServices::TaggedObject tagged;
            tagged.id = i->second;
            Object *const object = objectOf(i->second);
            ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
            tagged.exists = clientObject != nullptr;
            if (clientObject)
            {
                if (TangibleObject *const tangible = clientObject->asTangibleObject())
                    tagged.gameColorIndex = static_cast<int>(SwgCuiGroundRadarColors::findTypeForObject(*tangible, true));
            }
            objects.push_back(tagged);
        }
    }

    // Game (the scene's current camera, the second accessor) is a CockpitCamera whose zoom is inside the first person distance
    bool hudIsCockpitView()
    {
        const CockpitCamera *const camera = dynamic_cast<const CockpitCamera *>(Game::getSceneCamera());
        return camera && camera->isZoomWithinFirstPersonDistance();
    }

    // the player's group (CreatureObject +0x7b8 ->, used as the GroupObject without a cast); the leader and its ship; every member of
    // the member list (+0x2b8 .. +0x2bc, stride 0x18) -> its ship id -> the object -> vtable +0x40 -> +0x74: the ship, else nothing
    bool hudGetGroupMemberShips(const NetworkId &, std::vector<NetworkId> &memberShips, NetworkId &leaderShip)
    {
        memberShips.clear();
        leaderShip = NetworkId::cms_invalid;
        const CreatureObject *const player = Game::getPlayerCreature();
        if (!player)
            return false;
        const GroupObject *const group = dynamic_cast<const GroupObject *>(player->getGroup().getObject());
        if (!group)
            return false;
        leaderShip = group->getShipFromMember(group->getLeader());
        const GroupObject::GroupMemberVector &members = group->getGroupMembers();
        for (GroupObject::GroupMemberVector::const_iterator i = members.begin(); i != members.end(); ++i)
        {
            const Object *const object = objectOf(group->getShipFromMember(i->first));
            const ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
            const ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;
            memberShips.push_back(ship ? ship->getNetworkId() : NetworkId::cms_invalid);
        }
        return true;
    }

    // ZoneMapObject's mission critical markers: the second halves of the player's pairs
    void getGroupMissionCriticalObjectIds(std::vector<NetworkId> &ids)
    {
        ids.clear();
        if (const CreatureObject *const player = Game::getPlayerCreature())
        {
            const std::set<CreatureObject::NetworkIdPair> &critical = player->getMissionCriticalObjects();
            for (std::set<CreatureObject::NetworkIdPair>::const_iterator i = critical.begin(); i != critical.end(); ++i)
                ids.push_back(i->second);
        }
    }

    // train 3: the user interface ends of the seams of the space network / combat library (SpaceCombatExternals)
    // ShipProjectile hitting the player's ship: ShipDamageMessage(attacker, position, damage, flag) on the stack, then CuiDamageManager::handleShipDamage
    // the emit of its transceiver: SwgCuiHudSpace::onShipDamage flashes the damage page
    void shipDamage(const NetworkId &attacker, const Vector &position_w, float damage, bool projectile)
    {
        ShipDamageMessage message;
        message.attacker = attacker;
        std::memcpy(&message.values[0], &position_w.x, sizeof(float));                // +8 .. +0x10
        std::memcpy(&message.values[1], &position_w.y, sizeof(float));
        std::memcpy(&message.values[2], &position_w.z, sizeof(float));
        std::memcpy(&message.values[3], &damage, sizeof(float));                      // +0x14
        message.localHit = projectile;                                                // +0x18
        CuiDamageManager::handleShipDamage(message);
    }

    // PlayerShipController::handleMessage, controller message 0x3f5 (the server's ShipDamageMessage for the player's ship): when the attacker id is
    // valid the original calls CuiDamageManager::handleShipDamage (the damage indicator) and then GameMusicManager::startCombatMusic on the attacker
    void shipDamageMessage(const NetworkId &attacker, const void *messageData)
    {
        CuiDamageManager::handleShipDamage(*static_cast<const ShipDamageMessage *>(messageData));
        GameMusicManager::startCombatMusic(attacker);
    }
}

void SpaceHudBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;
    SpaceHud::setHost(&s_productionHost);
    SpaceCombatExternals::Hooks &combat = SpaceCombatExternals::hooks();
    combat.performAction = &CuiActionManager::performAction;                          // the DogfightTauntPlayerMessage branch
    combat.shipDamage = &shipDamage;
    SpaceControlExternals::hooks().shipDamageMessage = &shipDamageMessage;            // the server's hits on the player's ship
    // the space mode hooks of the HUD's object boxes and the zone map's mission critical markers
    SwgCuiHudServices::Services &hud = SwgCuiHudServices::services();
    hud.getPlayerShip = &hudGetPlayerShip;
    hud.getMissionCriticalObjects = &hudGetMissionCriticalObjects;
    hud.isCockpitView = &hudIsCockpitView;
    hud.getGroupMemberShips = &hudGetGroupMemberShips;
    SpaceVisualsExternals::hooks().getGroupMissionCriticalObjectIds = &getGroupMissionCriticalObjectIds;
    // the target screen of the space HUD (SwgCuiHudWindowManagerSpace -> SwgCuiAllTargetsSpace)
    SwgCuiAllTargetsSpace::registerHudMediator();
    // the two options the ship destruction reads (ShipObject::splitShipComponent calls them directly in the original)
    ShipObjectExternals::Hooks &ship = ShipObjectExternals::hooks();
    ship.getShipDebrisLifespan = &CuiPreferences::getShipDebrisLifespan;
    ship.getShipDestroyDetailBias = &CuiPreferences::getShipDestroyDetailBias;
    ship.getCapshipDestroyDetailBias = &CuiPreferences::getCapshipDestroyDetailBias;  // default 1, read by ShipObjectDestruction's cut
}

bool SpaceHudBindings::isInstalled() { return s_installed; }

void SpaceHudBindings::remove()
{
    for (std::map<const void *, std::unique_ptr<FunctionReceiver> >::iterator i = s_reticleReceivers.begin(); i != s_reticleReceivers.end(); ++i)
        CuiPreferences::getReticleSelectCallback().detachReceiver(*i->second);
    s_reticleReceivers.clear();
    SpaceHud::setHost(nullptr);
    SpaceCombatExternals::resetHooks();
    SwgCuiHudServices::Services &hud = SwgCuiHudServices::services();
    hud.getPlayerShip = nullptr;
    hud.getMissionCriticalObjects = nullptr;
    hud.isCockpitView = nullptr;
    hud.getGroupMemberShips = nullptr;
    SwgCuiAllTargetsSpace::unregisterHudMediator();
    s_installed = false;
}
