// CockpitCameraDampener.h -- CockpitCamera::CameraDampener: the third person cockpit camera trails the ship on a spring (the "space camera elasticity" preference).
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_COCKPITCAMERADAMPENER_H
#define SWG_CLIENT_GAME_SPACECONTROL_COCKPITCAMERADAMPENER_H

#include "Transform.h"
#include "Vector.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CockpitCameraDampener
{
public:
    CockpitCameraDampener();

    void setDampen(bool dampen) { m_dampen = dampen; }
    Transform update(const Transform &transform, float elapsedTime);
    Transform getCurrentTransform() const { return m_currentTransform; }
    float getTimeWindow() const { return m_timeWindow; }

    // the update with the desired time window given explicitly (CuiPreferences::getSpaceCameraElasticity): the function the differential test calls
    Transform updateWithElasticity(const Transform &transform, float elapsedTime, float elasticity);

    // the component wise lerp ((b - a) * t) + a
    static Vector lerp(const Vector &a, const Vector &b, float t);

private:
    Transform m_currentTransform;   // +0x00
    float m_timeWindow;             // +0x30
    bool m_dampen;                  // +0x34
    Vector m_lastUpdatePosition;    // +0x38
    float m_currentSpeed;           // +0x44
};

SWG_ORIGINAL_LAYOUT(sizeof(CockpitCameraDampener) == 0x48, "CameraDampener is 0x48 bytes (operator new 0x48)");

#endif
