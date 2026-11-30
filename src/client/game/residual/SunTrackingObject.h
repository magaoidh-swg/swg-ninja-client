// SunTrackingObject.h -- clientGame SunTrackingObject: an Object (a turret / solar collector base) that yaws towards a world direction every
// frame, optionally with a barrel child that pitches towards it.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_SUNTRACKINGOBJECT_H
#define SWG_CLIENT_GAME_RESIDUAL_SUNTRACKINGOBJECT_H

#include "Object.h"
#include "Vector.h"

class SunTrackingObject : public Object
{
public:
    typedef const Vector &(*DirectionSource)();

    static void setDirectionSource(DirectionSource source);
    static DirectionSource getDirectionSource();

    explicit SunTrackingObject(float yawMaximumRadiansPerSecond);
    virtual ~SunTrackingObject();

    virtual float alter(float elapsedTime);

    void setBarrel(Object *object, float pitchMinimumRadians, float pitchMaximumRadians, float pitchMaximumRadiansPerSecond);
    void setState(bool on);

    // reconstruction-only
    float getYawMaximumRadiansPerSecond() const { return m_yawMaximumRadiansPerSecond; }
    Object *getBarrel() const { return m_barrel; }
    float getPitchMinimumRadians() const { return m_pitchMinimumRadians; }
    float getPitchMaximumRadians() const { return m_pitchMaximumRadians; }
    float getPitchMaximumRadiansPerSecond() const { return m_pitchMaximumRadiansPerSecond; }
    bool getState() const { return m_on; }

    // the two fpatan sequences of (exposed for the differential test)
    static float x87Theta(float x, float z);
    static float x87Phi(float x, float y, float z);

private:
    SunTrackingObject();
    SunTrackingObject(const SunTrackingObject &);
    SunTrackingObject &operator=(const SunTrackingObject &);

    float m_yawMaximumRadiansPerSecond;     // +0xa0
    Object *m_barrel;                       // +0xa4
    float m_pitchMinimumRadians;            // +0xa8
    float m_pitchMaximumRadians;            // +0xac
    float m_pitchMaximumRadiansPerSecond;   // +0xb0
    bool m_on;                              // +0xb4
};

#endif
