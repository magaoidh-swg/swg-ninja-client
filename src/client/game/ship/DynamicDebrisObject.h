// DynamicDebrisObject.h -- a piece of a destroyed ship / component that tumbles away (spin + linear velocity, shrinking away over its lifetime).
//
#ifndef SWG_CLIENT_GAME_SHIP_DYNAMICDEBRISOBJECT_H
#define SWG_CLIENT_GAME_SHIP_DYNAMICDEBRISOBJECT_H

#include "Object.h"
#include "Vector.h"
#include "Watcher.h"

#include <vector>

class Appearance;
class Plane;

class DynamicDebrisObject : public Object
{
public:
    // `front` / `back` receive the new pieces on each side of `plane` (NULL for a side without one); false when the object's appearance could
    // not be cut.  Pieces at least `minimumTrailRadius` big get the trailing damage particle (DynamicMeshAppearance::attachTrailingDamage).
    static bool splitObject(Object &object, const Plane &plane, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float minimumTrailRadius);
    // the object cut by every plane in turn; the pieces (with NULL slots for pieces that were cut again) are appended to `debris`
    static bool splitObjectByPlanes(Object &object, const std::vector<Plane> &planes, std::vector<DynamicDebrisObject *> &debris, float minimumTrailRadius);
    static void setAlpha(Object &object, float alpha);                 // every DynamicMeshAppearance of the tree
    static Appearance *copyAppearance(const Appearance &appearance);

    static void install();
    static void remove();
    DynamicDebrisObject();
    virtual ~DynamicDebrisObject();
    virtual float alter(float elapsedTime);

    void setup(float lifetime, const Vector &velocity, const Vector &spinRates);
    const Vector &getVelocity() const { return m_velocity; }
    void setVelocity(const Vector &v) { m_velocity = v; }
    const Vector &getSpinRates() const { return m_spinRates; }
    void setSpinRates(const Vector &v) { m_spinRates = v; }
    void setInfiniteLifetime(bool b) { m_infiniteLifetime = b; }
    bool getInfiniteLifetime() const { return m_infiniteLifetime; }
    float getLifetime() const { return m_lifetime; }

    static bool getShowTangibleExtent();     // DebugFlags ClientObject/DynamicDebrisObject showTangibleExtent
    static bool getShowFallTowardFrame();    // showFallTowardFrame

private:
    DynamicDebrisObject(const DynamicDebrisObject &);
    DynamicDebrisObject &operator=(const DynamicDebrisObject &);

    // the "fall toward" part of alter (DynamicDebrisObjectFallToward.cpp)
    void findFallTowardObject();               // the nearest capital ship / station in reach (twice the distance when it is behind)
    float fallToward(float elapsedTime);       // steer toward its long axis, explode on it (AlterResult::cms_kill), else 0
    void bounceOffPlayerShip();                // off the box of the player's ship, with a hit effect and a new spin

    Vector m_velocity;            // +0xa0
    Vector m_spinRates;           // +0xac
    Vector m_fallTowardFrame;     // +0xb8 (the last position of the piece's sphere center in the space of the player's ship)
    bool m_insidePlayerShipBox;   // +0xc4 (inside the player's ship box at the last step; starts true)
    float m_lifetime;             // +0xc8
    Watcher<Object> m_fallTowardObject;   // +0xcc
    bool m_infiniteLifetime;      // +0xd4
};

#endif
