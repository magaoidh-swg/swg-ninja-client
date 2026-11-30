// AsteroidDynamics.h -- SimpleDynamics that also spins its owner (space asteroids / debris).
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_ASTEROIDDYNAMICS_H
#define SWG_CLIENT_GAME_DYNAMICS_ASTEROIDDYNAMICS_H

#include "SimpleDynamics.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AsteroidDynamics : public SimpleDynamics
{
public:
    AsteroidDynamics(Object *owner, const Vector &velocity_w, const Vector &rotationsPerSecond);
    virtual ~AsteroidDynamics();
    virtual float alter(float time);

private:
    AsteroidDynamics();
    AsteroidDynamics(const AsteroidDynamics &);
    AsteroidDynamics &operator=(const AsteroidDynamics &);

    Vector m_rotationsPerSecond;   // +0x18
    bool m_ignoreFirstFrame;       // +0x24
};

SWG_ORIGINAL_LAYOUT(sizeof(AsteroidDynamics) == 0x28, "AsteroidDynamics is 0x28 bytes");

#endif
