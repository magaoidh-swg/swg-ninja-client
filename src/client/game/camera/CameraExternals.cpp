// CameraExternals.cpp -- see CameraExternals.h.
#include "CameraExternals.h"

#include "Fatal.h"
#include "Vector.h"

#include <set>
#include <string>

namespace
{
    std::set<std::string> &logged()
    {
        static std::set<std::string> s;
        return s;
    }

    CameraExternals::Hooks &storage()
    {
        static CameraExternals::Hooks h = {};
        return h;
    }

    void defaultHideObject(Object *)
    {
        CameraExternals::unimplemented("RenderWorld hide-object list: the object stays visible in the camera");
    }

    void defaultDrawScene(Object *)
    {
        CameraExternals::unimplemented("RenderWorld::drawScene: nothing is rendered by this camera");
    }

    bool defaultLoadFile(const char *, std::vector<uint8_t> &)
    {
        CameraExternals::unimplemented("sharedFile: no file source is registered for the camera data files (camera/freechasecamera.iff)");
        return false;
    }

    // FreeChaseCamera environment: every neighbour class that is not reconstructed answers "nothing there" (never a made-up success)
    Object *defaultGetCreature(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: ClientObject::asCreatureObject: the target is not treated as a creature");
        return nullptr;
    }
    Object *defaultCastToShip(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: dynamic_cast<ShipObject *>: the target is not treated as a ship");
        return nullptr;
    }
    void *defaultCastToController(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: dynamic_cast<PlayerCreatureController *>: no player controller");
        return nullptr;
    }
    float defaultControllerGetSpeed(void *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: PlayerCreatureController speed (vtable +0x30): 0 is used");
        return 0.0f;
    }
    void defaultControllerSetCameraYaw(void *, float, bool)
    {
        CameraExternals::unimplemented("FreeChaseCamera: PlayerCreatureController camera yaw is not passed on");
    }
    float defaultCreatureGetTurnRate(Object *, float, bool)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject turn rate: 0 is used");
        return 0.0f;
    }
    bool defaultCreatureHasState(Object *, int)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject::hasState: no state is reported");
        return false;
    }
    void defaultCreatureGetStateKey(Object *, int *low, int *high)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject state key: 0 is used");
        *low = 0;
        *high = 0;
    }
    int defaultCreatureGetPosture(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject posture (+0x3d4): 0 is used");
        return 0;
    }
    float defaultCreatureGetScale(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject scale (+0x734): 1.0 is used");
        return 1.0f;
    }
    Object *defaultCreatureGetMount(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CreatureObject mount: no mount is reported");
        return nullptr;
    }
    uint32_t defaultGetGameObjectType(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: ClientObject::getGameObjectType: 0 is used");
        return 0;
    }
    float defaultMountGetSeatHeight(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: mount seat height: 0 is used");
        return 0.0f;
    }
    bool defaultIsJetpack(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: jetpack template test: never a jetpack");
        return false;
    }
    void defaultSetAttachmentFlag(Object *, bool)
    {
        CameraExternals::unimplemented("FreeChaseCamera: attachment flag is not set");
    }
    bool defaultClientObjectHasAttachment(Object *)
    {
        CameraExternals::unimplemented("FreeChaseCamera: equipment slot attachment test: no attachment is reported");
        return false;
    }
    bool defaultAppearanceSetFirstPersonFlag(Object *, bool)
    {
        CameraExternals::unimplemented("FreeChaseCamera: appearance first person flag (appearance vtable +0x74, byte +0x64) is not set");
        return false;
    }
    bool defaultMouseLook()
    {
        CameraExternals::unimplemented("FreeChaseCamera: Game mouse look state: off is assumed");
        return false;
    }
    bool defaultAutoTurn()
    {
        CameraExternals::unimplemented("FreeChaseCamera: Game ground scene auto turn test: false is assumed");
        return false;
    }
    bool defaultNoRollCorrection()
    {
        CameraExternals::unimplemented("FreeChaseCamera: Game flag: false is assumed (the roll correction runs)");
        return false;
    }
    int defaultCursorMode()
    {
        CameraExternals::unimplemented("FreeChaseCamera: Game cursor mode option: 0 is assumed");
        return 0;
    }
    bool defaultCollide(CellProperty *, const Vector &, const Vector &, Vector &)
    {
        CameraExternals::unimplemented("FreeChaseCamera: CollisionWorld segment query: the camera never collides");
        return false;
    }
    void defaultAnnounceCameraMode(int)
    {
        CameraExternals::unimplemented("FreeChaseCamera: camera mode announcement is not shown");
    }
    Object *defaultGetPlayer()
    {
        CameraExternals::unimplemented("DebugPortalCamera: Game::getPlayer is not bound");
        return nullptr;
    }
    void defaultWarpClient(void *, const Transform &)
    {
        CameraExternals::unimplemented("DebugPortalCamera: PlayerCreatureController::sendDataTransform is not bound; the player is not dragged along the camera path");
    }
}

void CameraExternals::unimplemented(const char *what)
{
    if (logged().insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

bool CameraExternals::wasUnimplementedLogged(const char *what)
{
    return logged().count(what) != 0;
}

void CameraExternals::resetHooks()
{
    Hooks &h = storage();
    h.renderWorldHideObject = &defaultHideObject;
    h.renderWorldDrawScene = &defaultDrawScene;
    h.getScreenShaderName = nullptr;
    h.loadFile = &defaultLoadFile;
    h.getCreature = &defaultGetCreature;
    h.castToShip = &defaultCastToShip;
    h.castToPlayerCreatureController = &defaultCastToController;
    h.playerControllerGetSpeed = &defaultControllerGetSpeed;
    h.playerControllerSetCameraYaw = &defaultControllerSetCameraYaw;
    h.creatureGetTurnRate = &defaultCreatureGetTurnRate;
    h.creatureHasState = &defaultCreatureHasState;
    h.creatureGetStateKey = &defaultCreatureGetStateKey;
    h.creatureGetPosture = &defaultCreatureGetPosture;
    h.creatureGetScale = &defaultCreatureGetScale;
    h.creatureGetMount = &defaultCreatureGetMount;
    h.objectGetGameObjectType = &defaultGetGameObjectType;
    h.mountGetSeatHeight = &defaultMountGetSeatHeight;
    h.objectIsJetpack = &defaultIsJetpack;
    h.objectSetAttachmentFlag = &defaultSetAttachmentFlag;
    h.clientObjectHasAttachment = &defaultClientObjectHasAttachment;
    h.appearanceSetFirstPersonFlag = &defaultAppearanceSetFirstPersonFlag;
    h.gameIsMouseLookActive = &defaultMouseLook;
    h.gameIsGroundSceneWithAutoTurn = &defaultAutoTurn;
    h.gameFlagNoRollCorrection = &defaultNoRollCorrection;
    h.gameGetCursorMode = &defaultCursorMode;
    h.collideSegment = &defaultCollide;
    h.announceCameraMode = &defaultAnnounceCameraMode;
    h.gameGetPlayer = &defaultGetPlayer;
    h.playerControllerWarpClient = &defaultWarpClient;
}

CameraExternals::Hooks &CameraExternals::hooks()
{
    static bool initialised = false;
    if (!initialised)
    {
        initialised = true;
        resetHooks();
    }
    return storage();
}
