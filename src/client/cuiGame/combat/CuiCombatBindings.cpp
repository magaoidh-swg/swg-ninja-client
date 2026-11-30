// CuiCombatBindings.cpp -- see CuiCombatBindings.h.
#include "CuiCombatBindings.h"

#include "Camera.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "Command.h"
#include "CommandTable.h"
#include "CrcString.h"
#include "CombatHudHost.h"
#include "ContainedByProperty.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "CommandCppFuncs.h"
#include "CuiChatBubbleManager.h"
#include "CuiCombatActions.h"
#include "CuiCombatManager.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesManager.h"
#include "DatapadExternals.h"
#include "DynamicsCommon.h"
#include "FlyTextRenderer.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "ProsePackageManagerClient.h"
#include "Skeleton.h"
#include "SkeletalAppearance2.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiReticle.h"
#include "TangibleObject.h"

#include <cstdio>

namespace
{
    const Object *asObject(const void *handle) { return static_cast<const Object *>(handle); }

    const CreatureObject *creatureOf(const void *handle)
    {
        const Object *const object = asObject(handle);
        if (!object)
            return nullptr;
        const ClientObject *const client = object->asClientObject();
        return client ? client->asCreatureObject() : nullptr;
    }

    const TangibleObject *tangibleOf(const void *handle)
    {
        const Object *const object = asObject(handle);
        if (!object)
            return nullptr;
        const ClientObject *const client = object->asClientObject();
        return client ? client->asTangibleObject() : nullptr;
    }

    void logOnce(bool &flag, const char *text)
    {
        if (!flag)
        {
            flag = true;
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text);
        }
    }

    // CuiStringGrammarManager::Host: Game::getClientPlayer is the player object of the ground scene
    class GrammarHost : public CuiStringGrammarManager::Host
    {
    public:
        virtual const void *getClientPlayer() { return Game::getPlayer(); }
    };

    class VariablesHost : public CuiStringVariablesManager::Host
    {
    public:
        VariablesHost() : m_speciesLogged(false), m_typeLogged(false) {}

        virtual const void *asCreature(const void *clientObject) { return creatureOf(clientObject); }
        virtual Unicode::String getLocalizedName(const void *clientObject)
        {
            const Object *const object = asObject(clientObject);
            const ClientObject *const client = object ? object->asClientObject() : nullptr;
            return client ? client->getLocalizedName() : Unicode::String();
        }
        virtual int getCreatureGender(const void *creature) { return static_cast<const CreatureObject *>(creature)->getGender(); }
        virtual Unicode::String getSpeciesString(const void *)
        {
            logOnce(m_speciesLogged, "VariablesHost::getSpeciesString (CreatureObject species string) is not reconstructed; %R expands to nothing");
            return Unicode::String();
        }
        virtual Unicode::String getGameObjectTypeName(const void *)
        {
            logOnce(m_typeLogged, "VariablesHost::getGameObjectTypeName (GameObjectTypes::getLocalizedName) is not reconstructed; the game object type name is empty");
            return Unicode::String();
        }
        virtual bool getPlayerTitle(const void *creature, Unicode::String &title)                             // case 9: PlayerObject +0x414
        {
            const CreatureObject *const c = static_cast<const CreatureObject *>(creature);
            const PlayerObject *const player = c ? c->getPlayerObject() : nullptr;
            if (!player)
                return false;
            title = player->getLocalizedTitle();
            return true;
        }

    private:
        bool m_speciesLogged, m_typeLogged;
    };

    GrammarHost s_grammarHost;
    VariablesHost s_variablesHost;

    // ProsePackageManagerClient::Host (live2): the three seams of appendTranslation over the reconstructed managers.  Without it the first server system
    // message carrying a prose package aborted the client (CuiSystemMessageManager::receiveSystemMessage -> appendAllProsePackages -> host).
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        virtual void *getObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
        virtual bool getRawMessage(const StringId &stringId, void *source, void *target, Unicode::String &raw)
        {
            return CuiStringGrammarManager::getRawMessage(stringId, source, target, raw);
        }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &variables)
        {
            Unicode::String result;
            CuiStringVariablesManager::process(raw, variables, result);
            return result;
        }
    };

    ProseHost s_proseHost;
}

void CuiCombatBindings::installManagerServices()
{
    // the target selection actions, the look-at history, the install / remove, the dispatcher and the callbacks are CuiCombatActions (the text, has
    // no caller and no reference anywhere in the image: dead code, not reconstructed)
    CuiCombatManager::Services &s = CuiCombatManager::services();
    s.getPlayerCreature = []() -> CuiCombatManager::ObjectHandle { return static_cast<const Object *>(Game::getPlayerCreature()); };
    s.getClientPlayer = []() -> CuiCombatManager::ObjectHandle { return Game::getPlayer(); };
    s.getPlayer = []() -> CuiCombatManager::ObjectHandle { return Game::getPlayer(); };
    s.findObject = [](const NetworkId &id) -> CuiCombatManager::ObjectHandle { return NetworkIdManager::getObjectById(id); };
    s.getCreatureLevel = [](CuiCombatManager::ObjectHandle object) -> int
    {
        const CreatureObject *const creature = creatureOf(object);
        return creature ? creature->getLevel() : 0;
    };
    s.getLocalizedName = [](CuiCombatManager::ObjectHandle object) -> Unicode::String
    {
        const Object *const o = asObject(object);
        const ClientObject *const client = o ? o->asClientObject() : nullptr;
        return client ? client->getLocalizedName() : Unicode::String();
    };
    s.getPrimaryDefender = [](CuiCombatManager::ObjectHandle creature, NetworkId &out) -> bool
    {
        const TangibleObject *const tangible = tangibleOf(creature);
        if (!tangible || tangible->getDefenders().empty())                                                                                     // +0x2fc == +0x300
            return false;
        out = tangible->getDefenders().front();
        return true;
    };
    s.hasCreatureState = [](CuiCombatManager::ObjectHandle creature, int state) -> bool
    {
        const CreatureObject *const c = creatureOf(creature);
        return c && c->hasState(static_cast<uint8_t>(state));
    };
    s.asTangibleObject = [](const NetworkId &id) -> CuiCombatManager::ObjectHandle
    {
        const Object *const object = NetworkIdManager::getObjectById(id);
        return tangibleOf(object) ? object : nullptr;
    };
    s.setLookAtTarget = [](CuiCombatManager::ObjectHandle creature, const NetworkId &id)
    {
        if (const CreatureObject *const c = creatureOf(creature))
            const_cast<CreatureObject *>(c)->setLookAtTarget(CachedNetworkId(id));
    };
    // CreatureObject::setIntendedTarget: a target sends the command "combattarget" at it, none the command "combatuntarget", through
    // ClientCommandQueue::enqueueCommand(hash, id, "", false, 0); the single player branch talks to the controller instead
    s.setIntendedTarget = [](CuiCombatManager::ObjectHandle, CuiCombatManager::ObjectHandle tangible)
    {
        if (Game::getSinglePlayer())
        {
            static bool s_logged = false;
            logOnce(s_logged, "CreatureObject::setIntendedTarget: the single player branch (the creature controller's target update) is not reconstructed");
            return;
        }
        static const uint32_t s_untarget = CrcString::normalizeAndCalculate("combatuntarget");
        static const uint32_t s_target = CrcString::normalizeAndCalculate("combattarget");
        const Object *const object = asObject(tangible);
        ClientCommandQueue::enqueueCommand(object ? s_target : s_untarget, object ? object->getNetworkId() : NetworkId::cms_invalid, Unicode::String(), false, 0);
    };
    s.enqueueCommand = [](uint32_t hash, const NetworkId &target, const Unicode::String &params)
    {
        ClientCommandQueue::enqueueCommand(hash, target, params, false, 0);
    };
    s.getCommand = [](uint32_t hash) -> const Command * { return &CommandTable::getCommand(hash); };
}

void CuiCombatBindings::installTextHosts()
{
    CuiStringGrammarManager::setHost(&s_grammarHost);
    CuiStringVariablesManager::setHost(&s_variablesHost);
    ProsePackageManagerClient::setHost(&s_proseHost);
}

void CuiCombatBindings::removeTextHosts()
{
    if (ProsePackageManagerClient::getHost() == &s_proseHost)
        ProsePackageManagerClient::setHost(nullptr);
}

void CuiCombatBindings::installReticleServices()
{
    SwgCuiReticle::Services &s = SwgCuiReticle::services();
    // the target's ContainedByProperty (vtable slot 8) has a container
    s.isTargetContained = [](SwgCuiReticle::ObjectHandle target) -> bool
    {
        const Object *const object = asObject(target);
        const ContainedByProperty *const property = object ? object->getContainedByProperty() : nullptr;
        return property && property->getContainedBy() != nullptr;
    };
    s.getAimPoint = [](SwgCuiReticle::ObjectHandle target, float out[3])
    {
        const Object *const object = asObject(target);
        Vector point = object->getTransform_o2w().getPosition_p();
        bool jointFound = false;
        if (const SkeletalAppearance2 *const skeletal = dynamic_cast<const SkeletalAppearance2 *>(object->getAppearance()))
            if (const Skeleton *const skeleton = skeletal->getDisplayLodSkeleton())
            {
                // static-string CrcLowerStrings (no storage to free at exit after the memory block managers are gone)
                static const ConstCharCrcLowerString spine3("spine3");
                static const ConstCharCrcLowerString head("head");
                const Transform *joint = skeleton->findTransform(spine3);
                if (!joint)
                    joint = skeleton->findTransform(head);
                if (joint)
                {
                    // rotates by the object's object-to-parent transform (+0x50, not o2w), then three float adds
                    const Vector offset = ObjectDynamics::rotate_l2p_4361f0(object->getTransform_o2p(), joint->getPosition_p());
                    point = Vector(offset.x + point.x, point.y + offset.y, point.z + offset.z);
                    jointFound = true;
                }
            }
        if (!jointFound)
            point = point + object->getAppearanceSphereCenter();
        out[0] = point.x;
        out[1] = point.y;
        out[2] = point.z;
    };
    s.project = [](SwgCuiReticle::ObjectHandle camera, const float world[3], float &x, float &y, float &z) -> bool
    {
        const Camera *const cam = dynamic_cast<const Camera *>(asObject(camera));
        if (!cam)
            return false;
        const Vector inCamera = cam->getTransform_o2w().rotateTranslate_p2l(Vector(world[0], world[1], world[2]));
        return cam->projectInCameraSpace(inCamera, &x, &y, &z, true);
    };
}

void CuiCombatBindings::installCombatHud()
{
    CombatHud::Services &s = CombatHud::services();
    s.getIntendedTargetAndCombat = [](CombatHud::ObjectId &intended) -> bool
    {
        NetworkId id;
        const bool result = CuiCombatManager::getIntendedTargetAndCombat(nullptr, id);
        intended = id.getValue();
        return result;
    };
    s.enqueuePeaceCommand = []() { CuiCombatManager::enqueuePeaceCommand(); };
    s.createReticle = [](UIPage &page) -> CuiMediator * { return new SwgCuiReticle(page); };
}

void CuiCombatBindings::installRadar()
{
    SwgCuiGroundRadarHost::services().getConColor = [](const CreatureObject &creature, UIColor &out) -> bool
    {
        return CuiCombatManager::getConColor(static_cast<const Object *>(&creature), &out, nullptr);
    };
}

// ObjectAttributeManager::populateMergedAttributes asks CuiCombatManager::getConText(creature, message) for the "consider" line of the examine list
void CuiCombatBindings::installExamineAttributes()
{
    DatapadExternals::hooks().getConMessage = [](const CreatureObject &creature, Unicode::String &out) -> bool
    {
        return CuiCombatManager::getConText(static_cast<const Object *>(&creature), out);
    };
}

void CuiCombatBindings::installFlyText()
{
    // The "hide list" FlyTextRenderer asks for an object that is not distance scaled is CuiChatBubbleManager::objectHasChatBubblesVisible: no fly
    // text over an object that has chat bubbles up
    if (!FlyTextRenderer::services().isHidden)
        FlyTextRenderer::services().isHidden = [](const NetworkId &attachedTo) { return CuiChatBubbleManager::objectHasChatBubblesVisible(attachedTo.getValue()); };
    FlyTextRenderer::install();
}

// the client function of the "attack" command: in a single player game CuiCombatManager's with the command's target (the third argument)
// a game on a server leaves everything to the server
void CuiCombatBindings::installCommandFunctions()
{
    CommandCppFuncs::setHandler(0x004891f0, [](const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (Game::getSinglePlayer())
            CuiCombatActions::singlePlayerAttack(target);
    });
}

void CuiCombatBindings::install()
{
    installManagerServices();
    installTextHosts();
    installReticleServices();
    installCombatHud();
    installRadar();
    installExamineAttributes();
    installFlyText();
    installCommandFunctions();
}
