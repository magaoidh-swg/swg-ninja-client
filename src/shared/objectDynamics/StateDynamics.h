// StateDynamics.h -- Dynamics with an on/off state that ramps in and out over a timer; subclasses implement realAlter.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_STATEDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_STATEDYNAMICS_H

#include "Dynamics.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class StateDynamics : public Dynamics
{
public:
    explicit StateDynamics(Object *owner);
    virtual ~StateDynamics();

    virtual float alter(float elapsedTime);
    void setState(bool on);

    enum State { S_off, S_offToOn, S_on, S_onToOff };
    State getState() const { return m_state; }

protected:
    virtual void realAlter(float elapsedTime);

private:
    StateDynamics();
    StateDynamics(const StateDynamics &);
    StateDynamics &operator=(const StateDynamics &);

    State m_state;           // +8
    float m_timerDuration;   // +0xc
    float m_timerElapsed;    // +0x10
};

SWG_ORIGINAL_LAYOUT(sizeof(StateDynamics) == 0x14, "StateDynamics is 0x14 bytes");

#endif
