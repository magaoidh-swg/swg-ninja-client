// Countermeasure.h -- a chaff / flare object: it leaves the back of a ship, scattered by a random yaw and pitch, flies straight on along its K axis for 10
// seconds and kills itself.  MissileManager::launchCountermeasure creates a group of them; a missile that the server says was countermeasured homes
// on the last one (Missile::countermeasure).
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_COUNTERMEASURE_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_COUNTERMEASURE_H

#include "Object.h"
#include "Vector.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;

class Countermeasure : public Object
{
public:
    Countermeasure(const Vector &position_w, const Vector &direction_w, const AppearanceTemplate *appearanceTemplate, float speed, float maxScatterAngle);
    virtual ~Countermeasure();

    virtual float alter(float elapsedTime);

    float getLifetime() const { return m_lifetime; }
    float getElapsedTime() const { return m_elapsedTime; }
    float getSpeed() const { return m_speed; }

private:
    Countermeasure(const Countermeasure &);
    Countermeasure &operator=(const Countermeasure &);

    float m_lifetime;      // +0xa0
    float m_elapsedTime;   // +0xa4
    float m_speed;         // +0xa8
    unsigned m_unusedAc;   // +0xac (never written)
};

SWG_ORIGINAL_LAYOUT(sizeof(Countermeasure) == 0xb0, "Countermeasure is 0xb0 bytes (operator new 0xb0 in MissileManager::launchCountermeasure)");

#endif
