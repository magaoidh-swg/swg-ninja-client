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

    // dynamic_cast<PlayerCreatureController *>(creature->getController())
    void *castToPlayerCreatureController(Object *creature)
    {
        Controller *const controller = creature ? creature->getController() : 0;
        return controller ? static_cast<void *>(dynamic_cast<PlayerCreatureController *>(controller)) : 0;
    }

    float playerControllerGetSpeed(void *controller) { return static_cast<PlayerCreatureController *>(controller)->getTransformSendSpeed(); }

    void playerControllerSetCameraYaw(void *controller, float yaw, bool moveRelativeToCamera) { static_cast<PlayerCreatureController *>(controller)->setCameraYaw(yaw, moveRelativeToCamera); }

    float creatureGetTurnRate(Object *creature, float speed, bool ignoreMountOverride) { return creatureOf(creature)->getTurnRate(speed, ignoreMountOverride); }

    bool creatureHasState(Object *creature, int state) { return creatureOf(creature)->hasState(static_cast<uint8_t>(state)); }

    void creatureGetStateKey(Object *creature, int *low, int *high)   // the two halves of the 64 bit states word
    {
        const uint64_t states = creatureOf(creature)->getStates();
        *low = static_cast<int>(states & 0xffffffffu);
        *high = static_cast<int>(states >> 32);
    }

    int creatureGetPosture(Object *creature) { return creatureOf(creature)->getVisualPosture(); }
    float creatureGetScale(Object *creature) { return creatureOf(creature)->getScaleFactor(); }
    Object *creatureGetMount(Object *creature) { return creatureOf(creature)->getMountedCreature(); }
    uint32_t objectGetGameObjectType(Object *object) { return static_cast<uint32_t>(object->asClientObject()->getGameObjectType()); }
    float mountGetSeatHeight(Object *mount) { return creatureOf(mount)->getCameraHeight(); }

    // sets TangibleObject::m_untargettableOverride on the mount (isTargettable answers false while it is set).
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
        h.objectSetAttachmentFlag = &objectSetAttachmentFlag;
        s_installed = true;
    }

    bool isInstalled() { return s_installed; }
}
