// OverlayScreenHost.cpp -- the production CuiOverlayHost: names over heads (CuiObjectTextManager), chat bubbles, socials / emotes (CuiSocialsManager, CuiAnimationManager),
// damage numbers (CuiDamageManager), the consent windows and the fly text renderer over Game, the object tree, the camera, the collision world and the preferences.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiOverlayHost.h"

#include "CuiTextManager.h"
#include "FlyTextHost.h"
#include "GameColorBinding.h"

#include "Appearance.h"
#include "BoxExtent.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "Clock.h"
#include "CollisionEnums.h"
#include "CollisionInfo.h"
#include "CollisionProperty.h"
#include "ContainedByProperty.h"
#include "CrcStrings.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "CuiCombatManager.h"
#include "CuiPreferences.h"
#include "ConfigClientUserInterface.h"
#include "FadingTextAppearance.h"
#include "Game.h"
#include "GameNetwork.h"
#include "GroupObject.h"
#include "GuildObject.h"
#include "Graphics.h"
#include "GroundScene.h"
#include "NetworkIdManager.h"
#include "ParticleEffectAppearance.h"
#include "PlayerArchive.h"
#include "PlayerObject.h"
#include "ScreenHostsInternal.h"
#include "RibbonAppearance.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShipObject.h"
#include "SimpleExtent.h"
#include "Skeleton.h"
#include "SkeletalAppearance2.h"
#include "TangibleObject.h"
#include "Camera.h"

namespace
{
    using namespace CuiOverlay;

    const Object *asObject(ObjectHandle handle) { return static_cast<const Object *>(handle); }
    const ClientObject *asClient(ObjectHandle handle) { const Object *const o = asObject(handle); return o ? o->asClientObject() : nullptr; }

    class ProductionOverlayHost : public CuiOverlayHost
    {
    public:
        explicit ProductionOverlayHost(CuiOverlayHost &base) : m_base(base) {}

        // ---- the Game singleton --------------------------------------------------------------------------------------------------------------------
        ObjectHandle getPlayer() override { return Game::getPlayer(); }
        ObjectHandle getPlayerCreature() override { return Game::getPlayerCreature(); }
        ObjectHandle getClientPlayer() override { return Game::getPlayer(); }                                   // the NetworkScene's player
        ObjectHandle getCamera() override { return Game::getCamera(); }
        bool isViewFirstPerson() override { return Game::isViewFirstPerson(); }                                 // GroundScene::cameraSteersPlayer
        bool getSinglePlayer() override { return Game::getSinglePlayer(); }
        float getElapsedTime() override { return Game::getElapsedTime(); }
        float getFrameTime() override { return Clock::frameTime(); }
        void getRenderTargetSize(int &width, int &height) override
        {
            width = Graphics::getCurrentRenderTargetWidth();
            height = Graphics::getCurrentRenderTargetHeight();
            // improvement ([ClientImprovements] uiScale, UiScale.h): the overlays (names, chat bubbles, fly text) draw on the UI canvas, so their screen is the
            // interface's (the root page's size); 100 %: the render target as in v1.0
            width = UiScale::interfaceLength(width, UiScale::getAppliedPercent());
            height = UiScale::interfaceLength(height, UiScale::getAppliedPercent());
        }
        bool hasScene() override { return Game::hasScene(); }

        // ---- objects -------------------------------------------------------------------------------------------------------------------------------
        ObjectHandle findObject(int64_t id) override { return NetworkIdManager::getObjectById(NetworkId(id)); }
        bool describe(ObjectHandle handle, ObjectInfo &info) override
        {
            const Object *const object = asObject(handle);
            if (!object)
                return false;
            const ClientObject *const client = object->asClientObject();
            info.id = object->getNetworkId().getValue();
            info.objectTypeTag = object->getObjectType();
            info.isClientObject = client != nullptr;
            info.isInWorld = object->isInWorld();
            info.o2w = object->getTransform_o2w();
            info.parentCell = object->getParentCell();
            info.hasController = object->getController() != nullptr;
            info.isChildObject = object->isChildObject();
            if (const Property *const container = object->getContainerProperty())                               // the object's own container property (+0x88)
            {
                info.hasContainerProperty = true;
                if (const ClientObject *const owner = container->getOwner().asClientObject())
                {
                    info.containerOwnerIsClientObject = true;
                    info.containerOwnerGameObjectType = static_cast<uint32_t>(owner->getGameObjectType());
                }
            }
            if (!client)
                return true;

            info.authServerProcessId = static_cast<int32_t>(client->getAuthServerProcessId());
            info.gameObjectType = static_cast<uint32_t>(client->getGameObjectType());
            info.name = client->getLocalizedName();
            const CreatureObject *const creature = client->asCreatureObject();
            const TangibleObject *const tangible = client->asTangibleObject();
            const ShipObject *const ship = client->asShipObject();
            info.isCreature = creature != nullptr;
            info.isTangible = tangible != nullptr;
            info.isShip = ship != nullptr;
            if (tangible)
            {
                info.isPlayerCharacter = tangible->isPlayerOrAttackerFlagged() || object == Game::getPlayer();
                info.pvpFaction = tangible->getPvpFaction();
                info.condition = tangible->getCondition();
            }
            if (creature)
            {
                info.guildId = creature->getGuildId();
                info.groupId = creature->getGroup().getValue();
                info.lookAtTargetId = creature->getLookAtTarget().getValue();
                info.mounted = creature->hasState(CreatureObject::S_mountedCreature);
                if (const CreatureObject *const rider = creature->getRider())                                    // the creature riding this mount
                    info.riderDriverId = rider->getNetworkId().getValue();
                info.uprightPosture = creature->getVisualPosture() == 0;                                         // +0x3d4 == Postures::Upright
                info.swimming = creature->hasState(CreatureObject::S_swimming);
                if (const PlayerObject *const player = creature->getPlayerObject())
                {
                    info.hasPlayerObject = true;
                    info.player.linkDead = player->isLinkDead();
                    info.player.awayFromKeyBoard = player->isAwayFromKeyBoard();
                    info.player.helper = player->isHelper();
                    info.player.lookingForGroup = player->isLookingForGroup();
                    info.player.displayingFactionRank = player->isDisplayingFactionRank();
                    info.player.privilege = player->getPrivilegeFlag();                                          // == 1 customer service, == 2 developer
                    info.player.title = player->getLocalizedTitle();
                }
                if (const CreatureController *const controller = dynamic_cast<const CreatureController *>(creature->getController()))
                    info.currentSpeed = controller->getTransformSendSpeed();
            }
            if (ship)
            {
                if (const CreatureObject *const pilot = ship->getPilot())
                {
                    info.shipPilotId = pilot->getNetworkId().getValue();
                    info.shipPilotName = pilot->getLocalizedName();
                }
            }
            return true;
        }
        bool describeExtent(ObjectHandle handle, ObjectExtentInfo &info) override
        {
            const Object *const object = asObject(handle);
            if (!object)
                return false;
            const Appearance *const appearance = object->getAppearance();
            info.hasAppearance = appearance != nullptr;
            const AxialBox box = object->getTangibleExtent();
            info.boxMin = box.getMin();
            info.boxMax = box.getMax();
            if (appearance)
            {
                if (const SkeletalAppearance2 *const skeletal = dynamic_cast<const SkeletalAppearance2 *>(appearance))
                {
                    info.isSkeletal = true;
                    if (const Skeleton *const skeleton = skeletal->getDisplayLodSkeleton())
                        if (const Transform *const head = skeleton->findTransform(CrcLowerString("head")))
                        {
                            info.hasHeadJoint = true;
                            info.headPosition = head->getPosition_p();
                        }
                }
            }
            if (const CollisionProperty *const collision = object->getCollisionProperty())
                if (const BaseExtent *const extent = collision->getExtent_l())
                    if (extent->getType() == ET_Simple)
                        if (const SimpleExtent *const simple = static_cast<const SimpleExtent *>(extent))
                            if (simple->getShape().getBaseType() == MultiShape::MSBT_Sphere)
                            {
                                const Sphere sphere = extent->getBoundingSphere();
                                info.hasCollisionSphere = true;
                                info.sphereCenter = sphere.getCenter();
                                info.sphereRadius = sphere.getRadius();
                            }
            return true;
        }
        int getNumberOfChildObjects(ObjectHandle object) override { const Object *const o = asObject(object); return o ? o->getNumberOfChildObjects() : 0; }
        ObjectHandle getChildObject(ObjectHandle object, int index) override                                    // the original callers stay inside 0 .. count
        {
            const Object *const o = asObject(object);
            return o && index >= 0 && index < o->getNumberOfChildObjects() ? o->getChildObject(index) : nullptr;
        }
        Transform getTransformO2P(ObjectHandle object) override { const Object *const o = asObject(object); return o ? o->getTransform_o2p() : Transform(); }
        bool describeAppearanceBox(ObjectHandle handle, AppearanceBox &info) override
        {
            const Object *const object = asObject(handle);
            const Appearance *const appearance = object ? object->getAppearance() : nullptr;
            if (!appearance)
                return false;
            info.hasAppearance = true;
            info.isSkeletal = dynamic_cast<const SkeletalAppearance2 *>(appearance) != nullptr;
            info.isFadingText = dynamic_cast<const FadingTextAppearance *>(appearance) != nullptr;
            info.isRibbon = dynamic_cast<const RibbonAppearance *>(appearance) != nullptr;
            info.isParticleEffect = dynamic_cast<const ParticleEffectAppearance *>(appearance) != nullptr;
            if (const BoxExtent *const box = dynamic_cast<const BoxExtent *>(appearance->getExtent()))
            {
                info.hasBox = true;
                info.boxMin = box->getMin();
                info.boxMax = box->getMax();
            }
            return true;
        }
        void findObjectsInRange(const Vector &position, float range, std::vector<ObjectHandle> &out) override
        {
            ClientWorld::ObjectVector objects;
            ClientWorld::findObjectsInRange(position, range, objects);
            for (size_t i = 0; i < objects.size(); ++i)
                out.push_back(objects[i]);
        }
        ObjectHandle findObjectByLocalizedAbbrev(const Vector &around, const Unicode::String &abbrev, float range, bool searchQueued) override
        {
            return ClientWorld::findObjectByLocalizedAbbrev(around, abbrev, range, searchQueued);
        }
        bool collide(ObjectHandle cell, const Vector &start, const Vector &end, ObjectHandle &hit) override
        {
            const CollideParameters parameters(1, 1);                                                           // quality 1, type 1 (opaque solid)
            CollisionInfo result;
            const bool collided = ClientWorld::collide(static_cast<const CellProperty *>(cell), start, end, &parameters, result, 0x45, nullptr);
            hit = result.m_object;
            return collided;
        }
        bool isAppearanceLoaded(ObjectHandle object) override
        {
            const Object *const o = asObject(object);
            return o && o->getAppearance() && o->getAppearance()->isLoaded();
        }
        UIColor findColorForObject(ObjectHandle object, bool ignoreTarget) override                                                              // CuiGameColorManager
        {
            const Object *const o = asObject(object);
            return o ? GameColorBinding::findColorForObject(*o, ignoreTarget) : m_base.findColorForObject(object, ignoreTarget);
        }
        void enqueueText(const Unicode::String &text, const TextEnqueueInfo &info) override { CuiTextManager::enqueueText(text, info); }        // CuiTextManager
        UITextStyle *getTextStyle(long height) override { return CuiTextManager::getTextStyle(height); }                                          // CuiTextManager
        Unicode::String getGuildAbbrev(int guildId) override { return GuildObject::getGuildAbbrevUnicode(guildId); }
        Unicode::String getLocalizedFactionRank(ObjectHandle creature) override
        {
            const ClientObject *const client = asClient(creature);
            const CreatureObject *const c = client ? client->asCreatureObject() : nullptr;
            return c ? CreatureObject::getRankName(c->getRank()) : Unicode::String();
        }
        bool groupHasMember(int64_t groupId, int64_t member) override
        {
            if (groupId == 0)
                return false;
            const GroupObject *const group = dynamic_cast<const GroupObject *>(NetworkIdManager::getObjectById(NetworkId(groupId)));
            if (!group)
                return false;
            bool isLeader = false;
            return group->findMember(NetworkId(member), isLeader) != nullptr;
        }

        // ---- the camera ----------------------------------------------------------------------------------------------------------------------------
        bool projectInCameraSpace(ObjectHandle camera, const Vector &point, float *x, float *y, float *z, bool clip) override
        {
            const Camera *const c = dynamic_cast<const Camera *>(asObject(camera));
            const bool result = c && c->projectInCameraSpace(point, x, y, z, clip);
            // improvement ([ClientImprovements] uiScale): the projected window pixels become interface pixels for the UI canvas the overlays draw on (100 %: unchanged)
            if (UiScale::isActive())
            {
                if (x)
                    *x = UiScale::toInterface(*x);
                if (y)
                    *y = UiScale::toInterface(*y);
            }
            return result;
        }

        // ---- preferences ---------------------------------------------------------------------------------------------------------------------------
        NamePreferences getNamePreferences() override
        {
            NamePreferences p;
            p.objectNameRange = CuiPreferences::getObjectNameRange();
            p.drawNetworkIds = CuiPreferences::getDrawNetworkIds();
            p.drawObjectNames = CuiPreferences::getDrawObjectNames();
            p.drawSelfName = CuiPreferences::getDrawSelfName();
            p.allowTargetAnything = CuiPreferences::getAllowTargetAnything();
            p.drawPlayers = CuiPreferences::getDrawObjectNamesPlayers();
            p.drawGroup = CuiPreferences::getDrawObjectNamesGroup();
            p.drawNpcs = CuiPreferences::getDrawObjectNamesNpcs();
            p.drawGuild = CuiPreferences::getDrawObjectNamesGuild();
            p.drawSigns = CuiPreferences::getDrawObjectNamesSigns();
            return p;
        }

        // the [ClientUserInterface] chat bubble values
        bool getChatBubblesMinimized() override { return ScreenHostsInternal::getChatBubbleConfig().minimized; }
        bool getChatBubblesEnabled() override { return ScreenHostsInternal::getChatBubbleConfig().enabled; }
        bool getChatBubbleEmotesEnabled() override { return ScreenHostsInternal::getChatBubbleConfig().emotesEnabled; }
        float getChatBubbleDurationScale() override { return ScreenHostsInternal::getChatBubbleConfig().durationScale; }
        float getChatBubbleDurationMin() override { return ScreenHostsInternal::getChatBubbleConfig().durationMin; }
        float getChatBubbleDurationMax() override { return ScreenHostsInternal::getChatBubbleConfig().durationMax; }
        float getChatBubbleFontSize() override { return ScreenHostsInternal::getChatBubbleConfig().fontSize; }
        float getChatBubbleRangeFactor() override { return ScreenHostsInternal::getChatBubbleConfig().rangeFactor; }
        int getChatBubblesMaxStackHeight() override { return ScreenHostsInternal::getChatBubbleConfig().maxStackHeight; }
        void registerIntOption(int *value, const char *section, const char *name) override { m_base.registerIntOption(value, section, name); }        // LocalMachineOptionManager: not bound here
        void registerFloatOption(float *value, const char *section, const char *name) override { m_base.registerFloatOption(value, section, name); }

        // ---- socials / emotes ----------------------------------------------------------------------------------------------------------------------
        void faceTowards(ObjectHandle owner, const Vector &worldPosition) override                                                              // CreatureController::face
        {
            // a social without an animation (or with none the skeleton knows) at a target: the source turns towards it.  The call stores the world position as the controller's
            // turn target (+0x2e := 1, +0x30 .. +0x38); CreatureController::updateTurnState / the transform alter turn the creature to it.
            Object *const object = const_cast<Object *>(asObject(owner));
            if (CreatureController *const controller = object ? dynamic_cast<CreatureController *>(object->getController()) : nullptr)
                controller->setTurnTarget(worldPosition);
        }
        void playAnimationWithFaceTracking(ObjectHandle source, const std::string &emote, ObjectHandle target) override
        {
            const Object *const o = asObject(source);
            CreatureController *const controller = o ? dynamic_cast<CreatureController *>(const_cast<Object *>(o)->getController()) : nullptr;
            if (!controller)
                return;
            int animationId = 0;
            bool animationIsAdd = false;
            controller->playActionTowardsTarget(CrcLowerString(emote.c_str()), const_cast<Object *>(asObject(target)), animationId, animationIsAdd, nullptr);
        }
        void playAction(ObjectHandle source, const std::string &emote) override { playAnimationWithFaceTracking(source, emote, nullptr); }           // through the controller
        void enqueueCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) override { ClientCommandQueue::enqueueCommand(commandHash, NetworkId(targetId), params); }
        void sendConsentResponse(int64_t playerId, int32_t consentId, bool accepted) override { m_base.sendConsentResponse(playerId, consentId, accepted); }   // ConsentResponseMessage through GameNetwork (the default host does it)
        void sendConsentResponseLocal(int32_t consentId, bool accepted) override { m_base.sendConsentResponseLocal(consentId, accepted); }            // CuiConsentManager::handleResponse, through the default host
        void addFlyText(ObjectHandle object, const Unicode::String &text, float fadeTime, const float argb[4], float scale, bool isPlayer, bool fading, bool distanceScaled) override
        {
            ClientObject *const target = const_cast<ClientObject *>(asClient(object));
            if (target)
                FlyTextHost::addFlyText(*target, text, fadeTime, VectorArgb(argb[0], argb[1], argb[2], argb[3]), scale, isPlayer, fading, distanceScaled);   // ClientObject::addFlyText
        }
        DamageDisplaySettings getDamageDisplaySettings() override
        {
            DamageDisplaySettings s;
            // CuiDamageManager reads CuiCombatManager's globals, not the [ClientUserInterface] values.
            // CuiCombatManager::install copies the configured values into them and registers them as local machine
            // options, and the options window writes them.
            s.flyTextScale = CuiCombatManager::getDamageOverHeadSizeModifier();
            s.showForSelf = CuiCombatManager::getShowDamageOverHeadSelf();
            s.showForOthers = CuiCombatManager::getShowDamageOverHeadOthers();
            s.deferTime = ConfigClientUserInterface::getDamageDelay();
            return s;
        }
        void reportUnimplemented(const char *what) override { m_base.reportUnimplemented(what); }

    private:
        CuiOverlayHost &m_base;
    };

    ProductionOverlayHost *s_overlayHost = nullptr;
}

void ScreenHostsInternal::installOverlayHost()
{
    if (s_overlayHost)
        return;
    s_overlayHost = new ProductionOverlayHost(CuiOverlayHost::get());
    CuiOverlayHost::set(s_overlayHost);
}

void ScreenHostsInternal::removeOverlayHost()
{
    if (!s_overlayHost)
        return;
    CuiOverlayHost::set(nullptr);
    delete s_overlayHost;
    s_overlayHost = nullptr;
}

bool ScreenHostsInternal::isOverlayHostInstalled() { return s_overlayHost != nullptr; }
