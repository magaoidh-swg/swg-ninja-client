// FreeChaseCamera.cpp -- see FreeChaseCamera.h for the layout.
//
// Numerical fidelity: every statement replays the x87 evaluation order and the store points of the machine code (X87::Rounder after every operation,
// floats where the original stored with fst / fstp).  The flag tests of the original (`fcomp` / `test ah,N` / `jp` / `jnp` / `je` / `jne`) are written
// as the small predicates below; each use names the original condition.
#include "FreeChaseCamera.h"
#include "CameraExternals.h"
#include "CameraMath.h"
#include "ConfigClientGame.h"

#include "CellProperty.h"
#include "ConfigFile.h"
#include "Iff.h"
#include "LocalMachineOptionManager.h"
#include "MessageQueue.h"
#include "Object.h"
#include "Tag.h"

#include <cmath>
#include <cstddef>

using namespace CameraMath;

namespace
{
    // statics (data section)
    int   s_cameraMode = 0;                  // 0 chase, 1 free look
    int   s_currentSetting = -1;             // initial value 0xffffffff
    float s_pitch = 0.0f;
    float s_zoomSpeed = 0.0f;
    float s_spinYawSpeed = 0.0f;
    float s_maximumPitch = 0.0f;
    bool  s_singleRayCollision = false;
    bool  s_optionsInitialised = false;
    bool  s_constantsInitialised = false;

    const float kPointOne = 0.1f;
    const float kEighth = 0.125f;
    const float kQuarter = 0.25f;
    const float kHalf = 0.5f;
    const float kDegreesToRadians = 0.0055555557f;
    const float kOne = 1.0f;
    const int   kMountedState = 0x1b;         // state index tested through CreatureObject::hasState

    // "a < b" after fcomp: C0 set, C2 clear (jnp on `test ah,5`)
    inline bool lessOrdered(double a, double b) { return a < b; }
    // jne on `test ah,0x41`: a <= b or unordered
    inline bool notGreater(double a, double b) { return !(a > b); }

    void ensureConstants()
    {
        if (s_constantsInitialised)
            return;
        s_constantsInitialised = true;
        X87::Rounder r;
        const float halfPi = F(r(D(kPi) * D(kHalf)));            // fld pi; fmul 0.5; fstp
        const float quarterPi = F(r(D(kPi) * D(kQuarter)));      // fld pi; fmul 0.25; fstp
        s_spinYawSpeed = F(r(D(quarterPi) * D(kHalf)));          // fld; fmul 0.5; fstp
        s_maximumPitch = F(r(D(halfPi) - r(D(kPi) * 0.015625)));   // fld pi; fmul 1/64; fsubr; fstp
    }

    // written once with the integer 0 by and read by FreeChaseCamera::alter only
    const float kUnusedYOffset = 0.0f;

    // does the template name contain "jetpack"; see CameraExternals
    inline bool isJetpack(Object *object) { return CameraExternals::hooks().objectIsJetpack(object); }
}

void FreeChaseCamera::installStaticInitialisers() { ensureConstants(); }

void FreeChaseCamera::resetStatics()
{
    s_cameraMode = 0;
    s_currentSetting = -1;
    s_pitch = 0.0f;
    s_zoomSpeed = 0.0f;
    s_singleRayCollision = false;
    s_optionsInitialised = false;
    s_constantsInitialised = false;
    ensureConstants();
}

int FreeChaseCamera::getCameraMode() { return s_cameraMode; }
int FreeChaseCamera::getCurrentSetting() { return s_currentSetting; }
void FreeChaseCamera::setCurrentSetting(int setting) { s_currentSetting = setting; }
float FreeChaseCamera::getPitch() { return s_pitch; }
void FreeChaseCamera::setPitch(float pitch) { s_pitch = pitch; }
float FreeChaseCamera::getSpinYawSpeed() { ensureConstants(); return s_spinYawSpeed; }
void FreeChaseCamera::setSpinYawSpeed(float speed) { s_spinYawSpeed = speed; }
float FreeChaseCamera::getMaximumPitch() { ensureConstants(); return s_maximumPitch; }
void FreeChaseCamera::setZoomSpeed(float speed) { s_zoomSpeed = speed; }
void FreeChaseCamera::setSingleRayCollision(bool singleRay) { s_singleRayCollision = singleRay; }

// stores the mode and announces it (the chat / system message for mode 1 or 0: with the string)
void FreeChaseCamera::setCameraMode(int mode)
{
    s_cameraMode = mode;
    CameraExternals::hooks().announceCameraMode(mode);
}

FreeChaseCamera::FreeChaseCamera()
: GameCamera(),
  m_inputQueue(nullptr),
  m_target(),
  m_postureKey(0xff),
  m_stateKeyLow(0),
  m_stateKeyHigh(0),
  m_targetOffset(0.0f, 0.0f, 0.0f),
  m_currentOffset(0.0f, 0.0f, 0.0f),
  m_yaw(0.0f),
  m_spinYaw(0.0f),
  m_targetDistance(0.0f),
  m_zoomScale(1.0f),
  m_targetRadius(0.0f),
  m_distance(0.0f),
  m_hidden(false),
  m_yawVelocity(0.0f),
  m_zoomLevelCount(0),
  m_zoomLevels(nullptr),
  m_firstPersonRatio(0.5f),
  m_defaultOffset(0.0f, 0.0f, 0.0f),
  m_postureOffsets(new OffsetMap),
  m_stateOffsets(new OffsetMap),
  m_callback(nullptr),
  m_callbackData(nullptr),
  m_callbackFlag(false),
  m_spinning(false)
{
    ensureConstants();
    if (!s_optionsInitialised)
    {
        // first construction: the spin yaw speed comes from [ClientGame] spinYawDegreesPerSecond (default: the current value in degrees) and the options
        // are registered with the LocalMachineOptionManager
        //   6d605c: fld 180.0; fdiv pi; fmul; fstp [esp]  (the default argument is stored as a float)
        //   6d607c: call ConfigFile::getKeyFloat("ClientGame", "spinYawDegreesPerSecond", default)
        //   6d6081: fld pi; fmul st(1); fmul 1/180; fstp
        X87::Rounder r;
        const float defaultDegrees = F(r(r(D(180.0f) / D(kPi)) * D(s_spinYawSpeed)));
        const float degrees = ConfigClientGame::getSpinYawDegreesPerSecond(defaultDegrees);
        s_spinYawSpeed = F(r(r(D(kPi) * D(degrees)) * D(kDegreesToRadians)));
        s_zoomSpeed = ConfigClientGame::getFreeChaseCameraZoomSpeed();
        if (LocalMachineOptionManager::isInstalled())
        {
            LocalMachineOptionManager::registerOption(s_cameraMode, "ClientGame/FreeChaseCamera", "cameraMode");
            LocalMachineOptionManager::registerOption(s_currentSetting, "ClientGame/FreeChaseCamera", "currentSetting");
            LocalMachineOptionManager::registerOption(s_pitch, "ClientGame/FreeChaseCamera", "pitch");
            LocalMachineOptionManager::registerOption(s_zoomSpeed, "ClientGame/FreeChaseCamera", "cameraZoomSpeed");
        }
        else
            CameraExternals::unimplemented("FreeChaseCamera: LocalMachineOptionManager is not installed, the camera options are not persisted");
        s_optionsInitialised = true;
    }

    std::vector<uint8_t> bytes;
    if (CameraExternals::hooks().loadFile("camera/freechasecamera.iff", bytes))
    {
        Iff iff(bytes);
        iff.enterForm(0x46434853u);               // 'FCHS'
        iff.enterForm(0x30303030u);               // '0000'
        iff.enterChunk(0x5a4f4f4du);              // 'ZOOM'
        m_zoomLevelCount = static_cast<int>(iff.getChunkLengthTotal() / 4);
        m_zoomLevels = new float[static_cast<size_t>(m_zoomLevelCount)];
        for (int i = 0; i < m_zoomLevelCount; ++i)
        {
            const float value = iff.read_float();
            X87::Rounder r;
            m_zoomLevels[i] = F(r(D(ConfigClientGame::getFreeChaseCameraMaximumZoom()) * D(value)));
        }
        iff.exitChunk();
        iff.enterChunk(0x46525354u);              // 'FRST'
        m_firstPersonRatio = iff.read_float();
        iff.exitChunk();
        iff.enterChunk(0x44454648u);              // 'DEFH'
        m_defaultOffset = Vector(0.0f, iff.read_float(), 0.0f);
        iff.exitChunk();
        iff.enterChunk(0x5053484du);              // 'PSHM': posture, state, height (0 <= posture < 15, 0 <= state < 0x22)
        while (iff.getChunkLengthLeft() != 0)
        {
            const int posture = iff.read_int32();
            const int state = iff.read_int32();
            const float height = iff.read_float();
            if (posture >= 0 && posture < 0xf && state >= 0 && state < 0x22)
                m_stateOffsets->insert(std::make_pair((posture << 16) | state, Vector(0.0f, height, 0.0f)));   // an existing key stays
        }
        iff.exitChunk();
        iff.enterChunk(0x5053544du);              // 'PSTM': posture, height
        while (iff.getChunkLengthLeft() != 0)
        {
            const int posture = iff.read_int32();
            const float height = iff.read_float();
            if (posture >= 0 && posture < 0xf)
                (*m_postureOffsets)[posture] = Vector(0.0f, height, 0.0f);
        }
        iff.exitChunk();
        iff.exitForm();
        iff.exitForm();
    }
    if (s_currentSetting < 0 || m_zoomLevelCount <= s_currentSetting)
        s_currentSetting = m_zoomLevelCount / 2;
}

// The queue pointer is cleared, the target watcher is detached, the zoom levels and both maps are released
FreeChaseCamera::~FreeChaseCamera()
{
    m_inputQueue = nullptr;
    m_target = static_cast<Object *>(nullptr);
    delete[] m_zoomLevels;
    m_zoomLevels = nullptr;
    delete m_postureOffsets;
    delete m_stateOffsets;
}

void FreeChaseCamera::setCallback(Callback callback, void *data)
{
    m_callback = callback;
    m_callbackData = data;
    m_callbackFlag = m_hidden;
}

void FreeChaseCamera::setZoomScale(float scale)
{
    if (0.0f <= scale)
        m_zoomScale = scale;
}

// A new target: the watcher moves, the radius of the target's appearance and the heading of the target are taken, the cached state is
// invalidated and both offsets start at zero.
void FreeChaseCamera::setTarget(Object *target)
{
    if (m_target.getPointer() != target)
        m_target = target;
    Object *const t = m_target.getPointer();
    m_targetRadius = (t && t->getAppearance()) ? t->getAppearanceSphereRadius() : 0.0f;
    m_yaw = t ? x87Atan2(t->getTransform_o2w().matrix[0][2], t->getTransform_o2w().matrix[2][2]) : 0.0f;   // fld [+8]; fld [+0x28]; fpatan
    m_postureKey = 0xff;
    m_stateKeyLow = 0;
    m_stateKeyHigh = 0;
    m_targetOffset = Vector::zero;
    m_currentOffset = Vector::zero;
}

void FreeChaseCamera::setActive(bool active)
{
    if (active && !isActive() && m_target.getPointer())
        setTarget(m_target.getPointer());
    Object::setActive(active);
}

// Picks the offset of the focus point above the target: the creature's posture / state key is compared with the cached one; on a change the
// first matching state entry (ascending key order) of the state table is used, else the posture table, else the default offset; each is scaled by the
// creature scale (1.0 when mounted) and the mount seat height is added; then the current offset moves a quarter of the way to it.
void FreeChaseCamera::updateTargetOffset()
{
    const CameraExternals::Hooks &env = CameraExternals::hooks();
    X87::Rounder r;
    Object *const target = m_target.getPointer();
    Object *const creature = env.getCreature(target);
    if (!creature)
    {
        // no creature: the offset is the position of the target's appearance sphere centre (zero without an appearance), taken as is
        const Vector center = (target && target->getAppearance()) ? target->getAppearanceSphereCenter() : Vector::zero;
        m_currentOffset = center;
        return;
    }

    const bool mounted = env.creatureHasState(creature, kMountedState);
    const unsigned char posture = static_cast<unsigned char>(env.creatureGetPosture(creature));
    int keyLow = 0, keyHigh = 0;
    env.creatureGetStateKey(creature, &keyLow, &keyHigh);
    float scale;
    Object *mount = nullptr;
    bool mountIsVehicle = false;
    if (!mounted)
        scale = env.creatureGetScale(creature);
    else
    {
        scale = 1.0f;
        mount = env.creatureGetMount(creature);
        if (mount)
        {
            const uint32_t type = env.objectGetGameObjectType(mount);
            mountIsVehicle = (type == 0x10000u) || ((type & 0xffffff00u) == 0x10000u);
        }
        else
            mountIsVehicle = false;
    }
    float seatHeight;
    if (mount && !mountIsVehicle)
        seatHeight = env.mountGetSeatHeight(mount);
    else
        seatHeight = 0.0f;

    if (m_postureKey != posture || m_stateKeyLow != keyLow || m_stateKeyHigh != keyHigh)
    {
        m_postureKey = posture;
        m_stateKeyLow = keyLow;
        m_stateKeyHigh = keyHigh;
        bool found = false;
        for (OffsetMap::const_iterator i = m_stateOffsets->begin(); i != m_stateOffsets->end() && !found; ++i)
        {
            if ((i->first >> 16) == static_cast<int>(static_cast<signed char>(posture)) && env.creatureHasState(creature, i->first & 0xff))
            {
                m_targetOffset.x = F(r(D(scale) * D(i->second.x)));
                m_targetOffset.y = F(r(D(scale) * D(i->second.y)));
                m_targetOffset.z = F(r(D(scale) * D(i->second.z)));
                if (mounted)
                {
                    const float ux = F(r(D(Vector::unitY.x) * D(seatHeight)));
                    const float uy = F(r(D(Vector::unitY.y) * D(seatHeight)));
                    const float uz = F(r(D(Vector::unitY.z) * D(seatHeight)));
                    m_targetOffset.x = F(r(D(ux) + D(m_targetOffset.x)));
                    m_targetOffset.y = F(r(D(uy) + D(m_targetOffset.y)));
                    m_targetOffset.z = F(r(D(uz) + D(m_targetOffset.z)));
                }
                found = true;
            }
        }
        if (!found)
        {
            OffsetMap::const_iterator p = m_postureOffsets->find(static_cast<int>(static_cast<signed char>(posture)));   // lower bound + key check
            const Vector value = (p == m_postureOffsets->end()) ? m_defaultOffset : p->second;
            m_targetOffset.x = F(r(D(scale) * D(value.x)));
            m_targetOffset.y = F(r(D(scale) * D(value.y)));
            m_targetOffset.z = F(r(D(scale) * D(value.z)));
            if (mounted)
            {
                const float ux = F(r(D(Vector::unitY.x) * D(seatHeight)));
                const float uy = F(r(D(Vector::unitY.y) * D(seatHeight)));
                const float uz = F(r(D(Vector::unitY.z) * D(seatHeight)));
                m_targetOffset.x = F(r(D(ux) + D(m_targetOffset.x)));
                m_targetOffset.y = F(r(D(uy) + D(m_targetOffset.y)));
                m_targetOffset.z = F(r(D(uz) + D(m_targetOffset.z)));
            }
        }
    }

    m_currentOffset.x = F(r(r(r(D(m_targetOffset.x) - D(m_currentOffset.x)) * D(kQuarter)) + D(m_currentOffset.x)));
    m_currentOffset.y = F(r(r(r(D(m_targetOffset.y) - D(m_currentOffset.y)) * D(kQuarter)) + D(m_currentOffset.y)));
    m_currentOffset.z = F(r(r(r(D(m_targetOffset.z) - D(m_currentOffset.z)) * D(kQuarter)) + D(m_currentOffset.z)));
}

// The first person state: `hidden` hides the target (and the jetpack of a mount) from this camera, or with showAttachmentsInFirstPerson
// only clears the first person flag of the appearance; showing undoes it.
void FreeChaseCamera::setHidden(bool hidden)
{
    const CameraExternals::Hooks &env = CameraExternals::hooks();
    Object *const target = m_target.getPointer();
    if (hidden)
    {
        m_hidden = true;
        if (!ConfigClientGame::getShowAttachmentsInFirstPerson())
        {
            clearObjectsToHide();
            addObjectToHide(target);
            Object *const creature = env.getCreature(target);
            if (creature)
            {
                Object *const mount = env.creatureGetMount(creature);
                if (mount && isJetpack(mount))
                {
                    addObjectToHide(mount);
                    env.objectSetAttachmentFlag(mount, true);
                }
            }
        }
        else if (target)
            env.appearanceSetFirstPersonFlag(target, false);
    }
    else
    {
        m_hidden = false;
        if (!ConfigClientGame::getShowAttachmentsInFirstPerson())
        {
            clearObjectsToHide();
            Object *const creature = env.getCreature(target);
            if (creature)
            {
                Object *const mount = env.creatureGetMount(creature);
                if (mount && isJetpack(mount))
                    env.objectSetAttachmentFlag(mount, false);
            }
        }
        else if (target)
        {
            if (!env.clientObjectHasAttachment(target))
                env.appearanceSetFirstPersonFlag(target, true);
        }
    }
}

float FreeChaseCamera::alter(float elapsedTime)
{
    if (!isActive() || !m_target.getPointer())
        return 0.0f;                                                       // fld = 0.0

    const CameraExternals::Hooks &env = CameraExternals::hooks();
    X87::Rounder r;
    const float dt = elapsedTime;

    // 6d69ac: outside free look the spin yaw is folded into the yaw
    if (s_cameraMode != 1)
    {
        const float sum = F(r(D(m_yaw) + D(m_spinYaw)));
        m_spinYaw = 0.0f;
        m_yaw = sum;
    }

    updateTargetOffset();                                                  // 6d69da

    Object *const target = m_target.getPointer();
    Object *const creature = env.getCreature(target);                      // esi / [ebp-0x20]
    Object *const ship = env.castToShip(target);                           // [ebp-0x68]
    void *const controller = creature ? env.castToPlayerCreatureController(creature) : nullptr;   // [ebp-0x50]
    const bool mouseLook = env.gameIsMouseLookActive();                    // [ebp-0x49]
    float speed = 0.0f;                                                    // [ebp-0x2c]
    double turnRate = 0.0;
    if (controller)
    {
        speed = env.playerControllerGetSpeed(controller);                  // controller vtable +0x30
        turnRate = D(env.creatureGetTurnRate(creature, speed, false));
    }
    const float maxYawStep = F(r(r(r(D(kPi) * turnRate) * D(dt)) * D(kDegreesToRadians)));   // [ebp-0x58]

    // ---- input messages ----
    float yawInput = 0.0f;                                                 // [ebp-0x14]
    bool freeLookYaw = false;                                              // [ebp-0xd]
    float yawDelta = 0.0f;                                                 // [ebp-0x24]
    float pitchDelta = 0.0f;                                               // [ebp-0x30]
    const int count = m_inputQueue->getNumberOfMessages();
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_inputQueue->getMessage(i, &message, &value, static_cast<uint32_t *>(nullptr));
        bool resetSpinning = true;
        switch (message)
        {
        case MSG_yawRate:
            yawDelta = F(r(r(D(value) * D(dt)) + D(yawDelta)));
            break;
        case MSG_pitchRate:
            pitchDelta = F(r(r(D(value) * D(dt)) + D(pitchDelta)));
            break;
        case MSG_yaw:
            yawDelta = F(r(D(value) + D(yawDelta)));
            break;
        case MSG_pitch:
            pitchDelta = F(r(D(value) + D(pitchDelta)));
            break;
        case MSG_zoomStep:
        case MSG_zoomStepAlt:
        {
            int next;
            if (value <= 0.0f || std::isnan(value))
            {
                const int a = m_zoomLevelCount - 1;
                const int b = s_currentSetting + 1;
                next = (a < b) ? a : b;
            }
            else
            {
                const int a = s_currentSetting - 1;
                next = (a < 0) ? 0 : a;
            }
            s_currentSetting = next;
            if (m_zoomLevels)
                m_targetDistance = m_zoomLevels[s_currentSetting];
            resetSpinning = false;
            break;
        }
        case MSG_freeLook:
            if (s_cameraMode == 1)
                freeLookYaw = true;
            break;
        case 0x5e:
            m_spinYaw = 0.0f;
            break;
        case MSG_toggleMode:
            setCameraMode(s_cameraMode == 0 ? 1 : 0);
            break;
        case MSG_toggleSpin:
            m_spinning = !m_spinning;
            resetSpinning = false;
            break;
        case MSG_mouseYaw:
            if (!mouseLook)
                yawInput = F(r(D(value) + D(yawInput)));
            break;
        default:
            resetSpinning = false;
            break;
        }
        if (resetSpinning)
            m_spinning = false;
    }

    const int cursorMode = env.gameGetCursorMode();
    if (m_spinning)
        yawDelta = F(r(r(D(s_spinYawSpeed) * D(dt)) + D(yawDelta)));
    bool yawToSpin = freeLookYaw;
    if (env.gameIsGroundSceneWithAutoTurn())
    {
        if (cursorMode == 1)
            yawToSpin = true;                                              // 6d6cb6: the delta goes to the spin yaw in any case
        else if (cursorMode == 3)
        {
            const float sum = F(r(D(m_yaw) + D(m_spinYaw)));
            m_spinYaw = 0.0f;
            m_yaw = sum;
        }
        else
        {
            const float turn = env.playerControllerGetSpeed(controller);   // the original calls controller vtable +0x30 without a null check
            if (0.0f < turn)
            {
                const float limit = F(r(D(kPi) * D(kEighth)));
                const float x = F(r(r(D(turn) * D(m_spinYaw)) * D(kPointOne)));
                const double chosen = (D(limit) < D(x)) ? D(limit) : D(x);       // fcomp [x]: limit < x -> the limit, else x
                m_spinYaw = F(r(D(m_spinYaw) - chosen));
            }
        }
    }
    if (yawToSpin)
        m_spinYaw = F(r(D(yawDelta) + D(m_spinYaw)));
    else
        m_yaw = F(r(D(yawDelta) + D(m_yaw)));

    // 6d6cd6: the spin yaw stays within [-pi, pi]
    if (kPi < m_spinYaw)
        m_spinYaw = F(r(D(m_spinYaw) - r(D(kPi) + D(kPi))));
    else if (m_spinYaw < -kPi)
        m_spinYaw = F(r(r(D(kPi) + D(kPi)) + D(m_spinYaw)));

    s_pitch = F(r(D(s_pitch) + D(pitchDelta)));

    // the yaw input is limited to +-maxYawStep (min first, then max)
    {
        const float negative = -maxYawStep;
        const float upper = lessOrdered(D(yawInput), D(maxYawStep)) ? yawInput : maxYawStep;
        yawInput = lessOrdered(D(negative), D(upper)) ? upper : negative;
    }
    // and its change rate is limited: it follows the previous velocity with the elapsed time as the blend factor when it grows in magnitude
    {
        const float previous = m_yawVelocity;
        const bool growingPositive = (0.0f < yawInput) && !(previous < 0.0f || std::isnan(previous)) && (yawInput > previous);
        const bool growingNegative = lessOrdered(D(yawInput), 0.0) && (previous <= 0.0f && !std::isnan(previous)) && lessOrdered(D(yawInput), D(previous));
        if (growingPositive || growingNegative)
            yawInput = F(r(r(r(D(yawInput) - D(previous)) * D(dt)) + D(previous)));
    }

    bool addYaw;
    if (0.0f < speed)
        addYaw = true;
    else if (m_hidden)
        addYaw = true;
    else
        addYaw = (s_cameraMode == 1);
    if (addYaw)
    {
        if (!m_hidden && s_cameraMode != 1)
        {
            const float scale = lessOrdered(D(speed), 1.0) ? speed : 1.0f;
            yawInput = F(r(D(yawInput) * D(scale)));
        }
        m_yaw = F(r(D(yawInput) + D(m_yaw)));
        if (cursorMode == 1)
            m_spinYaw = F(r(D(m_spinYaw) - D(yawInput)));
    }

    if (controller)
    {
        bool flag = (s_cameraMode == 1);
        if (cursorMode == 1)
            flag = false;
        env.playerControllerSetCameraYaw(controller, m_yaw, flag);
    }
    m_yawVelocity = yawInput;
    m_targetDistance = m_zoomLevels[s_currentSetting];                     // no null check in the original

    // pitch limits: hidden (first person) allows +-maximum, the chase view -1.0 .. maximum
    {
        const float low = m_hidden ? -s_maximumPitch : -1.0f;
        if (lessOrdered(D(s_pitch), D(low)))
            s_pitch = low;
        else if (!notGreater(D(s_pitch), D(s_maximumPitch)))
            s_pitch = s_maximumPitch;
    }

    if (m_zoomLevels)
    {
        const float zoomMaximum = m_zoomLevels[m_zoomLevelCount - 1];
        if (m_hidden)
        {
            if (lessOrdered(D(m_targetDistance), 0.0))
                m_targetDistance = 0.0f;
            else
                m_targetDistance = notGreater(D(m_targetDistance), D(zoomMaximum)) ? m_targetDistance : zoomMaximum;
        }
        else
        {
            const double low = (0.0f < s_pitch) ? 0.0 : D(-s_pitch);
            if (low > D(m_targetDistance))
                m_targetDistance = F(low);
            else
                m_targetDistance = notGreater(D(m_targetDistance), D(zoomMaximum)) ? m_targetDistance : zoomMaximum;
        }
    }

    // a mounted creature or a ship stretches the distance with the zoom setting
    if (((creature && env.creatureHasState(creature, kMountedState)) || ship) && m_zoomLevelCount > 1)
        m_targetDistance = F(r(r(r(r(D(s_currentSetting) / D(m_zoomLevelCount - 1)) * D(m_zoomScale)) + D(kOne)) * D(m_targetDistance)));

    m_distance = F(r(r(r(D(m_targetDistance) - D(m_distance)) * D(s_zoomSpeed)) + D(m_distance)));

    // the camera lives in the cell of its target
    {
        CellProperty *const targetCell = target->getParentCell();
        if (getParentCell() != targetCell)
            setParentCell(targetCell);
    }
    CellProperty::setPortalTransitionsEnabled(false);

    // the base object whose transform the camera copies: the ship, else the creature, else (a mounted creature on a non-vehicle) the mount
    Object *base = ship ? ship : creature;
    if (creature && env.creatureHasState(creature, kMountedState))
    {
        Object *const mount = env.creatureGetMount(creature);
        if (mount)
        {
            const uint32_t type = env.objectGetGameObjectType(mount);
            const bool vehicle = (type == 0x10000u) || ((type & 0xffffff00u) == 0x10000u);
            if (!vehicle)
                base = mount;
        }
    }
    {
        const Transform o2c = base->getTransform_o2c();
        setTransform_o2p(o2c);                                               // raw copy of the 3x4 matrix + positionAndRotationChanged(false, oldPosition)
    }
    CellProperty::setPortalTransitionsEnabled(true);

    // the focus point offset, rotated into the target frame
    {
        const Vector v(0.0f, m_currentOffset.y, 0.0f);
        move_p(rotateL2P_4361f0(getTransform_o2p(), v));
    }
    {
        const Vector v(0.0f, kUnusedYOffset, 0.0f);
        move_p(rotateL2P_4361f0(getTransform_o2p(), v));
    }
    {
        const Vector v(m_currentOffset.x, 0.0f, m_currentOffset.z);
        move_p(rotateL2P_4361f0(getTransform_o2p(), v));
    }
    resetRotate_o2p();                                                     // identity rotation, translation kept, rotations := 0, rotationChanged(false)

    if (!env.gameFlagNoRollCorrection())
    {
        const float roll = -x87Atan2(getTransform_o2w().matrix[0][2], getTransform_o2w().matrix[2][2]);
        if (roll != 0.0f || std::isnan(roll))
            yaw_o(roll);
    }
    {
        const double extra = (s_cameraMode == 1) ? D(m_spinYaw) : 0.0;
        const float yaw = F(r(extra + D(m_yaw)));
        if (yaw != 0.0f || std::isnan(yaw))
            yaw_o(yaw);
    }
    {
        const float pitch = s_pitch;
        if (pitch != 0.0f || std::isnan(pitch))
            pitch_o(pitch);
    }

    // first person threshold: the camera hides the target and stays at the focus point when it is closer than ratio * creature scale
    const float scale = creature ? env.creatureGetScale(creature) : 1.0f;
    const float threshold = F(r(D(scale) * D(m_firstPersonRatio)));        // [ebp-0x54]
    if (lessOrdered(D(m_distance), D(threshold)))
        setHidden(true);                                                   // 6d729f
    else
    {
        setHidden(false);                                                  // 6d72ab
        if (s_singleRayCollision)
            collideSingleRay();
        else
            collideOffsetRays(ship);
        if (lessOrdered(D(m_distance), D(threshold)))                      // 6d78cc
            setHidden(true);
        else
            moveBack();                                                    // 6d78ee
    }

    if (m_callback)                                                        // 6d7965
    {
        if (m_callbackFlag != m_hidden)
        {
            m_callback(m_callbackData);
            m_callback = nullptr;
            m_callbackData = nullptr;
        }
    }
    GameCamera::alter(elapsedTime);
    return 0.0f;
}

namespace
{
    // the sum of squares of a difference vector the way the x87 code builds it: (dz*dz + dy*dy) + dx*dx
    inline double sumOfSquares(double dx, double dy, double dz, const X87::Rounder &r)
    {
        return r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
    }
}

// one ray from the camera position (o2w) backwards along the camera z axis by the wanted distance (m280); a hit pulls the
// current distance in to the contact point minus a quarter of the ray ratio.
void FreeChaseCamera::collideSingleRay()
{
    const CameraExternals::Hooks &env = CameraExternals::hooks();
    X87::Rounder r;
    const float distance = m_targetDistance;                               // [ebp-0x20]
    const Vector v(F(r(D(Vector::negativeUnitZ.x) * D(distance))), F(r(D(Vector::negativeUnitZ.y) * D(distance))), F(r(D(Vector::negativeUnitZ.z) * D(distance))));
    const Transform &o2w = getTransform_o2w();
    const Vector start(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);                            // [ebp-0x48 .. -0x40]
    const Vector w = rotateL2P_4361f0(getTransform_o2w(), v);
    const Vector end(F(r(D(start.x) + D(w.x))), F(r(D(start.y) + D(w.y))), F(r(D(start.z) + D(w.z))));   // [ebp-0x3c .. -0x34]
    Vector hit(0.0f, 0.0f, 0.0f);
    if (!env.collideSegment(getParentCell(), start, end, hit))
        return;

    const double lengthToEnd = std::sqrt(sumOfSquares(r(D(start.x) - D(end.x)), r(D(start.y) - D(end.y)), r(D(start.z) - D(end.z)), r));
    const double lengthToHit = std::sqrt(sumOfSquares(r(D(start.x) - D(hit.x)), r(D(start.y) - D(hit.y)), r(D(start.z) - D(hit.z)), r));
    const double lengthToEndR = r(lengthToEnd);
    const double lengthToHitR = r(lengthToHit);
    const float inverse = F(r(1.0 / lengthToEndR));                        // fld 1.0; fdiv st(2); fstp [ebp-0x18]
    double t = r(r(lengthToHitR * D(inverse)) - r(D(inverse) * D(kQuarter)));
    if (lessOrdered(t, 0.0))
        t = 0.0;
    else if (!notGreater(t, 1.0))
        t = 1.0;
    const double qz = r(r(r(D(end.z) - D(start.z)) * t) + D(start.z));
    const double qy = r(r(r(D(end.y) - D(start.y)) * t) + D(start.y));
    const double qx = r(r(r(D(end.x) - D(start.x)) * t) + D(start.x));
    const float dx = F(r(qx - D(start.x)));                                // fstp [ebp-0x20]
    const float dy = F(r(qy - D(start.y)));                                // fstp [ebp-0x18]
    const double dz = r(qz - D(start.z));                                  // stays on the stack
    m_distance = F(r(std::sqrt(r(r(r(dz * dz) + r(D(dy) * D(dy))) + r(D(dx) * D(dx))))));
}

// four rays offset by +-0.25 along the camera x and y axes: the nearest hit (smallest ray ratio) pulls
// the current distance in to that point (skipped for ships and when nothing was hit).
void FreeChaseCamera::collideOffsetRays(Object *ship)
{
    const CameraExternals::Hooks &env = CameraExternals::hooks();
    X87::Rounder r;
    const float distance = m_targetDistance;                               // [ebp-0x20]
    // the four offsets: unitX, negativeUnitX, unitY, negativeUnitY times 0.25
    Vector offsets[4];
    const Vector *units[4] = { &Vector::unitX, &Vector::negativeUnitX, &Vector::unitY, &Vector::negativeUnitY };
    for (int i = 0; i < 4; ++i)
        offsets[i] = Vector(F(r(D(units[i]->x) * D(kQuarter))), F(r(D(units[i]->y) * D(kQuarter))), F(r(D(units[i]->z) * D(kQuarter))));
    const Vector v(F(r(D(Vector::negativeUnitZ.x) * D(distance))), F(r(D(Vector::negativeUnitZ.y) * D(distance))), F(r(D(Vector::negativeUnitZ.z) * D(distance))));
    const Transform &o2w = getTransform_o2w();
    const Vector s(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);                // [ebp-0x30 / -0x28 / -0x24]
    const Vector w = rotateL2P_4361f0(getTransform_o2w(), v);
    const Vector e(F(r(D(s.x) + D(w.x))), F(r(D(s.y) + D(w.y))), F(r(D(s.z) + D(w.z))));   // E.x [ebp-0x14], E.y [ebp-0x58], E.z [ebp-0x50]

    bool anyHit = false;
    float best = 1.0f;                                                     // [ebp-0x2c]
    for (int i = 0; i < 4; ++i)
    {
        const Vector rotated = rotateL2P_4361f0(getTransform_o2w(), offsets[i]);
        const Vector start(F(r(D(rotated.x) + D(s.x))), F(r(D(rotated.y) + D(s.y))), F(r(D(rotated.z) + D(s.z))));      // [ebp-0x3c ..]
        const Vector rotatedInline = rotateL2P_inline(getTransform_o2w(), offsets[i]);
        const Vector end(F(r(D(rotatedInline.x) + D(e.x))), F(r(D(rotatedInline.y) + D(e.y))), F(r(D(rotatedInline.z) + D(e.z))));   // [ebp-0x48 ..]
        Vector hit(0.0f, 0.0f, 0.0f);
        if (!env.collideSegment(getParentCell(), start, end, hit))
            continue;
        const double toHit = std::sqrt(sumOfSquares(r(D(start.x) - D(hit.x)), r(D(start.y) - D(hit.y)), r(D(start.z) - D(hit.z)), r));
        const double toEnd = std::sqrt(sumOfSquares(r(D(start.x) - D(end.x)), r(D(start.y) - D(end.y)), r(D(start.z) - D(end.z)), r));
        // fsqrt (to end) / fsqrt (to hit) / fdivrp: the ratio is the hit length over the ray length
        double ratio = r(r(toHit) / r(toEnd));
        if (lessOrdered(ratio, 0.0))
            ratio = 0.0;
        else if (!notGreater(ratio, 1.0))
            ratio = 1.0;
        if (lessOrdered(ratio, D(best)))
        {
            best = F(ratio);
            anyHit = true;
        }
    }
    if (ship || !anyHit)
        return;
    const double qz = r(r(r(D(e.z) - D(s.z)) * D(best)) + D(s.z));
    const double qy = r(r(r(D(e.y) - D(s.y)) * D(best)) + D(s.y));
    const double qx = r(r(r(D(e.x) - D(s.x)) * D(best)) + D(s.x));
    const float dx = F(r(qx - D(s.x)));
    const double dy = r(qy - D(s.y));
    const double dz = r(qz - D(s.z));
    m_distance = F(r(std::sqrt(r(r(r(dz * dz) + r(dy * dy)) + r(D(dx) * D(dx))))));
}

// the camera moves back along its own z axis by the current distance (the matrix rows are those of the o2p transform)
void FreeChaseCamera::moveBack()
{
    const float distance = m_distance;
    X87::Rounder r;
    const Vector v(F(r(D(Vector::negativeUnitZ.x) * D(distance))), F(r(D(Vector::negativeUnitZ.y) * D(distance))), F(r(D(Vector::negativeUnitZ.z) * D(distance))));
    move_p(rotateL2P_4361f0(getTransform_o2p(), v));
}
