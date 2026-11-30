// SpaceDeath.cpp -- see SpaceDeath.h for the layout.
#include "SpaceDeath.h"

#include "Camera.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObjectExternals.h"
#include "ClientWorld.h"
#include "CollisionCallbacks.h"
#include "Controller.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Game.h"
#include "GameCamera.h"
#include "GameMusicManager.h"
#include "Graphics.h"
#include "Iff.h"
#include "IffSource.h"
#include "IoWinManager.h"
#include "Message.h"
#include "PlayerShipController.h"
#include "Random.h"
#include "ShadowVolume.h"
#include "ShipObject.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cmath>
#include <string>
#include <vector>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const char *const cs_dataFileName = "scene/spacedeath.iff";
    const char *const cs_explosionEffectName = "clienteffect/combat_player_ship_hit_death.cef";
    const char *const cs_deathMusic = "sound/music_space_player_death.snd";
    const char *const cs_connectionClosed = "ConnectionServerConnectionClosed";              // the string the pointer names
    const double cs_oneOverRandMax = 1.0 / 2147483648.0;
    const float cs_explosionSpacingDecay = 0.9f;
    const int cs_cameraCurvePoints = 24;                                                       // 0x18

    SpaceDeath::Data s_data;
    const ClientEffectTemplate *s_explosionEffect = 0;
    bool s_hideShipAfterExplosion = true;
    bool s_installed = false;

    // the curve shapes of the table: the growth of the radius after the first third of the points, the y factor, and how x / y / z are made
    enum CurveShape
    {
        CS_scaledCosine,          // x = cos * scale * R, y = x * f, z = sin * scale * R
        CS_negatedCosine,         // x = -(cos * scale * R), y = x * f, z = sin * scale * R
        CS_quarterCosine,         // x = scale * cos * R * q, y = cos * R * 0.5, z = sin * scale * R (z without the scale for the last curve)
        CS_quarterCosineFlatZ
    };
    struct CurveParameters
    {
        CurveShape shape;
        float growth;             // multiplies the scale once per point after the first third
        float factor;             // the y factor (shapes 0 / 1) or the x factor (shapes 2 / 3)
    };
    const CurveParameters cs_curves[SpaceDeath::CameraCurveCount] =
    {
        { CS_scaledCosine, 1.1f, 0.75f },
        { CS_scaledCosine, 1.05f, 0.5f },
        { CS_negatedCosine, 1.08f, -0.75f },
        { CS_negatedCosine, 1.07f, -0.5f },
        { CS_quarterCosine, 1.09f, 0.25f },
        { CS_quarterCosineFlatZ, 1.07f, -0.25f }
    };

    // One point of a curve, instruction for instruction (fcos / fsin are not rounded to the precision control, the multiplies are; the results are stored
    // as floats).  On x86 the original's FPU sequence is executed; elsewhere it is evaluated in double precision.
    Vector curvePoint(const CurveParameters &curve, float t, float scale, float radius)
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        const float factor = curve.factor;
        const float half = 0.5f;
#if defined(_M_IX86)
        switch (curve.shape)
        {
        case CS_scaledCosine:
            __asm
            {
                fld   t
                fcos
                fmul  scale
                fmul  radius
                fst   x
                fmul  factor
                fstp  y
                fld   t
                fsin
                fmul  scale
                fmul  radius
                fstp  z
            }
            break;
        case CS_negatedCosine:
            __asm
            {
                fld   t
                fcos
                fmul  scale
                fmul  radius
                fchs
                fst   x
                fmul  factor
                fstp  y
                fld   t
                fsin
                fmul  scale
                fmul  radius
                fstp  z
            }
            break;
        case CS_quarterCosine:
            __asm
            {
                fld   t
                fcos
                fld   scale
                fmul  st(0), st(1)
                fmul  radius
                fmul  factor
                fstp  x
                fmul  radius
                fmul  half
                fstp  y
                fld   t
                fsin
                fmul  scale
                fmul  radius
                fstp  z
            }
            break;
        case CS_quarterCosineFlatZ:
            __asm
            {
                fld   t
                fcos
                fld   scale
                fmul  st(0), st(1)
                fmul  radius
                fmul  factor
                fstp  x
                fmul  radius
                fmul  half
                fstp  y
                fld   t
                fsin
                fmul  radius
                fstp  z
            }
            break;
        }
#else
        const double c = std::cos(D(t));
        const double s = std::sin(D(t));
        switch (curve.shape)
        {
        case CS_scaledCosine:
        case CS_negatedCosine:
            {
                double v = c * scale * radius;
                if (curve.shape == CS_negatedCosine)
                    v = -v;
                x = F(v);
                y = F(v * factor);
                z = F(s * scale * radius);
            }
            break;
        case CS_quarterCosine:
        case CS_quarterCosineFlatZ:
            x = F(D(scale) * c * radius * factor);
            y = F(c * radius * half);
            z = F(curve.shape == CS_quarterCosine ? s * scale * radius : s * radius);
            break;
        }
#endif
        return Vector(x, y, z);
    }

    // fld 1; fcomp v; test ah, 5; jnp: the smaller of 1 and v (v when unordered); then fld 0; fcomp v: the larger of 0 and v (0 when unordered)
    float clampUnit(float value)
    {
        const float one = 1.0f;
        const float zero = 0.0f;
        float v = (one < value) ? one : value;
        v = (zero < v) ? v : zero;
        return v;
    }

    // the explosion position on the hull: x in [-r/2, r/2], y in [0, r/2], z in [r/2, r] around the ship's position (three draws of the global generator)
    Vector explosionOffset(float radius)
    {
        const X87::Rounder r;
        const double halfRegister = D(radius) * 0.5;      // exact
        const float high = F(halfRegister);
        const float low = F(-halfRegister);
        const int drawX = Random::random();
        const float x = F(r(r(r.mul(static_cast<double>(drawX), r(D(high) - low)) * cs_oneOverRandMax) + low));
        const int drawY = Random::random();
        const float y = F(r(r.mul(static_cast<double>(drawY), D(high)) * cs_oneOverRandMax));
        const int drawZ = Random::random();
        const float z = F(r(r(r.mul(static_cast<double>(drawZ), r(D(radius) - high)) * cs_oneOverRandMax) + high));
        return Vector(x, y, z);
    }

    // the Game::Messages::SceneChanged listeners of the original (the OwnedTransceivers in the static Callback): the typed scene changed transceiver
    // is not available here (Game::announceSceneChanged emits the MessageBase "Game::SCENE_CHANGED" right before it), so the windows are kept in a list that
    // the scene changed receiver below closes
    std::vector<SpaceDeath *> &openDeaths()
    {
        static std::vector<SpaceDeath *> s_deaths;
        return s_deaths;
    }
}

// ======================================================================================================================================

void SpaceDeath::resetData()
{
    s_data.stageTime[0] = 0.0f;
    s_data.stageTime[1] = 0.0f;
    s_data.stageTime[2] = 6.0f;
    s_data.stageTime[3] = 1000.0f;
    s_data.minimumExplosions = 4;
    s_data.maximumExplosions = 8;
}

const SpaceDeath::Data &SpaceDeath::getData()
{
    static bool s_dataInitialised = false;
    if (!s_dataInitialised)
    {
        resetData();
        s_dataInitialised = true;
    }
    return s_data;
}

const ClientEffectTemplate *SpaceDeath::getExplosionEffect() { return s_explosionEffect; }
bool SpaceDeath::getHideShipAfterExplosion() { return s_hideShipAfterExplosion; }
void SpaceDeath::setHideShipAfterExplosion(bool hide) { s_hideShipAfterExplosion = hide; }
bool SpaceDeath::isInstalled() { return s_installed; }

// enterForm 0000, enterChunk DATA, six 4 byte values; the stage 2 time is at least 1; the explosion count range is ordered
void SpaceDeath::load_0000(Iff &iff)
{
    static_cast<void>(getData());
    iff.enterForm(TAG_STR("0000"));
    iff.enterChunk(TAG_STR("DATA"));
    s_data.stageTime[0] = iff.read_float();
    s_data.stageTime[1] = iff.read_float();
    s_data.stageTime[2] = iff.read_float();
    if (s_data.stageTime[2] < 1.0f)
        s_data.stageTime[2] = 1.0f;
    s_data.stageTime[3] = iff.read_float();
    s_data.minimumExplosions = iff.read_int32();
    const int maximum = iff.read_int32();
    s_data.maximumExplosions = maximum;
    if (maximum < s_data.minimumExplosions)
    {
        s_data.maximumExplosions = s_data.minimumExplosions;
        s_data.minimumExplosions = maximum;
    }
    iff.exitChunk();
    iff.exitForm();
}

void SpaceDeath::install()
{
    static_cast<void>(getData());
    {
        Iff iff;
        if (IffSource::open(cs_dataFileName, iff, true))
        {
            if (iff.enterForm(TAG_STR("SDTH")))
            {
                const Tag version = iff.getCurrentName();
                if (version == TAG_STR("0000"))
                    load_0000(iff);
                else
                    UtilityDiag::warning("SpaceDeath::install: %s has an unknown version", cs_dataFileName);   // the location text of the release build
                iff.exitForm();
            }
        }
    }
    s_explosionEffect = ClientEffectTemplateList::fetch(CrcLowerString(cs_explosionEffectName));
    DebugFlags::registerFlag(s_hideShipAfterExplosion, "ClientGame/SpaceDeath", "hideShipAfterExplosion");
    if (!s_installed)
        ExitChain::add(&SpaceDeath::remove, "SpaceDeathNamespace::remove");
    s_installed = true;
}

void SpaceDeath::remove()
{
    if (s_explosionEffect)
    {
        s_explosionEffect->release();
        s_explosionEffect = 0;
    }
    DebugFlags::unregisterFlag(s_hideShipAfterExplosion);
    s_installed = false;
}

// n + 1 points; after the first n / 3 points the scale grows once per point; t advances by 1 / n, clamped to [0, 1]
void SpaceDeath::buildCameraCurve(int which, WaveForm3D &curve, int numberOfPoints, float radius)
{
    CurvePoints points;
    computeCameraCurvePoints(which, numberOfPoints, radius, points);
    for (CurvePoints::const_iterator it = points.begin(); it != points.end(); ++it)
        curve.insert(it->first, it->second);
}

void SpaceDeath::computeCameraCurvePoints(int which, int numberOfPoints, float radius, CurvePoints &points)
{
    points.clear();
    if (which < 0 || which >= CameraCurveCount)
        return;
    const CurveParameters &parameters = cs_curves[which];
    const X87::Rounder r;
    const float step = F(r(1.0 / static_cast<double>(numberOfPoints)));        // fild; fdivr 1.0; fstp
    const int third = numberOfPoints / 3;                                        // imul 0x55555556: the signed quotient
    float t = 0.0f;
    float scale = 1.0f;
    for (int i = 0; i <= numberOfPoints; ++i)
    {
        if (i > third)
            scale = F(r(D(scale) * parameters.growth));
        points.push_back(std::make_pair(t, curvePoint(parameters, t, scale, radius)));
        t = clampUnit(F(r(D(t) + step)));
    }
}

// Random::random % 6 picks the curve
void SpaceDeath::buildRandomCameraCurve(WaveForm3D &curve, int numberOfPoints, float radius)
{
    const int which = Random::random() % CameraCurveCount;
    buildCameraCurve(which, curve, numberOfPoints, radius);
}

// between the minimum and the maximum explosions, spaced over the stage 2 time with every gap 0.9 times the one before
void SpaceDeath::scheduleExplosions(std::deque<float> &explosionTimes)
{
    scheduleExplosions(Random::random(), explosionTimes);   // on the global generator
}

void SpaceDeath::setDataForTest(const Data &data)
{
    static_cast<void>(getData());
    s_data = data;
}

void SpaceDeath::scheduleExplosions(int randomDraw, std::deque<float> &explosionTimes)
{
    const Data &data = getData();
    const int count = randomDraw % (data.maximumExplosions - data.minimumExplosions + 1) + data.minimumExplosions;   // cdq; idiv: the signed remainder
    const X87::Rounder r;
    const float spacing = F(r(D(data.stageTime[2]) / static_cast<double>(count)));   // fild count; fdivr [stage 2 time]
    float time = 0.0f;
    float factor = 1.0f;
    for (int i = count; i > 0; --i)
    {
        time = F(r(r(D(factor) * spacing) + time));
        explosionTimes.push_back(time);
        factor = F(r(D(factor) * cs_explosionSpacingDecay));
    }
}

// ---- the camera targets ------------------------------------------------------------------------------------------------------------

SpaceDeath::CameraTargets::CameraTargets(Object *object)
    : m_from(object), m_to(object), m_queue(), m_fromPosition(0.0f, 0.0f, 0.0f), m_toPosition(0.0f, 0.0f, 0.0f), m_position(0.0f, 0.0f, 0.0f),
      m_elapsed(0.0f), m_duration(0.0f), m_ratio(0.0f)
{
}

SpaceDeath::CameraTargets::~CameraTargets()
{
    while (!m_queue.empty())
    {
        delete m_queue.front();
        m_queue.pop_front();
    }
}

void SpaceDeath::CameraTargets::push(Object *object, float duration)
{
    m_queue.push_back(new Entry(object, duration));
}

void SpaceDeath::CameraTargets::update(float elapsedTime)
{
    const X87::Rounder r;
    const double elapsed = r(D(elapsedTime) + m_elapsed);
    m_elapsed = F(elapsed);
    const double ratio = r(elapsed / m_duration);
    m_ratio = F(ratio);
    if (!(ratio > 1.0))                                     // test ah, 0x41; jne: at most 1 (or unordered) keeps the current pair
        return;
    if (m_queue.empty())
    {
        m_ratio = 1.0f;
        return;
    }
    Entry *const entry = m_queue.front();
    m_queue.pop_front();
    m_from = m_to.getPointer();
    m_to = entry->m_object.getPointer();
    m_duration = entry->m_duration;
    m_elapsed = 0.0f;
    m_ratio = 0.0f;
    delete entry;
}

// the positions in the cell space of each object (getTransform_o2c); between two different objects the point moves with the ratio
void SpaceDeath::CameraTargets::getPosition(Vector &position)
{
    if (const Object *const from = m_from.getPointer())
        m_fromPosition = from->getTransform_o2c().getPosition_p();
    if (const Object *const to = m_to.getPointer())
    {
        m_toPosition = to->getTransform_o2c().getPosition_p();
        m_position = m_toPosition;
    }
    if (m_from.getPointer() != m_to.getPointer())
    {
        const X87::Rounder r;
        const double ratio = D(m_ratio);
        m_position = Vector(F(r(r(r(D(m_toPosition.x) - m_fromPosition.x) * ratio) + m_fromPosition.x)),
                            F(r(r(r(D(m_toPosition.y) - m_fromPosition.y) * ratio) + m_fromPosition.y)),
                            F(r(r(r(D(m_toPosition.z) - m_fromPosition.z) * ratio) + m_fromPosition.z)));
    }
    position = m_position;
}

// ---- SpaceDeath ------------------------------------------------------------------------------------------------------------------------

SpaceDeath::SpaceDeath(const Camera *sceneCamera, ShipObject *ship, float severity, bool flag)
    : IoWin("SpaceDeath"),
      MessageDispatch::Receiver(),
      m_camera(new GameCamera()),                           // operator new 0x248
      m_ship(ship),
      m_severity(severity),
      m_flag(flag),
      m_cameraCurve(),
      m_cameraOffset(),                                     // the identity
      m_timer(0.0f),
      m_stage(2),
      m_explosionTimes(),
      m_cameraTargets(new CameraTargets(ship))              // operator new 0x68
{
    static_cast<void>(getData());
    openDeaths().push_back(this);                           // the SceneChanged callback (OwnedTransceiver 0x48 bytes, callback, listenForAny)
    connectToMessage(cs_connectionClosed);
    connectToMessage(Game::getSceneChangedMessageName());   // see openDeaths(): the typed transceiver's stand-in

    if (m_ship)
    {
        if (PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(m_ship->getController()))
            controller->lockInputState(true, false);
    }
    CollisionCallbacks::setIgnoreCollision(true);
    GameMusicManager::setMusicTrackOverride(cs_deathMusic);

    {
        const X87::Rounder r;
        const float radius = m_ship ? m_ship->getAppearanceSphereRadius() : 0.0f;
        buildRandomCameraCurve(m_cameraCurve, cs_cameraCurvePoints, F(r(D(radius) + radius)));   // fadd st(0), st(0)
    }
    scheduleExplosions(m_explosionTimes);

    if (sceneCamera)
    {
        m_camera->setTransform_o2w(sceneCamera->getTransform_o2w());
        m_camera->setActive(true);                                     // vtable +0x30
        m_camera->setNearPlane(sceneCamera->getNearPlane());          // +0xf8
        m_camera->setFarPlane(sceneCamera->getFarPlane());            // +0xfc
        m_camera->setHorizontalFieldOfView(sceneCamera->getHorizontalFieldOfView());   // +0x100
    }
    else
    {
        ClientObjectExternals::unimplemented("SpaceDeath: the scene has no camera (the original reads the camera unconditionally); the death camera starts at the identity");
        m_camera->setActive(true);
    }
    m_camera->setFlag208(false);
    ClientWorld::addCamera(m_camera);
    open();
}

SpaceDeath::~SpaceDeath()
{
    std::vector<SpaceDeath *> &deaths = openDeaths();
    for (std::vector<SpaceDeath *>::iterator it = deaths.begin(); it != deaths.end(); ++it)
        if (*it == this)
        {
            deaths.erase(it);                               // the callback's transceiver of this window
            break;
        }

    if (m_ship)
    {
        if (PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(m_ship->getController()))
            controller->lockInputState(false, false);
    }
    CollisionCallbacks::setIgnoreCollision(false);
    ClientWorld::removeCamera(m_camera);
    delete m_camera;
    m_camera = 0;
    delete m_cameraTargets;                                 // operator delete
    m_cameraTargets = 0;
    IoWinManager::queueInputReset();
    IoWinManager::discardUserInputUntilNextProcessEvents();
}

// IoWinManager::close -- the window is deleted by the close (processEvent answers WindowClose with IOR_PassKillMe)
void SpaceDeath::onSceneChanged()
{
    IoWinManager::close(this);
}

void SpaceDeath::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType(cs_connectionClosed))
        IoWinManager::close(this);
    else if (message.isType(Game::getSceneChangedMessageName()))
        onSceneChanged();
}

// the next stage once the timer passed the stage's time (an unordered comparison keeps the stage)
void SpaceDeath::nextStageAfter(float stageTime)
{
    if (m_timer > stageTime)
    {
        m_timer = 0.0f;
        ++m_stage;
    }
}

IoResult SpaceDeath::processEvent(IoEvent *event)
{
    switch (event->type)
    {
    case IOET_WindowClose:
    case IOET_WindowKill:
        return IOR_PassKillMe;                              // 5

    case IOET_Update:
        {
            const X87::Rounder r;
            const float elapsedTime = event->arg3;
            m_timer = F(r(D(elapsedTime) + m_timer));
            const Data &data = getData();
            switch (m_stage)
            {
            case 0:                                         // nothing
                nextStageAfter(data.stageTime[0]);
                return IOR_Pass;
            case 1:                                         // nothing
                nextStageAfter(data.stageTime[1]);
                return IOR_Pass;
            case 2:
                updateExplosions(elapsedTime);
                nextStageAfter(data.stageTime[2]);
                return IOR_Pass;
            case 3:
                m_cameraTargets->update(elapsedTime);
                nextStageAfter(data.stageTime[3]);
                return IOR_Pass;
            default:
                return IOR_BlockKillMe;                     // 6
            }
        }

    case IOET_Character: case IOET_KeyDown: case IOET_KeyUp: case IOET_JoystickMove: case IOET_JoystickButtonDown: case IOET_JoystickButtonUp:
    case IOET_JoystickPovHat: case IOET_JoystickSlider: case IOET_MouseMove: case IOET_MouseButtonDown: case IOET_MouseButtonUp:
        return IOR_Block;                                   // 2: the input of the dying player goes nowhere

    default:
        return IOR_Pass;                                    // 1 (WindowOpen, Prepare, InputReset, the cursor and IME events)
    }
}

void SpaceDeath::updateExplosions(float elapsedTime)
{
    const X87::Rounder r;
    // fld front; getTimer; fcomp st(1); test ah, 0x41; jne: an explosion is due once the timer passed its time
    if (!m_explosionTimes.empty() && m_timer > m_explosionTimes.front())
    {
        m_explosionTimes.pop_front();
        if (m_ship)
        {
            const CellProperty *const cell = m_ship->getParentCell();
            const Vector offset = explosionOffset(m_ship->getAppearanceSphereRadius());
            const Vector position = m_ship->getPosition_p();                           // +0x5c / +0x6c / +0x7c
            const Vector at(F(r(D(position.x) + offset.x)), F(r(D(position.y) + offset.y)), F(r(D(position.z) + offset.z)));
            if (s_explosionEffect)
            {
                ClientEffect *const effect = s_explosionEffect->createClientEffect(cell, at, Vector::unitY);
                if (effect)
                {
                    effect->execute();
                    delete effect;
                }
            }
            if (m_explosionTimes.empty())
            {
                // the last explosion: the camera stops drawing the ship, which breaks apart
                if (s_hideShipAfterExplosion)
                    m_camera->setObjectToHide(m_ship);
                ShipObject::DestructionDebrisList debris;
                m_ship->handleFinalShipDestruction(m_severity, &debris);
            }
        }
    }

    m_cameraTargets->update(elapsedTime);

    // the camera rides the curve over the stage 2 time: t = clamp(timer / time, 0, 1); the offset is a translation
    const float t = clampUnit(F(r(D(m_timer) / getData().stageTime[2])));
    Vector point(0.0f, 0.0f, 0.0f);
    m_cameraCurve.getValue(t, point, false);
    m_cameraOffset = Transform::identity;
    m_cameraOffset.setPosition_p(point);
}

// stages 2 and 3; jumps here: the camera at the ship's cell transform times the curve offset, looking at the camera target
void SpaceDeath::updateCamera() const
{
    if (!m_ship || !m_camera)
        return;
    CellProperty *const cell = m_ship->getParentCell();
    const Transform shipTransform_c = m_ship->getTransform_o2c();
    Vector target(0.0f, 0.0f, 0.0f);
    m_cameraTargets->getPosition(target);
    Transform cameraTransform;                                                  // the identity, written out
    cameraTransform.multiply(shipTransform_c, m_cameraOffset);
    m_camera->setParentCell(cell);                                             // vtable +0x34
    CellProperty::setPortalTransitionsEnabled(false);
    m_camera->setTransform_o2p(cameraTransform);                               // the inline copy + positionAndRotationChanged (vtable +0x58)
    m_camera->lookAt_w(target);
    CellProperty::setPortalTransitionsEnabled(true);
}

void SpaceDeath::draw() const
{
    switch (m_stage)
    {
    case 0:                                                 // nothing
    case 1:                                                 // nothing
        break;
    case 2:
    case 3:
        updateCamera();
        break;
    default:
        break;
    }
    // PackedRgb::solidBlack as (r << 16 | g << 8 | b)
    Graphics::clearViewport(true, 0u, true, 1.0f, true, 0);
    ClientWorld::addRenderHookFunctions(m_camera);
    m_camera->renderScene();
    ClientWorld::removeRenderHookFunctions();
    if (ShadowVolume::isInstalled())
        ShadowVolume::renderShadowAlpha(m_camera);                             // the original calls it unconditionally; it needs SetupClientObject
}
