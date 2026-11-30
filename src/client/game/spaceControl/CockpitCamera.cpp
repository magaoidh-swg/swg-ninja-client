// CockpitCamera.cpp -- see CockpitCamera.h.
#include "CockpitCamera.h"

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "AlterResult.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CameraExternals.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientShipTargeting.h"
#include "ClientWorld.h"
#include "CockpitCameraDampener.h"
#include "CrcStrings.h"
#include "ContainedByProperty.h"
#include "CreatureObject.h"
#include "DebugFlags.h"
#include "Iff.h"
#include "LocalMachineOptionManager.h"
#include "MessageQueue.h"
#include "ShipObjectExternals.h"
#include "SharedShipObjectTemplate.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }
    float F(double v) { return static_cast<float>(v); }

    const float PI = 3.14159274101257f;
    float s_piTimes2 = 0.0f;
    float s_piOver2 = 0.0f;
    float s_firstPersonMaximumYaw = 0.0f;
    float s_firstPersonMaximumPitch = 0.0f;
    bool s_constantsInitialised = false;

    void initialiseConstants()   // the static initialisers
    {
        if (s_constantsInitialised)
            return;
        s_constantsInitialised = true;
        s_piTimes2 = F(r(static_cast<double>(PI) + PI));
        s_piOver2 = F(r(static_cast<double>(PI) * 0.5f));
        s_firstPersonMaximumYaw = PI;
        s_firstPersonMaximumPitch = F(r(static_cast<double>(s_piOver2) - r(static_cast<double>(PI) * 0.015625f)));
    }

    bool s_showCockpit = true;
    bool s_debugFlagCockpitZoom = false;
    Vector s_3rdPersonCameraOffset(0.0f, 0.0f, 0.0f);
    Vector s_1stPersonCameraOffset(0.0f, 0.0f, 0.0f);
    Vector s_hyperspaceCameraOffset(0.0f, 0.0f, 0.0f);
    const float s_cameraRecenterTime = 0.3f;         // 0x3e99999a
    const float s_povHatPanSpeedFactorStart = 0.5f;  // 0x3f000000
    const float s_povHatPanSpeedFactorEnd = 6.0f;    // [0x40c00000]

    float clampSymmetric(float low, float v, float high)
    {
        if (low <= v)
            return v > high ? high : v;
        return low;
    }

    // fsin / fcos / fpatan of the x87 (the transcendental instructions are not affected by the precision control)
    double x87Sin(double a)
    {
#if defined(_M_IX86)
        double result = 0.0;
        __asm { fld qword ptr [a]
                fsin
                fstp qword ptr [result] }
        return result;
#else
        return std::sin(a);
#endif
    }

    double x87Cos(double a)
    {
#if defined(_M_IX86)
        double result = 0.0;
        __asm { fld qword ptr [a]
                fcos
                fstp qword ptr [result] }
        return result;
#else
        return std::cos(a);
#endif
    }

    double x87Atan2(double y, double x)
    {
#if defined(_M_IX86)
        double result = 0.0;
        __asm { fld qword ptr [y]
                fld qword ptr [x]
                fpatan
                fstp qword ptr [result] }
        return result;
#else
        return std::atan2(y, x);
#endif
    }
}

void CockpitCamera::install()
{
    initialiseConstants();
    CurrentUserOptionManager::registerOption(s_showCockpit, "ClientGame/CockpitCamera", "showCockpit");
    DebugFlags::registerFlag(s_debugFlagCockpitZoom, "ClientGame/CockpitCamera", "debugFlagCockpitZoom");
}

void CockpitCamera::setShowCockpit(bool showCockpit) { s_showCockpit = showCockpit; }
bool CockpitCamera::getShowCockpit() { return s_showCockpit; }

const Vector &CockpitCamera::get1stPersonCameraOffset() { return s_1stPersonCameraOffset; }
const Vector &CockpitCamera::get3rdPersonCameraOffset() { return s_3rdPersonCameraOffset; }
const Vector &CockpitCamera::getHyperspaceCameraOffsetVector() { return s_hyperspaceCameraOffset; }

// the signed angle to go from `angle` to `angleTarget` the short way round (both in [-pi, pi])
double CockpitCamera::calculateMinimumDeltaAngle(float angle, float angleTarget)
{
    initialiseConstants();
    if (-s_piOver2 <= angle)
    {
        if (s_piOver2 < angle && angleTarget < -s_piOver2)
            return r(r(static_cast<double>(angleTarget) - angle) + s_piTimes2);
    }
    else if (s_piOver2 < angleTarget)
        return -r(r(static_cast<double>(s_piTimes2) - angleTarget) + angle);
    return r(static_cast<double>(angleTarget) - angle);
}

double CockpitCamera::clampAngleToRangePiNegPi(float angle)
{
    initialiseConstants();
    if (angle < -3.1415927f)
        return r(static_cast<double>(s_piTimes2) + angle);
    if (3.1415927f < angle)
        return -r(static_cast<double>(s_piTimes2) - angle);
    return angle;
}

CockpitCamera::CockpitCamera()
    : GameCamera(),
      m_queue(0),
      m_target(),
      m_shipTarget(),
      m_yaw(0.0f),
      m_pitch(0.0f),
      m_locked(false),
      m_dustObject(0),
      m_frameAppearanceTemplate(0),
      m_frameObject(),
      m_cameraOffset_p(),
      m_hyperspaceOffset_p(),
      m_zoomSettingList(new ZoomSettingList),
      m_zoomSetting(0),
      m_zoom(0.0f),
      m_currentZoom(0.0f),
      m_firstPersonDistance(0.0f),
      m_cameraDampener(new CockpitCameraDampener),
      m_recenterTimerExpire(s_cameraRecenterTime),
      m_recenterTimerTime(0.0f),
      m_useTimerForCameraRecenter(false),
      m_yawTarget(0.0f),
      m_pitchTarget(0.0f),
      m_povHatActive(false),
      m_povHatPanLastSpeedFactor(0.0f),
      m_cameraLockTarget(false),
      m_rearView(false),
      m_wasShowCockpitBeforeRearView(false),
      m_isInHyperspace(false)
{
    initialiseConstants();
    m_zoomSettingList->push_back(0.0f);
}

CockpitCamera::~CockpitCamera()
{
    m_queue = 0;
    delete m_zoomSettingList;
    m_dustObject = 0;
    if (m_frameAppearanceTemplate)
    {
        AppearanceTemplateList::release(m_frameAppearanceTemplate);
        m_frameAppearanceTemplate = 0;
    }
    delete m_cameraDampener;
}

void CockpitCamera::setActive(bool active)
{
    // the camera toggles the cockpit frame mesh when it is activated while it already is the active one
    if (isActive() && active)
        s_showCockpit = !s_showCockpit;
    GameCamera::setActive(active);
    ClientShipTargeting::activateVariableReticle(active);

    if (m_target.getPointer() && isActive())
    {
        ClientObject *const clientObject = const_cast<Object *>(m_target.getPointer())->asClientObject();
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;
        if (creature)
        {
            ShipObject *const ship = ShipObject::getContainingShip(*creature);
            if (ship != m_shipTarget.getPointer())
                m_frameObject = static_cast<Object *>(0);   // another ship: the old frame is forgotten
            if (ship)
            {
                m_shipTarget = ship;
                if (const SharedShipObjectTemplate *const sharedShipObjectTemplate = dynamic_cast<const SharedShipObjectTemplate *>(ship->getObjectTemplate()))
                {
                    const char *const cockpitFileName = sharedShipObjectTemplate->getCockpitFilename().c_str();
                    if (cockpitFileName && *cockpitFileName)
                        load(cockpitFileName);
                    if (!m_frameObject.getPointer())
                    {
                        Object *frame = 0;
                        if (createFrame(frame, &m_cameraOffset_p))
                        {
                            m_frameObject = frame;
                            ShipObjectExternals::hooks().addRenderWorldNotifications(*frame);
                            ship->addChildObject_o(frame);
                        }
                        else
                        {
                            // no cockpit frame: a POB ship
                            m_hyperspaceOffset_p.setPosition_p(s_hyperspaceCameraOffset);
                        }
                    }
                }
            }
        }
    }
}

void CockpitCamera::setTarget(Object *object)
{
    m_target = object;
}

bool CockpitCamera::isFirstPerson() const
{
    return m_locked || SpaceControlExternals::getPilotMouseModeAutomatic() == SpaceControlExternals::PMM_cockpitCamera;
}

float CockpitCamera::getMaximumZoomOutSetting() const
{
    return m_zoomSettingList->back();
}

void CockpitCamera::setYawAndYawTarget(float yaw, float yawTarget)
{
    m_yaw = yaw;
    m_yawTarget = yawTarget;
}

void CockpitCamera::setPitchAndPitchTarget(float pitch, float pitchTarget)
{
    m_pitch = pitch;
    m_pitchTarget = pitchTarget;
}

void CockpitCamera::setCameraLockTarget(bool b)
{
    if (m_cameraLockTarget && !b)
    {
        setYawAndYawTarget(m_yaw, 0.0f);
        setPitchAndPitchTarget(m_pitch, 0.0f);
    }
    m_cameraLockTarget = b;
}

// the cockpit definition file
void CockpitCamera::load(const char *fileName)
{
    std::vector<uint8_t> bytes;
    if (!CameraExternals::hooks().loadFile(fileName, bytes))
        return;
    Iff iff(bytes);
    if (iff.enterForm(TAG(C, P, I, T)))
    {
        if (iff.getCurrentName() == TAG(0, 0, 0, 0))
            load_0000(iff);
        iff.exitForm();
    }
}

void CockpitCamera::load_0000(Iff &iff)
{
    iff.enterForm(TAG(0, 0, 0, 0));

    iff.enterChunk(TAG(F, R, A, M));
    {
        const std::string appearanceTemplateName = iff.read_string();
        if (!appearanceTemplateName.empty())
            m_frameAppearanceTemplate = AppearanceTemplateList::fetch(appearanceTemplateName.c_str());   // the previous reference is not released: as the original
    }
    iff.exitChunk();

    const float zoomMultiplier = SpaceControlExternals::hooks().configGetFloat("ClientGame/CockpitCamera", "zoomMultiplier", 1.0f);
    iff.enterChunk(TAG(Z, O, O, M));
    m_zoomSettingList->clear();
    m_zoomSettingList->push_back(0.0f);
    while (iff.getChunkLengthLeft() >= sizeof(float))
    {
        const float multiplier = zoomMultiplier < 1.0f ? 1.0f : zoomMultiplier;
        const float zoom = iff.read_float();
        m_zoomSettingList->push_back(F(r(static_cast<double>(multiplier) * zoom)));
    }
    iff.exitChunk();

    iff.enterChunk(TAG(F, R, S, T));
    m_firstPersonDistance = iff.read_float();
    iff.exitChunk();

    // a zoom closer than the first person distance is dropped (the first entry, 0, stays)
    for (ZoomSettingList::iterator it = m_zoomSettingList->begin(); it != m_zoomSettingList->end();)
    {
        if (m_firstPersonDistance <= *it || it == m_zoomSettingList->begin())
            ++it;
        else
            it = m_zoomSettingList->erase(it);
    }

    iff.enterChunk(TAG(3, O, F, F));
    s_3rdPersonCameraOffset.x = iff.read_float();
    s_3rdPersonCameraOffset.y = iff.read_float();
    s_3rdPersonCameraOffset.z = iff.read_float();
    iff.exitChunk();

    iff.enterChunk(TAG(1, O, F, F));
    s_1stPersonCameraOffset.x = iff.read_float();
    s_1stPersonCameraOffset.y = iff.read_float();
    s_1stPersonCameraOffset.z = iff.read_float();
    iff.exitChunk();

    if (iff.enterForm(TAG(I, S, P, B)))
    {
        iff.enterChunk(TAG(H, Y, P, R));
        s_hyperspaceCameraOffset.x = iff.read_float();
        s_hyperspaceCameraOffset.y = iff.read_float();
        s_hyperspaceCameraOffset.z = iff.read_float();
        iff.exitChunk();
        iff.exitForm();
    }
    iff.exitForm();
}

// the cockpit frame mesh object (the camera offset comes from the "camera" hardpoint of the frame appearance)
bool CockpitCamera::createFrame(Object *&object, Transform *cameraOffset_p) const
{
    if (m_frameAppearanceTemplate && m_shipTarget.getPointer())
    {
        Appearance *const frameAppearance = m_frameAppearanceTemplate->createAppearance();   // vtable +4
        if (cameraOffset_p)
            frameAppearance->findHardpoint(ConstCharCrcString("camera"), *cameraOffset_p);   // vtable +0x38
        object = new Object;
        object->setAppearance(frameAppearance);
        object->setDebugName("ShipCockpitFrame");   // the name the UI expects to exclude the frame from rendering
        return true;
    }
    return false;
}

void CockpitCamera::setDustEnabled(bool dustEnabled)
{
    if (!dustEnabled)
    {
        if (m_dustObject)
        {
            SpaceControlExternals::hooks().destroyDust(m_dustObject);   // vtable +0xc removeFromWorld, +0 delete
            m_dustObject = 0;
        }
    }
    else if (!m_dustObject)
    {
        if (Object *const target = const_cast<Object *>(m_shipTarget.getPointer()))
            m_dustObject = SpaceControlExternals::hooks().createDust(*this, *target);
    }
}

bool CockpitCamera::calculatePilotCameraLocation(bool tryForFirstPerson, CellProperty *&targetCellProperty_p, Transform &targetTransform_p, Transform &targetTransform_w)
{
    bool firstPerson = false;
    const Object *const shipTarget = m_shipTarget.getPointer();
    targetCellProperty_p = shipTarget->getParentCell();
    const Transform shipTransform_p = shipTarget->getTransform_o2c();
    targetTransform_p.multiply(shipTransform_p, m_cameraOffset_p);
    targetTransform_w = targetTransform_p;

    const ShipObject *const shipObject = dynamic_cast<const ShipObject *>(shipTarget);
    if (tryForFirstPerson && shipObject)
    {
        const Object *const target = m_target.getPointer();
        ClientObject *const clientObject = target ? const_cast<Object *>(target)->asClientObject() : 0;
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;
        if (creature)
        {
            // a creature inside a player ship (a POB) is the camera target itself
            if (const ContainedByProperty *const containedBy = creature->getContainedByProperty())
            {
                const Object *const container = containedBy->getContainedBy();
                if (container && container->asClientObject() && !container->asClientObject()->asShipObject())
                {
                    targetCellProperty_p = creature->getParentCell();
                    targetTransform_p = creature->getTransform_o2c();
                    const Vector offset = Vector::unitY * 1.2f;
                    const Vector rotated = targetTransform_p.rotate_l2p(offset);
                    targetTransform_p.move_p(rotated);
                    targetTransform_w.multiply(shipObject->getTransform_o2w(), targetTransform_p);
                }
            }
            firstPerson = true;
        }
    }

    const bool isPOB = shipObject && shipObject->getPortalProperty() != 0;
    if (firstPerson)
    {
        // the camera sits at the first person offset of the cockpit definition
        targetTransform_p.move_l(s_1stPersonCameraOffset);
        const Vector offset_w = targetTransform_w.rotate_l2p(targetTransform_p.rotate_p2l(s_1stPersonCameraOffset));
        targetTransform_w.move_l(offset_w);
        if (!isPOB)
            m_hyperspaceOffset_p = targetTransform_p;
    }
    else if (!isPOB)
    {
        m_hyperspaceOffset_p = targetTransform_p;
        m_hyperspaceOffset_p.move_l(s_1stPersonCameraOffset);
    }
    else
    {
        // the third person offset of a POB ship follows the zoom
        const Vector offset_p(0.0f, 0.0f, -m_currentZoom);
        const Vector offset_w = targetTransform_w.rotate_l2p(targetTransform_p.rotate_p2l(offset_p));
        targetTransform_w.move_l(offset_w);
    }
    return firstPerson;
}

float CockpitCamera::alter(float elapsedTime)
{
    using namespace SpaceControllerMessage;
    SpaceControlExternals::Hooks &hooks = SpaceControlExternals::hooks();
    SpaceControlExternals::Preferences &prefs = SpaceControlExternals::preferences();

    if (!isActive() || !m_shipTarget.getPointer())
    {
        setDustEnabled(false);
        return 0.0f;
    }
    setDustEnabled(!m_isInHyperspace);

    // ---- the free look eases onto its targets
    if (m_yaw != m_yawTarget)
    {
        const float delta = F(calculateMinimumDeltaAngle(m_yaw, m_yawTarget));
        const double factor = r(r(static_cast<double>(prefs.cockpitCameraSnapSpeed) * 5.0) * elapsedTime);
        const float step = factor >= 1.0 ? 1.0f : F(factor);
        float yaw = F(clampAngleToRangePiNegPi(F(r(r(static_cast<double>(delta) * step) + m_yaw))));
        if (F(r(static_cast<double>(m_yawTarget) - 0.01f)) <= yaw && yaw <= F(r(static_cast<double>(m_yawTarget) + 0.01f)))
            yaw = m_yawTarget;
        setYawAndYawTarget(yaw, m_yawTarget);
    }
    if (m_pitch != m_pitchTarget)
    {
        const float delta = F(calculateMinimumDeltaAngle(m_pitch, m_pitchTarget));
        const double factor = r(r(static_cast<double>(prefs.cockpitCameraSnapSpeed) * 5.0) * elapsedTime);
        const float step = factor >= 1.0 ? 1.0f : F(factor);
        float pitch = F(clampAngleToRangePiNegPi(F(r(r(static_cast<double>(delta) * step) + m_pitch))));
        if (F(r(static_cast<double>(m_pitchTarget) - 0.01f)) <= pitch && pitch <= F(r(static_cast<double>(m_pitchTarget) + 0.01f)))
            pitch = m_pitchTarget;
        setPitchAndPitchTarget(pitch, m_pitchTarget);
    }
    if (m_useTimerForCameraRecenter)
    {
        const float previous = m_recenterTimerTime;
        m_recenterTimerTime = F(r(static_cast<double>(elapsedTime) + previous));
        if (m_recenterTimerExpire <= m_recenterTimerTime)
        {
            m_recenterTimerTime = 0.0f;
            setYawAndYawTarget(m_yaw, 0.0f);
            setPitchAndPitchTarget(m_pitch, 0.0f);
            m_useTimerForCameraRecenter = false;
        }
    }

    // ---- the zoom multiplier follows the zoom setting
    CellProperty *targetCellProperty = 0;
    Transform targetTransform_p;
    Transform targetTransform_w;
    float zoomPercent = 0.0f;
    if (m_zoomSetting > 0 && m_zoomSettingList->size() > 1)
        zoomPercent = F(r(static_cast<double>(m_zoomSetting - 1) / static_cast<double>(m_zoomSettingList->size() - 1)));
    const float zoomMultiplier = F(r(r(r(static_cast<double>(prefs.cockpitCameraZoomMultiplier) - 1.0) * zoomPercent) + 1.0));
    const bool firstPerson = m_currentZoom < m_firstPersonDistance;

    calculatePilotCameraLocation(firstPerson, targetCellProperty, targetTransform_p, targetTransform_w);
    setParentCell(targetCellProperty);   // vtable +0x34
    CellProperty::setPortalTransitionsEnabled(false);
    if (!firstPerson)
    {
        // third person: the camera trails the ship on a spring
        m_cameraDampener->setDampen(true);
        targetTransform_p = m_cameraDampener->update(targetTransform_p, elapsedTime);
    }
    else
    {
        // first person: the dampener only follows the world transform
        m_cameraDampener->setDampen(false);
        m_cameraDampener->update(targetTransform_w, elapsedTime);
    }
    setTransform_o2p(targetTransform_p);
    CellProperty::setPortalTransitionsEnabled(true);

    // ---- the input of the frame
    const int pilotMouseMode = SpaceControlExternals::getPilotMouseModeAutomatic();
    const bool wasLocked = m_locked;
    m_locked = false;
    float yawMod = 0.0f;
    float pitchMod = 0.0f;
    float joystickYawMod = 0.0f;
    float joystickPitchMod = 0.0f;
    bool joystickInputReceived = false;
    bool cameraInputReceived = false;
    bool shipInputReceived = false;
    const int povHatMode = prefs.povHatMode;   // 1 pan, 2 snap
    if (!m_povHatActive)
        m_povHatPanLastSpeedFactor = s_povHatPanSpeedFactorStart;
    const bool wasRearView = m_rearView;
    m_rearView = false;

    const int messageCount = m_queue ? m_queue->getNumberOfMessages() : 0;
    for (int i = 0; i < messageCount; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_queue->getMessage(i, &message, &value);
        switch (message)
        {
        case CM_rearView:
            m_rearView = true;
            if (m_yaw < 0.0f)
                setYawAndYawTarget(-PI, -PI);
            else
                setYawAndYawTarget(PI, PI);
            setPitchAndPitchTarget(0.0f, 0.0f);
            break;

        case CM_yawButton:
        case CM_pitchButton:
        case CM_rollButton:
            shipInputReceived = true;
            break;

        case CM_joystickPovDirection:
            if (povHatMode == 2)
            {
                const double sine = x87Sin(value);
                const double cosine = x87Cos(value);
                const float yawTarget = F(r(sine * prefs.povHatSnapAngle));
                const float pitchTarget = F(-r(cosine * prefs.povHatSnapAngle));
                setYawAndYawTarget(m_yaw, yawTarget);
                setPitchAndPitchTarget(m_pitch, pitchTarget);
            }
            else if (povHatMode == 1)
            {
                const double sine = x87Sin(value);
                const double cosine = x87Cos(value);
                const float yawSpeed = F(r(sine * prefs.povHatPanSpeed));
                const float pitchSpeed = F(-r(cosine * prefs.povHatPanSpeed));
                const float step = elapsedTime >= 1.0f ? 1.0f : elapsedTime;
                m_povHatPanLastSpeedFactor = F(r(r((static_cast<double>(s_povHatPanSpeedFactorEnd) - m_povHatPanLastSpeedFactor) * step) + m_povHatPanLastSpeedFactor));
                const double scaledStep = r(static_cast<double>(m_povHatPanLastSpeedFactor) * elapsedTime);
                yawMod = F(r(r(static_cast<double>(yawSpeed) * scaledStep) + yawMod));
                pitchMod = F(r(r(static_cast<double>(pitchSpeed) * scaledStep) + pitchMod));
            }
            m_povHatActive = true;
            break;

        case CM_joystickPovCenter:
            if (povHatMode == 2)
            {
                setYawAndYawTarget(m_yaw, 0.0f);
                setPitchAndPitchTarget(m_pitch, 0.0f);
            }
            m_povHatActive = false;
            break;

        case CM_yaw:
        case CM_pitch:
        case CM_roll:
        {
            if (value < -0.5f || value > 0.5f)
                joystickInputReceived = true;
            if (message == CM_roll)
                break;
            const bool negative = value < 0.0f;
            float squared = F(r(static_cast<double>(value) * value));
            squared = squared < 0.0f ? 0.0f : (squared > 1.0f ? 1.0f : squared);
            const float signedValue = negative ? -squared : squared;
            if (message == CM_yaw)
                joystickYawMod = F(r(static_cast<double>(signedValue) * 0.1f));
            else
            {
                const float v = prefs.joystickInverted ? signedValue : -signedValue;
                joystickPitchMod = F(r(r(static_cast<double>(v) * 0.05f) + joystickPitchMod));
            }
            break;
        }

        case CM_cameraYawMouse:
            if (pilotMouseMode == SpaceControlExternals::PMM_cockpitCamera || wasLocked)
            {
                yawMod = F(r(static_cast<double>(value) + yawMod));
                if (value < -0.005f || value > 0.005f)
                    cameraInputReceived = true;
            }
            else if (pilotMouseMode == SpaceControlExternals::PMM_virtualJoystick)
            {
                if (value < -0.005f || value > 0.005f)
                    shipInputReceived = true;
            }
            break;

        case CM_cameraPitchMouse:
            if (pilotMouseMode == SpaceControlExternals::PMM_cockpitCamera || wasLocked)
            {
                pitchMod = F(r(static_cast<double>(value) + pitchMod));
                if (value < -0.005f || value > 0.005f)
                    cameraInputReceived = true;
            }
            else if (pilotMouseMode == SpaceControlExternals::PMM_virtualJoystick)
            {
                if (value < -0.005f || value > 0.005f)
                    shipInputReceived = true;
            }
            break;

        case CM_cameraZoom:
        case 0xa7:   // CM_mouseWheel
            if (m_zoomSettingList)
            {
                if (value > 0.0f)
                    m_zoomSetting = std::max(m_zoomSetting - 1, 0);
                else
                    m_zoomSetting = std::min(m_zoomSetting + 1, static_cast<int>(m_zoomSettingList->size()) - 1);
            }
            m_useTimerForCameraRecenter = false;
            m_recenterTimerTime = 0.0f;
            break;

        case CM_cameraLock:
            m_locked = true;
            break;

        case 0x5e:   // CM_cameraReset
            setYawAndYawTarget(m_yaw, 0.0f);
            setPitchAndPitchTarget(m_pitch, 0.0f);
            break;

        default:
            break;
        }
    }

    // ---- the rear view switches the cockpit frame off and back
    if (!wasRearView)
    {
        if (m_rearView)
        {
            m_wasShowCockpitBeforeRearView = getShowCockpit();
            setShowCockpit(false);
        }
    }
    else if (!m_rearView)
    {
        setYawAndYawTarget(0.0f, 0.0f);
        setPitchAndPitchTarget(0.0f, 0.0f);
        if (m_wasShowCockpitBeforeRearView)
            setShowCockpit(true);
    }

    // ---- the camera locks to the pilot's look at target
    if (m_cameraLockTarget)
    {
        ClientObject *const shipClient = const_cast<Object *>(m_shipTarget.getPointer())->asClientObject();
        ShipObject *const ship = shipClient ? shipClient->asShipObject() : 0;
        Object *const lookAtTarget = ship ? ship->getPilotLookAtTarget().getObject() : 0;
        if (lookAtTarget)
        {
            const Transform &w = targetTransform_w;
            const float (*const m)[4] = w.getMatrix();
            const Transform &t = lookAtTarget->getTransform_o2w();
            const double dx = r(static_cast<double>(t.getMatrix()[0][3]) - m[0][3]);
            const double dy = r(static_cast<double>(t.getMatrix()[1][3]) - m[1][3]);
            const double dz = r(static_cast<double>(t.getMatrix()[2][3]) - m[2][3]);
            const float lx = F(r(r(r(static_cast<double>(m[0][0]) * dx) + r(static_cast<double>(m[1][0]) * dy)) + r(static_cast<double>(m[2][0]) * dz)));
            const float ly = F(r(r(r(static_cast<double>(m[0][1]) * dx) + r(static_cast<double>(m[1][1]) * dy)) + r(static_cast<double>(m[2][1]) * dz)));
            const float lz = F(r(r(r(static_cast<double>(m[0][2]) * dx) + r(static_cast<double>(m[1][2]) * dy)) + r(static_cast<double>(m[2][2]) * dz)));
            float theta = 0.0f;
            if (!(lx - 0.01f < 0.0f && 0.0f < lx + 0.01f) || !(lz - 0.01f < 0.0f && 0.0f < lz + 0.01f))
                theta = F(x87Atan2(lx, lz));
            setYawAndYawTarget(m_yaw, theta);
            const double horizontal = r(std::sqrt(r(r(static_cast<double>(lx) * lx) + r(static_cast<double>(lz) * lz))));
            setPitchAndPitchTarget(m_pitch, F(x87Atan2(-static_cast<double>(ly), horizontal)));
        }
    }

    // ---- what moved the camera, and the recenter timer
    if (m_locked)
    {
        yawMod = F(r(static_cast<double>(joystickYawMod) + yawMod));
        pitchMod = F(r(static_cast<double>(joystickPitchMod) + pitchMod));
    }
    bool resetTimer = false;
    if (joystickInputReceived)
    {
        if (m_locked)
            resetTimer = true;
        else
            shipInputReceived = true;
    }
    if (!resetTimer)
    {
        if (cameraInputReceived)
            resetTimer = true;
        else if (shipInputReceived && !m_locked && prefs.cockpitCameraRecenterOnShipMovement)
            m_useTimerForCameraRecenter = true;
    }
    if (resetTimer)
    {
        m_useTimerForCameraRecenter = false;
        m_recenterTimerTime = 0.0f;
    }

    // ---- the zoom
    if (m_zoomSettingList)
    {
        double zoom = getMaximumZoomOutSetting();
        const float setting = (*m_zoomSettingList)[static_cast<size_t>(m_zoomSetting)];
        if (0.0f <= setting)
        {
            if (setting <= zoom)
                zoom = setting;
        }
        else
            zoom = 0.0;
        m_zoom = F(r(zoom * zoomMultiplier));
    }
    if (m_firstPersonDistance <= m_zoom)
        m_currentZoom = m_firstPersonDistance < m_currentZoom ? m_currentZoom : m_firstPersonDistance;
    {
        const float step = F(r(static_cast<double>(elapsedTime) * 5.0)) >= 1.0f ? 1.0f : F(r(static_cast<double>(elapsedTime) * 5.0));
        m_currentZoom = F(r(r((static_cast<double>(m_zoom) - m_currentZoom) * step) + m_currentZoom));
    }

    // ---- the free look
    bool freeLook = m_locked;
    if (!m_locked)
    {
        if (wasLocked && prefs.cockpitCameraRecenterOnShipMovement)
        {
            // the camera lock was released: recenter
            setYawAndYawTarget(m_yaw, 0.0f);
            setPitchAndPitchTarget(m_pitch, 0.0f);
        }
        else if (pilotMouseMode == SpaceControlExternals::PMM_cockpitCamera || povHatMode == 1)
            freeLook = true;
    }
    if (freeLook)
    {
        if (!hooks.headTrackingEnabled())
        {
            if (yawMod <= -0.001f || 0.001f <= yawMod)
            {
                const float yaw = F(r(static_cast<double>(yawMod) + m_yaw));
                const float clamped = clampSymmetric(-s_firstPersonMaximumYaw, yaw, s_firstPersonMaximumYaw);
                setYawAndYawTarget(clamped, clamped);
            }
            if (-0.001f < pitchMod && pitchMod < 0.001f)
            {
                // no pitch change
            }
            else
            {
                const float pitch = F(r(static_cast<double>(pitchMod) + m_pitch));
                const float clamped = clampSymmetric(-s_firstPersonMaximumPitch, pitch, s_firstPersonMaximumPitch);
                setPitchAndPitchTarget(clamped, clamped);
            }
        }
        else
        {
            float headYaw = 0.0f;
            float headPitch = 0.0f;
            hooks.headTrackingGetYawAndPitch(headYaw, headPitch);
            const float yaw = clampSymmetric(-s_firstPersonMaximumYaw, F(r(static_cast<double>(headYaw) * s_firstPersonMaximumYaw)), s_firstPersonMaximumYaw);
            setYawAndYawTarget(yaw, yaw);
            const float pitch = clampSymmetric(-s_firstPersonMaximumPitch, F(r(static_cast<double>(headPitch) * s_firstPersonMaximumPitch)), s_firstPersonMaximumPitch);
            setPitchAndPitchTarget(pitch, pitch);
        }
    }

    // ---- apply the free look to the camera
    if (m_yaw != 0.0f)
        yaw_o(m_yaw);
    if (m_pitch != 0.0f)
        pitch_o(m_pitch);

    // ---- what the camera must not draw
    clearObjectsToHide();
    if (const Object *const target = m_target.getPointer())
    {
        ClientObject *const clientObject = const_cast<Object *>(target)->asClientObject();
        if (clientObject && clientObject->asCreatureObject())
            addObjectToHide(clientObject->asCreatureObject());
    }
    ClientWorld::setCollideOverrideExcludeObject(0);
    if (!firstPerson)
    {
        if (m_frameObject.getPointer())
            addObjectToHide(m_frameObject.getPointer());
        // the third person camera looks down onto the ship and trails at the zoom distance, lifted by the preference
        const float pitchDown = F(r(static_cast<double>(s_piOver2) * 0.125));
        if (pitchDown != 0.0f)
            pitch_o(pitchDown);
        const Vector offsetBack(F(r(static_cast<double>(Vector::negativeUnitZ.x) * m_currentZoom)), F(r(static_cast<double>(Vector::negativeUnitZ.y) * m_currentZoom)),
                                F(r(static_cast<double>(Vector::negativeUnitZ.z) * m_currentZoom)));
        move_o(offsetBack);
        const double yOffset = prefs.cockpitCameraYOffset;
        const Vector offsetUp(F(r(Vector::unitY.x * yOffset)), F(r(Vector::unitY.y * yOffset)), F(r(Vector::unitY.z * yOffset)));
        move_o(offsetUp);
    }
    else if (!s_showCockpit && targetCellProperty == CellProperty::getWorldCellProperty())
    {
        // without the cockpit frame the ship itself (outside a cell) is hidden and does not collide with the camera
        addObjectToHide(m_shipTarget.getPointer());
        ClientWorld::setCollideOverrideExcludeObject(m_shipTarget.getPointer());
    }

    float alterResult = GameCamera::alter(elapsedTime);
    AlterResult::incorporateAlterResult(alterResult, 0.0f);
    return alterResult;
}
