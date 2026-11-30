// SeesawDynamics.h -- StateDynamics that rocks its owner back and forth around one local axis with a sine wave.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_SEESAWDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_SEESAWDYNAMICS_H

#include "StateDynamics.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SeesawDynamics : public StateDynamics
{
public:
    enum Type { T_yaw, T_pitch, T_roll };

    SeesawDynamics(Object *owner, Type type, float seesawsPerSecond, float seesawMagnitude);
    virtual ~SeesawDynamics();

protected:
    virtual void realAlter(float elapsedTime);

private:
    SeesawDynamics();
    SeesawDynamics(const SeesawDynamics &);
    SeesawDynamics &operator=(const SeesawDynamics &);

    Type m_type;                // +0x14
    float m_seesawsPerSecond;   // +0x18
    float m_seesawMagnitude;    // +0x1c
    float m_dy;                 // +0x20
};

SWG_ORIGINAL_LAYOUT(sizeof(SeesawDynamics) == 0x24, "SeesawDynamics is 0x24 bytes");

#endif
