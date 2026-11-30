// VehicleHoverDynamics.cpp -- see VehicleHoverDynamics.h.  alter was transcribed from the assembly statement by statement: the x87
// evaluation (which values are stored to float locals, which stay unrounded in registers, how the min/max selections compare) is modelled with
// double arithmetic and explicit float stores.
#include "VehicleHoverDynamics.h"
#include "AlterResult.h"
#include "Fatal.h"
#include "MathCommon.h"
#include "Object.h"
#include "UtilityDiag.h"
#include "X87Math.h"

using X87Math::d;
using X87Math::f;

bool VehicleHoverDynamics::ms_showDebugVehicleBoxes = false;
bool VehicleHoverDynamics::ms_useLookAhead = true;
bool VehicleHoverDynamics::ms_lockLookAhead = false;
bool VehicleHoverDynamics::ms_useDamping = true;
bool VehicleHoverDynamics::ms_useFlattening = true;
bool VehicleHoverDynamics::ms_showCrumbs = false;

namespace
{
    // PI * 0.5 := PI * 0.25 := PI * (1/180.0f); PI
    const float cs_pi = 3.1415927410125732f;
    float piOver2() { return static_cast<float>(static_cast<double>(cs_pi) * 0.5); }
    float piOver4() { return static_cast<float>(static_cast<double>(cs_pi) * 0.25); }
    float degreesToRadians() { return static_cast<float>(static_cast<double>(cs_pi) * static_cast<double>(0.0055555556900799274f)); }

    // customization variable names and scales (written by the static initialisers)
    struct VariableEntry
    {
        const char *name;
        float scale;
    };
    // order of the readParams argument list: speedMax, turnRateMin, turnRateMax, accelMin, accelMax, decel, slopeMod, dampRoll, dampPitch, dampHeight,
    // glide, banking (roll factor turn), hoverHeight, autoLevel
    float variableScale(int index)
    {
        switch (index)
        {
        case 1: case 2: case 11: return degreesToRadians();   // turn_rate_min / turn_rate_max / banking
        case 13: return 0.01f;                                // auto_level: 0x3c23d70a
        default: return 0.1f;                                 // 0x3dcccccd
        }
    }
    const char *const cs_variableNames[14] = {
        "/private/index_speed_max", "/private/index_turn_rate_min", "/private/index_turn_rate_max", "/private/index_accel_min",
        "/private/index_accel_max", "/private/index_decel", "/private/index_slope_mod", "/private/index_damp_roll", "/private/index_damp_pitch",
        "/private/index_damp_height", "/private/index_glide", "/private/index_banking", "/private/index_hover_height", "/private/index_auto_level"
    };

    inline float min1(float x) { return (x < 1.0f) ? x : 1.0f; }   // fcomp 1.0; test ah,5; jnp keep -> keep when strictly less

    // acos / sin of the hardware, directly rounded to float (the original stores them with fstp dword)
    float acosToFloat(float x)
    {
#if defined(_M_IX86) && defined(_MSC_VER)
        float r;
        __asm {
            fld dword ptr [x]
            fld1
            fadd st(0), st(1)
            fld1
            fsub st(0), st(2)
            fmulp st(1), st(0)
            fsqrt
            fxch st(1)
            fpatan
            fstp dword ptr [r]
        }
        return r;
#else
        return static_cast<float>(std::acos(static_cast<double>(x)));
#endif
    }

    bool unimplementedProbe(const char *what)
    {
        UtilityDiag::unimplemented(what);
        return false;
    }

    bool defaultFindMinimumHoverPlane(Object *, float &, float &, const Vector &)
    {
        return unimplementedProbe("VehicleHoverDynamics: hover plane probe (clientGame HoverPlaneHelper) is not installed");
    }
    bool defaultFindMinimumHoverHeight(Object *, float &, const Vector &)
    {
        return unimplementedProbe("VehicleHoverDynamics: hover height probe (clientGame HoverPlaneHelper) is not installed");
    }
    CustomizationData *defaultFetchCustomizationData(Object *)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: CustomizationData of the parent object is not installed");
        return nullptr;
    }
    void defaultAddModifiedCallback(CustomizationData *, VehicleHoverDynamics::CustomizationModifiedCallback, void *)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: CustomizationData::registerModificationCallback is not installed");
    }
    void defaultRemoveModifiedCallback(CustomizationData *, VehicleHoverDynamics::CustomizationModifiedCallback, void *)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: CustomizationData::deregisterModificationCallback is not installed");
    }
    void defaultReleaseCustomizationData(CustomizationData *)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: CustomizationData::release is not installed");
    }
    bool defaultGetRangedIntValue(CustomizationData *, const char *, int &)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: RangedIntCustomizationVariable lookup is not installed");
        return false;
    }
    bool defaultSetRangedIntValue(CustomizationData *, const char *, int)
    {
        UtilityDiag::unimplemented("VehicleHoverDynamics: RangedIntCustomizationVariable lookup is not installed");
        return false;
    }
}

VehicleHoverDynamics::Externals &VehicleHoverDynamics::externals()
{
    static Externals s_externals = { &defaultFindMinimumHoverPlane, &defaultFindMinimumHoverHeight, &defaultFetchCustomizationData,
                                     &defaultAddModifiedCallback, &defaultRemoveModifiedCallback, &defaultReleaseCustomizationData,
                                     &defaultGetRangedIntValue, &defaultSetRangedIntValue };
    return s_externals;
}

float VehicleHoverDynamics::getPiOver2() { return piOver2(); }
float VehicleHoverDynamics::getPiOver4() { return piOver4(); }
float VehicleHoverDynamics::getDegreesToRadians() { return degreesToRadians(); }

VehicleHoverDynamics::VehicleHoverDynamics(Object *owner, float yaw, float hoverHeight)
: Dynamics(owner), m_currentSpeed(0.0f), m_speedMax(0.0f), m_turnRateMin(0.0f), m_turnRateMax(0.0f), m_accelMax(0.0f), m_accelMin(0.0f),
  m_vehicleMotorOffsetY(0.0f), m_distancePopupThisFrame(0.0f), m_dampFactorRoll(2.0f), m_dampFactorPitch(3.0f), m_dampFactorGlide(4.0f),
  m_glideFactorMoving(2.5f), m_pitchFactorAccel(0.0f), m_pitchFactorDecel(0.0f), m_rollFactorTurn(piOver4()), m_targetRoll(0.0f), m_targetPitch(0.0f),
  m_roll(0.0f), m_pitch(0.0f), m_targetY_w(0.0f), m_lastY_w(0.0f), m_lastFrameK_w(0.0f, 0.0f, 0.0f), m_hoverHeight(hoverHeight),
  m_hoverHeightStopped(0.1f), m_baseTransform_o2p(), m_autoLevellingForce(0.5f), m_lastSpeed(0.0f), m_lastTurnDeltaRoll(0.0f),
  m_lastAccelDeltaPitch(0.0f), m_customizationData(nullptr), m_hasAlteredCount(0), m_customizationDataChanged(false), m_turnRatePercentLastFrame(0.0f)
{
    if (owner->isChildObject())
    {
        Object *const parent = owner->getParent();
        if (parent)
        {
            CustomizationData *const data = externals().fetchCustomizationData(parent);
            m_customizationData = data;
            if (data)
                externals().addModifiedCallback(data, &VehicleHoverDynamics::customizationModifiedThunk, this);
        }
    }
    if (!m_customizationData)
        Warning("VehicleHoverDynamics parent customization data not found, physics will be borked");

    m_baseTransform_o2p = Transform::identity;
    m_baseTransform_o2p.yaw_l(yaw);
}

VehicleHoverDynamics::~VehicleHoverDynamics()
{
    if (m_customizationData)
    {
        externals().removeModifiedCallback(m_customizationData, &VehicleHoverDynamics::customizationModifiedThunk, this);
        externals().releaseCustomizationData(m_customizationData);
    }
}

void VehicleHoverDynamics::showDebugBoxHoverPlane(const Vector &) const {}
void VehicleHoverDynamics::showDebugBoxHeight(const Vector &) const {}
void VehicleHoverDynamics::updateCrumbTrail() const {}

void VehicleHoverDynamics::customizationModifiedThunk(const CustomizationData *data, void *context)
{
    static_cast<VehicleHoverDynamics *>(context)->onCustomizationDataModified(data);
}

void VehicleHoverDynamics::onCustomizationDataModified(const CustomizationData *data)
{
    if (data == m_customizationData)
        m_customizationDataChanged = true;
}

// the interpolation parameter is the float-stored ratio speed / speedMax limited to 1.0; the result stays in an x87 register
static double interpolateForSpeed(float speedMax, float speed, float from, float to)
{
    if (speedMax <= 0.0f)
        return 0.0;
    const float ratio = f(d(speed) / d(speedMax));
    const float chosen = (ratio < 1.0f) ? ratio : 1.0f;
    return (d(to) - d(from)) * d(chosen) + d(from);
}

float VehicleHoverDynamics::getTurnRateForSpeedRadians(float currentSpeed) const
{
    return f(interpolateForSpeed(m_speedMax, currentSpeed, m_turnRateMin, m_turnRateMax));
}

// Returns (180 / PI) * the unrounded radians value.  The original leaves the product in st0; CreatureObject::getTurnRate multiplies it by the turn scale
// before anything is rounded, so the callers that need the x87 value take this one.
double VehicleHoverDynamics::getTurnRateForSpeedDegreesExact(float currentSpeed) const
{
    const double radians = interpolateForSpeed(m_speedMax, currentSpeed, m_turnRateMin, m_turnRateMax);
    return (180.0 / d(cs_pi)) * radians;
}

float VehicleHoverDynamics::getTurnRateForSpeedDegrees(float currentSpeed) const
{
    return f(getTurnRateForSpeedDegreesExact(currentSpeed));
}

// the interpolated acceleration stays in st0 as well (CreatureObject::getAcceleration multiplies it by the acceleration percent)
double VehicleHoverDynamics::getAccelForSpeedExact(float currentSpeed) const
{
    return interpolateForSpeed(m_speedMax, currentSpeed, m_accelMin, m_accelMax);
}

float VehicleHoverDynamics::getAccelForSpeed(float currentSpeed) const
{
    return f(getAccelForSpeedExact(currentSpeed));
}

// moves the vehicle along the world up axis so that its world y equals `y` (the repeated "Vector::unitY * (y - getPosition_w().y)" sequence)
static void moveToWorldY(Object *owner, float y)
{
    const double distance = d(y) - d(owner->getTransform_o2w().matrix[1][3]);
    owner->move_p(Vector(f(d(Vector::unitY.x) * distance), f(d(Vector::unitY.y) * distance), f(d(Vector::unitY.z) * distance)));   // bc = unitY
}

// alter -
float VehicleHoverDynamics::alter(float time)
{
    if (time <= 0.0f)
        return AlterResult::cms_keepNoAlter;

    const int alterCount = m_hasAlteredCount++;
    if (alterCount == 2)
        m_customizationDataChanged = true;
    if (m_customizationDataChanged)
        readParamsFromCustomizationData();

    if (m_speedMax <= 0.0f)
        return AlterResult::cms_keepNoAlter;

    Object *const owner = m_owner;
    Object *const motor = owner->getParent();
    if (!motor)
    {
        // the original dereferences NULL here (getTransform_o2w on the missing parent)
        Warning("VehicleHoverDynamics::alter: owner is not a child object");
        return AlterResult::cms_keepNoAlter;
    }
    const Transform &motorTransform = motor->getTransform_o2w();
    const Vector motorK(motorTransform.matrix[0][2], motorTransform.matrix[1][2], motorTransform.matrix[2][2]);   // motorFrameK_w

    const float quotient = f(d(m_currentSpeed) / d(m_speedMax));
    const float speedPercent = (quotient < 1.0f) ? quotient : 1.0f;
    const float speedGlideFactor = f(1.0 / (d(speedPercent) * d(m_glideFactorMoving) + 1.0));

    // change in heading
    const double dotD = (d(motorK.y) * d(m_lastFrameK_w.y) + d(motorK.z) * d(m_lastFrameK_w.z)) + d(motorK.x) * d(m_lastFrameK_w.x);
    const float dotF = f(dotD);
    float deltaHeading = 0.0f;
    if (dotD < 1.0 || dotD != dotD)
        deltaHeading = (dotF <= -1.0f) ? cs_pi : acosToFloat(dotF);

    const float maximumTurnRate = getTurnRateForSpeedRadians(m_currentSpeed);
    m_turnRatePercentLastFrame = (maximumTurnRate > 0.0f) ? f((d(deltaHeading) / d(time)) / d(maximumTurnRate)) : 0.0f;

    const float timeFactorRoll = min1(f(d(time) * d(m_dampFactorRoll)));
    const double pitchProduct = d(time) * d(m_dampFactorPitch);
    const float timeFactorPitchUp = min1(f(pitchProduct + pitchProduct));
    const float timeFactorPitchDown = min1(f(pitchProduct));
    const float timeFactorGlide = min1(f(d(speedGlideFactor) * d(m_dampFactorGlide) * d(time)));

    // acceleration -> pitch
    double accelDeltaPitch = 0.0;
    const float maximumAccel = getAccelForSpeed(m_currentSpeed);
    if (maximumAccel > 0.0f)
    {
        // fst [time] + fcomp 0.0: the zero test uses the unrounded quotient, everything after it the stored float
        const double accelD = (d(m_currentSpeed) - d(m_lastSpeed)) / d(time);
        const float accel = f(accelD);
        if (accelD != 0.0)
        {
            const float accelPercent = min1(f(d(accel) / d(maximumAccel)));
            const double oneMinusTurn = 1.0 - d(m_turnRatePercentLastFrame);
            if (accel > 0.0f)
                accelDeltaPitch = d(accelPercent) * ((oneMinusTurn * (1.0 - d(speedPercent))) * d(m_pitchFactorAccel));
            else
                accelDeltaPitch = -((d(accelPercent) * (oneMinusTurn * d(m_pitchFactorDecel))) * d(speedPercent));
        }
    }
    const float pitchWeight = min1(f(d(timeFactorPitchDown) + d(timeFactorPitchDown)));
    const float accelDeltaPitchF = f((accelDeltaPitch - d(m_lastAccelDeltaPitch)) * d(pitchWeight) + d(m_lastAccelDeltaPitch));
    m_lastAccelDeltaPitch = f(accelDeltaPitch);

    const float pi2 = piOver2();
    const float negPi2 = -pi2;
    if (accelDeltaPitchF > 0.0f && accelDeltaPitchF > m_targetPitch)
    {
        const float sum = f(d(accelDeltaPitchF) + d(m_targetPitch));
        const float a = (accelDeltaPitchF < sum) ? accelDeltaPitchF : sum;   // min(sum, accelDeltaPitch)
        const float b = (a < pi2) ? a : pi2;
        m_targetPitch = (negPi2 < b) ? b : negPi2;
    }
    else if (accelDeltaPitchF < 0.0f && accelDeltaPitchF < m_targetPitch)
    {
        const double sumD = d(accelDeltaPitchF) + d(m_targetPitch);
        const float sum = f(sumD);
        const float a = (sumD < d(accelDeltaPitchF)) ? accelDeltaPitchF : sum;   // max(sum, accelDeltaPitch): compare on the unrounded sum
        const float b = (a < pi2) ? a : pi2;
        m_targetPitch = (negPi2 < b) ? b : negPi2;
    }

    // turn rate -> roll
    float turnDeltaRoll = 0.0f;
    if (m_turnRatePercentLastFrame > 0.0f && maximumTurnRate > 0.0f)
    {
        const float crossY = f(d(motorK.z) * d(m_lastFrameK_w.x) - d(motorK.x) * d(m_lastFrameK_w.z));
        double delta = d(m_rollFactorTurn) * d(m_turnRatePercentLastFrame);
        if (crossY < 0.0f)
        {
            m_turnRatePercentLastFrame = -m_turnRatePercentLastFrame;
            delta = -delta;
        }
        turnDeltaRoll = f((d(speedPercent) * d(0.75f) + d(0.25f)) * delta);
    }
    const float rollWeight = min1(f(d(timeFactorRoll) + d(timeFactorRoll)));
    const double rollLerp = (d(turnDeltaRoll) - d(m_lastTurnDeltaRoll)) * d(rollWeight) + d(m_lastTurnDeltaRoll);
    m_lastTurnDeltaRoll = turnDeltaRoll;
    {
        const double sumD = rollLerp + d(m_targetRoll);
        const float sum = f(sumD);
        const float a = (sumD < d(pi2)) ? sum : pi2;
        m_targetRoll = (negPi2 < a) ? a : negPi2;
    }

    m_distancePopupThisFrame = 0.0f;

    // damped roll / pitch / glide
    if (ms_useDamping)
    {
        m_roll = f((d(m_targetRoll) - d(m_roll)) * d(timeFactorRoll) + d(m_roll));
        const float pitchFactor = (m_targetPitch < m_pitch) ? timeFactorPitchUp : timeFactorPitchDown;
        m_pitch = f((d(m_targetPitch) - d(m_pitch)) * d(pitchFactor) + d(m_pitch));

        const float vehicleY = m_lastY_w;
        m_distancePopupThisFrame = f(d(m_targetY_w) - d(vehicleY));
        const float y = (vehicleY < m_targetY_w) ? m_targetY_w : vehicleY;
        const float newY = f(((d(m_hoverHeight) + d(m_targetY_w)) - d(y)) * d(timeFactorGlide) + d(y));
        moveToWorldY(owner, newY);
        m_lastY_w = newY;
    }

    owner->resetRotateTranslate_o2p();
    owner->setTransform_o2p(m_baseTransform_o2p);
    moveToWorldY(owner, m_lastY_w);

    float lookAheadDistance = ms_useLookAhead ? f(0.5 * d(m_currentSpeed)) : 0.0f;
    if (ms_lockLookAhead)
        lookAheadDistance = f(0.5 * d(m_speedMax));
    const Vector lookAhead(f(d(motorK.x) * d(lookAheadDistance)), f(d(motorK.y) * d(lookAheadDistance)), f(d(motorK.z) * d(lookAheadDistance)));

    float deltaRoll = 0.0f;
    float deltaPitch = 0.0f;
    if (externals().findMinimumHoverPlane(owner, deltaRoll, deltaPitch, lookAhead))
    {
        m_targetRoll = deltaRoll;
        m_targetPitch = deltaPitch;
        if (ms_showDebugVehicleBoxes && ms_useLookAhead)
            showDebugBoxHoverPlane(lookAhead);

        const float vehicleY = m_lastY_w;
        owner->resetRotateTranslate_o2p();
        owner->setTransform_o2p(m_baseTransform_o2p);

        if (ms_useFlattening)
        {
            const double t = 1.0 - d(speedPercent);
            const double t2 = t * t;
            const double t4 = t2 * t2;
            m_targetRoll = f(((-d(m_targetRoll) * t4) * d(m_autoLevellingForce)) + d(m_targetRoll));
            m_targetPitch = f(((-d(m_targetPitch) * t4) * d(m_autoLevellingForce)) + d(m_targetPitch));
        }
        if (!ms_useDamping)
        {
            m_roll = m_targetRoll;
            m_pitch = m_targetPitch;
        }
        owner->pitch_o(m_pitch);
        owner->roll_o(m_roll);
        moveToWorldY(owner, m_lastY_w);

        // look-ahead vector in the vehicle's parent space: vehicleFrameK_w * distance, then base transform rotateTranslate_p2l (inline: dx / dy are
        // float stores, dz stays unrounded)
        const Transform &vehicleTransform = owner->getTransform_o2w();
        const float kx = vehicleTransform.matrix[0][2], ky = vehicleTransform.matrix[1][2], kz = vehicleTransform.matrix[2][2];
        const float aheadX = f(d(kx) * d(lookAheadDistance));
        const double aheadY = d(ky) * d(lookAheadDistance);
        const double aheadZ = d(kz) * d(lookAheadDistance);
        const Transform::matrix_t &m = m_baseTransform_o2p.matrix;
        const float dx = f(d(aheadX) - d(m[0][3]));
        const float dy = f(aheadY - d(m[1][3]));
        const double dz = aheadZ - d(m[2][3]);
        const Vector lookAheadVehicle(f((dz * d(m[2][0]) + d(dy) * d(m[1][0])) + d(dx) * d(m[0][0])),
                                      f((dz * d(m[2][1]) + d(dy) * d(m[1][1])) + d(dx) * d(m[0][1])),
                                      f((dz * d(m[2][2]) + d(dy) * d(m[1][2])) + d(dx) * d(m[0][2])));

        if (externals().findMinimumHoverHeight(owner, m_targetY_w, lookAheadVehicle))
        {
            if (ms_showDebugVehicleBoxes && ms_useLookAhead)
                showDebugBoxHeight(lookAheadVehicle);

            m_distancePopupThisFrame = f((d(m_targetY_w) - d(vehicleY)) + d(m_distancePopupThisFrame));
            float y = (vehicleY < m_targetY_w) ? m_targetY_w : vehicleY;
            if (!ms_useDamping)
            {
                m_targetY_w = f(d(m_hoverHeight) + d(m_targetY_w));
                y = m_targetY_w;
            }
            moveToWorldY(owner, y);
            m_lastY_w = y;
            m_vehicleMotorOffsetY = f(d(m_lastY_w) - d(motor->getTransform_o2w().matrix[1][3]));
        }
    }

    if (ms_showCrumbs)
        updateCrumbTrail();

    m_lastFrameK_w = motorK;
    m_lastSpeed = m_currentSpeed;
    return AlterResult::cms_keepNoAlter;
}

// ---- customization data --------------------------------------------------------------------------------------------------------------------------

void VehicleHoverDynamics::readParamsFromCustomizationData(CustomizationData *data, float &speedMax, float &turnRateMin, float &turnRateMax, float &accelMin,
                                                           float &accelMax, float &decel, float &slopeMod, float &dampFactorRoll, float &dampFactorPitch,
                                                           float &dampFactorGlide, float &glideFactorMoving, float &rollFactorTurn, float &hoverHeight,
                                                           float &autoLevellingForce)
{
    float *const destinations[14] = { &speedMax, &turnRateMin, &turnRateMax, &accelMin, &accelMax, &decel, &slopeMod, &dampFactorRoll, &dampFactorPitch,
                                      &dampFactorGlide, &glideFactorMoving, &rollFactorTurn, &hoverHeight, &autoLevellingForce };
    for (int i = 0; i < 14; ++i)
    {
        int value = 0;
        if (!externals().getRangedIntValue(data, cs_variableNames[i], value))
            Warning("VehicleHoverDynamics customization param [%s] not found", cs_variableNames[i]);
        else
            *destinations[i] = f(static_cast<double>(value) * d(variableScale(i)));   // fild (exact) * scale, fstp dword
    }
}

void VehicleHoverDynamics::readParamsFromCustomizationData(CustomizationData *data, float &speedMax, float &turnRateMin, float &turnRateMax, float &accelMin,
                                                           float &accelMax)
{
    float dummy = 0.0f;
    readParamsFromCustomizationData(data, speedMax, turnRateMin, turnRateMax, accelMin, accelMax, dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy);
}

void VehicleHoverDynamics::readParamsFromCustomizationData()
{
    if (!m_customizationData)
        return;
    m_customizationDataChanged = false;
    float decel = 0.0f;
    float slopeMod = 0.0f;
    readParamsFromCustomizationData(m_customizationData, m_speedMax, m_turnRateMin, m_turnRateMax, m_accelMin, m_accelMax, decel, slopeMod, m_dampFactorRoll,
                                    m_dampFactorPitch, m_dampFactorGlide, m_glideFactorMoving, m_rollFactorTurn, m_hoverHeight, m_autoLevellingForce);
}

void VehicleHoverDynamics::setInitialParams(CustomizationData *data, float speedMax, float turnRateMinDegrees, float turnRateMaxDegrees, float accelMin,
                                            float accelMax)
{
    const float turnRateMin = f(d(cs_pi) * d(turnRateMinDegrees) * d(0.0055555556900799274f));
    const float turnRateMax = f(d(cs_pi) * d(turnRateMaxDegrees) * d(0.0055555556900799274f));
    const float values[5] = { speedMax, turnRateMin, turnRateMax, accelMin, accelMax };
    for (int i = 0; i < 5; ++i)
    {
        const double quotient = d(values[i]) / d(variableScale(i));
        // __ftol: truncation toward zero
        if (!externals().setRangedIntValue(data, cs_variableNames[i], static_cast<int>(quotient)))
            Warning("VehicleHoverDynamics customization param [%s] not found", cs_variableNames[i]);
    }
}
