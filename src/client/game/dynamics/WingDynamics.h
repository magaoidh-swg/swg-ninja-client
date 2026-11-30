// WingDynamics.h -- Dynamics that opens / closes the wing of a ship by rolling it, following the "wings opened" condition of its parent object.
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_WINGDYNAMICS_H
#define SWG_CLIENT_GAME_DYNAMICS_WINGDYNAMICS_H

#include "Dynamics.h"
#include "Transform.h"
#include "Vector.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SoundTemplate;

class WingDynamics : public Dynamics
{
public:
    struct Externals
    {
        // TangibleObject::hasCondition(C_wingsOpened) of the object the owner is attached to (`*(parent + 0x38c) >> 14 & 1`)
        bool (*isWingsOpened)(const Object *attachedToObject);
        // Audio::playSound(soundTemplate->getName, owner->getPosition_w, owner->getParentCell)
        void (*playSound)(const SoundTemplate *soundTemplate, const Vector &position_w, Object *owner);
    };
    static Externals &externals();

    WingDynamics(Object *owner, float rotation, float rotationTime, const SoundTemplate *soundTemplate);
    virtual ~WingDynamics();
    virtual float alter(float elapsedTime);

private:
    WingDynamics();
    WingDynamics(const WingDynamics &);
    WingDynamics &operator=(const WingDynamics &);

    bool m_currentState;                    // +8
    bool m_desiredState;                    // +9
    Transform m_initialTransform_p;         // +0xc
    float m_rotation;                       // +0x3c
    float m_timerDuration;                  // +0x40
    float m_timerElapsed;                   // +0x44
    bool m_transitioning;                   // +0x48
    const SoundTemplate *m_soundTemplate;   // +0x4c
};

SWG_ORIGINAL_LAYOUT(sizeof(WingDynamics) == 0x50, "WingDynamics is 0x50 bytes");

#endif
