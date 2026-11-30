// AsteroidDynamics.h -- SimpleDynamics that also spins its owner (space asteroids / debris).
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_ASTEROIDDYNAMICS_H
#define SWG_CLIENT_GAME_DYNAMICS_ASTEROIDDYNAMICS_H

#include "SimpleDynamics.h"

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

#if defined(_M_IX86)
static_assert(sizeof(AsteroidDynamics) == 0x28, "AsteroidDynamics is 0x28 bytes");
#endif

#endif
