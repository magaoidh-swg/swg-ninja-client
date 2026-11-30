// VehicleHoverDynamics.h -- abstract hover-vehicle physics (sharedGame): damped roll / pitch / glide of a vehicle body that is a child object of a
// "motor" object, driven by terrain probes in front of the vehicle.
//
//
// External services (NOT part of this library): the two terrain probes (clientGame hover-plane helper over the collision
// world) and the CustomizationData API (the shared customization library).  They are reached through VehicleHoverDynamics::externals(); a hook that is
// not installed logs "UNIMPLEMENTED: ..." once and reports "nothing found" -- it never fakes success.
#ifndef SWG_SHARED_OBJECTDYNAMICS_VEHICLEHOVERDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_VEHICLEHOVERDYNAMICS_H

#include "Dynamics.h"
#include "Transform.h"
#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CustomizationData;
class Object;

class VehicleHoverDynamics : public Dynamics
{
public:
    typedef void (*CustomizationModifiedCallback)(const CustomizationData *data, void *context);

    struct Externals
    {
        // finds the minimum hover plane below the vehicle for the given world space look-ahead vector; false = nothing found
        bool (*findMinimumHoverPlane)(Object *vehicle, float &deltaRoll, float &deltaPitch, const Vector &lookAhead);
        // finds the minimum hover height below the vehicle (targetY_w is in/out); false = nothing found
        bool (*findMinimumHoverHeight)(Object *vehicle, float &targetY_w, const Vector &lookAheadVehicle);
        // the CustomizationData (with an added reference) of the parent object's CustomizationDataProperty, or NULL
        CustomizationData *(*fetchCustomizationData)(Object *parentObject);
        // CustomizationData::registerModificationCallback / deregisterModificationCallback
        void (*addModifiedCallback)(CustomizationData *data, CustomizationModifiedCallback callback, void *context);
        void (*removeModifiedCallback)(CustomizationData *data, CustomizationModifiedCallback callback, void *context);
        // CustomizationData::release
        void (*releaseCustomizationData)(CustomizationData *data);
        // the RangedIntCustomizationVariable dynamic cast: false when the variable is missing or of another type
        bool (*getRangedIntValue)(CustomizationData *data, const char *variableName, int &value);
        bool (*setRangedIntValue)(CustomizationData *data, const char *variableName, int value);
    };
    static Externals &externals();

    // debug flags (DebugFlags section "VehicleHoverDynamics"); defaults are the initial bytes of the original: damping, flattening, lookAhead on
    static bool ms_showDebugVehicleBoxes;   // "debugBoxes"
    static bool ms_useLookAhead;            // "lookAhead"
    static bool ms_lockLookAhead;           // "lockLookAhead"
    static bool ms_useDamping;              // "damping"
    static bool ms_useFlattening;           // "flattening"
    static bool ms_showCrumbs;              // "showCrumbs"
    static float getPiOver2();
    static float getPiOver4();
    static float getDegreesToRadians();

    VehicleHoverDynamics(Object *owner, float yaw, float hoverHeight);
    virtual ~VehicleHoverDynamics() = 0;
    virtual float alter(float time);

    void setDampRoll(float f) { m_dampFactorRoll = f; }
    void setDampPitch(float f) { m_dampFactorPitch = f; }
    void setDampHeight(float f) { m_dampFactorGlide = f; }
    void setGlide(float f) { m_glideFactorMoving = f; }
    void setPitchAccel(float f) { m_pitchFactorAccel = f; }
    void setPitchDecel(float f) { m_pitchFactorDecel = f; }
    void setRollTurn(float f) { m_rollFactorTurn = f; }
    void setAutoLevel(float f) { m_autoLevellingForce = f; }
    void setHoverHeight(float f) { m_hoverHeight = f; }

    float getTurnRateForSpeedRadians(float currentSpeed) const;
    float getTurnRateForSpeedDegrees(float currentSpeed) const;
    float getAccelForSpeed(float currentSpeed) const;
    // the x87 results of before they are stored to a float (CreatureObject::getTurnRate / getAcceleration multiply them)
    double getTurnRateForSpeedDegreesExact(float currentSpeed) const;
    double getAccelForSpeedExact(float currentSpeed) const;

    // plain accessors (inline in the original, no addresses)
    float getCurrentSpeed() const { return m_currentSpeed; }
    void setCurrentSpeed(float speed) { m_currentSpeed = speed; }
    float getSpeedMax() const { return m_speedMax; }
    float getTurnRateMin() const { return m_turnRateMin; }
    float getTurnRateMax() const { return m_turnRateMax; }
    float getAccelMin() const { return m_accelMin; }
    float getAccelMax() const { return m_accelMax; }
    float getDampRoll() const { return m_dampFactorRoll; }
    float getDampPitch() const { return m_dampFactorPitch; }
    float getDampHeight() const { return m_dampFactorGlide; }
    float getGlide() const { return m_glideFactorMoving; }
    float getPitchAccel() const { return m_pitchFactorAccel; }
    float getPitchDecel() const { return m_pitchFactorDecel; }
    float getRollTurn() const { return m_rollFactorTurn; }
    float getAutoLevel() const { return m_autoLevellingForce; }
    float getHoverHeight() const { return m_hoverHeight; }
    float getTargetRoll() const { return m_targetRoll; }
    float getTargetPitch() const { return m_targetPitch; }
    float getRoll() const { return m_roll; }
    float getPitch() const { return m_pitch; }
    float getLastY() const { return m_lastY_w; }
    float getVehicleMotorOffsetY() const { return m_vehicleMotorOffsetY; }
    float getDistancePopupThisFrame() const { return m_distancePopupThisFrame; }
    float getTurnRatePercentLastFrame() const { return m_turnRatePercentLastFrame; }
    CustomizationData *getCustomizationData() const { return m_customizationData; }
    bool isCustomizationDataChanged() const { return m_customizationDataChanged; }

    // re-reads the vehicle parameters from the parent's customization data (and clears the changed flag first)
    void readParamsFromCustomizationData();
    // via the cdecl wrapper
    void onCustomizationDataModified(const CustomizationData *data);

    // 15 argument form.  Every destination receives round(variable) * scale (float store); a missing variable logs the Warning
    // "VehicleHoverDynamics customization param [%s] not found" and leaves the destination untouched.
    static void readParamsFromCustomizationData(CustomizationData *data, float &speedMax, float &turnRateMin, float &turnRateMax, float &accelMin,
                                                float &accelMax, float &decel, float &slopeMod, float &dampFactorRoll, float &dampFactorPitch,
                                                float &dampFactorGlide, float &glideFactorMoving, float &rollFactorTurn, float &hoverHeight,
                                                float &autoLevellingForce);
    // the 6 argument form: the remaining outputs go to a dummy
    static void readParamsFromCustomizationData(CustomizationData *data, float &speedMax, float &turnRateMin, float &turnRateMax, float &accelMin,
                                                float &accelMax);
    // writes the five initial values (turn rates are given in degrees) into the customization data: value = (int)(parameter / scale)
    static void setInitialParams(CustomizationData *data, float speedMax, float turnRateMinDegrees, float turnRateMaxDegrees, float accelMin, float accelMax);

protected:
    virtual void showDebugBoxHoverPlane(const Vector &lookAhead) const;
    virtual void showDebugBoxHeight(const Vector &lookAhead) const;
    virtual void updateCrumbTrail() const;

    float m_currentSpeed;               // +8
    float m_speedMax;                   // +0xc
    float m_turnRateMin;                // +0x10
    float m_turnRateMax;                // +0x14
    float m_accelMax;                   // +0x18
    float m_accelMin;                   // +0x1c
    float m_vehicleMotorOffsetY;        // +0x20
    float m_distancePopupThisFrame;     // +0x24

private:
    VehicleHoverDynamics();
    VehicleHoverDynamics(const VehicleHoverDynamics &);
    VehicleHoverDynamics &operator=(const VehicleHoverDynamics &);

    static void customizationModifiedThunk(const CustomizationData *data, void *context);

    float m_dampFactorRoll;             // +0x28
    float m_dampFactorPitch;            // +0x2c
    float m_dampFactorGlide;            // +0x30
    float m_glideFactorMoving;          // +0x34
    float m_pitchFactorAccel;           // +0x38
    float m_pitchFactorDecel;           // +0x3c
    float m_rollFactorTurn;             // +0x40
    float m_targetRoll;                 // +0x44
    float m_targetPitch;                // +0x48
    float m_roll;                       // +0x4c
    float m_pitch;                      // +0x50
    float m_targetY_w;                  // +0x54
    float m_lastY_w;                    // +0x58
    Vector m_lastFrameK_w;              // +0x5c
    float m_hoverHeight;                // +0x68
    float m_hoverHeightStopped;         // +0x6c
    Transform m_baseTransform_o2p;      // +0x70
    float m_autoLevellingForce;         // +0xa0
    float m_lastSpeed;                  // +0xa4
    float m_lastTurnDeltaRoll;          // +0xa8
    float m_lastAccelDeltaPitch;        // +0xac
    CustomizationData *m_customizationData;   // +0xb0
    int m_hasAlteredCount;              // +0xb4
    bool m_customizationDataChanged;    // +0xb8
    float m_turnRatePercentLastFrame;   // +0xbc
};

SWG_ORIGINAL_LAYOUT(sizeof(VehicleHoverDynamics) == 0xc0, "VehicleHoverDynamics is 0xc0 bytes");

#endif
