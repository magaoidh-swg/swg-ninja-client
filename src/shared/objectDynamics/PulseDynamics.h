// PulseDynamics.h -- SimpleDynamics that pulses the owner's (recursive) scale between a minimum and maximum factor.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_PULSEDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_PULSEDYNAMICS_H

#include "SimpleDynamics.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PulseDynamics : public SimpleDynamics
{
public:
    PulseDynamics(Object *owner, float minimumSize, float maximumSize, float speed = 1.0f);
    virtual ~PulseDynamics();

    virtual float alter(float elapsedTime);

private:
    PulseDynamics();
    PulseDynamics(const PulseDynamics &);
    PulseDynamics &operator=(const PulseDynamics &);

    float m_minimumSize;         // +0x18
    float m_maximumSize;         // +0x1c
    float m_speed;               // +0x20
    Vector m_baseScale;          // +0x24
    float m_currentSize;         // +0x30
    float m_pulseGrowDirection;  // +0x34 (1.0 or -1.0)
};

SWG_ORIGINAL_LAYOUT(sizeof(PulseDynamics) == 0x38, "PulseDynamics is 0x38 bytes");

#endif
