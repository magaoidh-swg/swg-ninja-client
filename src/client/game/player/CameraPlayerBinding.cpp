// CameraPlayerBinding.cpp -- see CameraPlayerBinding.h.
#include "CameraPlayerBinding.h"

#include "CameraExternals.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "PlayerCreatureController.h"

#include <cstring>

namespace
{
    bool s_installed = false;

    CreatureObject *creatureOf(Object *object)
    {
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        return clientObject ? clientObject->asCreatureObject() : 0;
    }

    Object *getCreature(Object *target) { return creatureOf(target); }

    bool objectIsJetpack(Object *object)
    {
        const char *const name = object->getObjectTemplateName();
        return name && std::strstr(name, "jetpack") != 0;
    }

    // __RTDynamicCast(creature->getController() [Object +0x2c], PlayerCreatureController)
    void *castToPlayerCreatureController(Object *creature)
    {
        Controller *const controller = creature ? creature->getController() : 0;
        return controller ? static_cast<void *>(dynamic_cast<PlayerCreatureController *>(controller)) : 0;
    }

    float playerControllerGetSpeed(void *controller) { return static_cast<PlayerCreatureController *>(controller)->getTransformSendSpeed(); }   // slot 12

    void playerControllerSetCameraYaw(void *controller, float yaw, bool flag) { static_cast<PlayerCreatureController *>(controller)->setCameraYaw(yaw, flag); }

    float creatureGetTurnRate(Object *creature, float speed, bool flag) { return creatureOf(creature)->getTurnRate(speed, flag); }

    bool creatureHasState(Object *creature, int state) { return creatureOf(creature)->hasState(static_cast<uint8_t>(state)); }

    void creatureGetStateKey(Object *creature, int *low, int *high)   // edx:eax of the 64 bit states word
    {
        const uint64_t states = creatureOf(creature)->getStates();
        *low = static_cast<int>(states & 0xffffffffu);
        *high = static_cast<int>(states >> 32);
    }

    int creatureGetPosture(Object *creature) { return creatureOf(creature)->getVisualPosture(); }   // byte at +0x3d4
    float creatureGetScale(Object *creature) { return creatureOf(creature)->getScaleFactor(); }     // float at +0x734
    Object *creatureGetMount(Object *creature) { return creatureOf(creature)->getMountedCreature(); }
    uint32_t objectGetGameObjectType(Object *object) { return static_cast<uint32_t>(object->asClientObject()->getGameObjectType()); }
    float mountGetSeatHeight(Object *mount) { return creatureOf(mount)->getCameraHeight(); }

    // *(byte *)(this + 0x3bc) = value on the mount (TangibleObject::m_untargettableOverride; isTargettable answers false while it is set).
    // FreeChaseCamera::setHidden calls it for the jetpack of the player's mount; the original does not test the type (the mount is a creature).
    void objectSetAttachmentFlag(Object *object, bool value)
    {
        if (CreatureObject *const creature = creatureOf(object))
            creature->setUntargettableOverride(value);
    }
}

namespace CameraPlayerBinding
{
    void install()
    {
        CameraExternals::Hooks &h = CameraExternals::hooks();
        h.getCreature = &getCreature;
        h.objectIsJetpack = &objectIsJetpack;
        h.castToPlayerCreatureController = &castToPlayerCreatureController;
        h.playerControllerGetSpeed = &playerControllerGetSpeed;
        h.playerControllerSetCameraYaw = &playerControllerSetCameraYaw;
        h.creatureGetTurnRate = &creatureGetTurnRate;
        h.creatureHasState = &creatureHasState;
        h.creatureGetStateKey = &creatureGetStateKey;
        h.creatureGetPosture = &creatureGetPosture;
        h.creatureGetScale = &creatureGetScale;
        h.creatureGetMount = &creatureGetMount;
        h.objectGetGameObjectType = &objectGetGameObjectType;
        h.mountGetSeatHeight = &mountGetSeatHeight;
        h.objectSetAttachmentFlag = &objectSetAttachmentFlag;   // fired live in session 7
        s_installed = true;
    }

    bool isInstalled() { return s_installed; }
}
