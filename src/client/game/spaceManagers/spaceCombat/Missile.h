// Missile.h -- the client side missile: an Object that flies from its launcher to the target the server named, with a trail object as a child, the fire
// effect at the start, and a hit / countermeasure effect at the end.  MissileManager::addMissile creates it, the server's UpdateMissileMessage
// (the scene receiver -> MissileManager) tells it whether it hit, missed or was countermeasured.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_MISSILE_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_MISSILE_H

#include "CachedNetworkId.h"
#include "Capsule.h"
#include "Object.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class ClientEffectTemplate;

class Missile : public Object
{
public:
    enum State
    {
        S_launch = 0,            // flying out of the launcher along the launch direction, blending into the homing velocity
        S_tracking = 1,          // homing on the target position
        S_noTarget = 2,          // the server said it missed or it was countermeasured without a target object: straight on until it hits something
        S_countermeasured = 3    // homing on the countermeasure that decoyed it
    };

    // the arguments of MissileManager::addMissile (the push order)
    Missile(int missileId, int missileTypeId, Object *targetObject, const NetworkId &source, const Transform &sourceLocation_w, const Vector &targetPosition_w,
            int impactTime, float speed, const AppearanceTemplate *missileAppearance, const AppearanceTemplate *trailAppearance,
            const ClientEffectTemplate *fireEffect, const ClientEffectTemplate *hitEffect, const ClientEffectTemplate *countermeasureEffect, bool foundLauncher,
            int targetComponent);
    virtual ~Missile();

    virtual float alter(float elapsedTime);

    void hitTarget();                                                           // empty: the missile flies on until it reaches the target
    void countermeasure(Object *countermeasureObject);                          // the target becomes the countermeasure, NULL included
    void countermeasure();                                                      // countermeasured without a target object: flies on, S_noTarget
    void missTarget();
    Object *getTargetObject() const { return m_target.getPointer(); }

    // the velocity that reaches the target position in the remaining time to impact; never slower than the missile's speed (a perpendicular
    // component is added).  `speedOut` receives the length of the result.  Nothing is written while the time to impact is not positive.
    void computeVelocity(Vector &velocity, float &speedOut) const;
    // the swept sphere of the collision world from the missile along `velocity`; when it is blocked the velocity points at the blocking point with
    // the length `speed`.  Returns true when it was blocked.
    bool avoidObstacles(Vector &velocity, float speed) const;
    // within 5 m of the target position
    bool isCloseToTarget() const;
    // anything but the source and the target in the capsule this frame's movement sweeps (radius 1)
    bool checkForCollision(float elapsedTime) const;

    // the arithmetic of the functions above on explicit values (the object's world transform and members); the members call these
    static void computeVelocity(const Transform &transform_o2w, const Vector &targetPosition_w, float timeToImpact, float speed, const Vector &previousSide,
                                Vector &velocity, float &speedOut);
    static bool isCloseToTarget(const Transform &transform_o2w, const Vector &targetPosition_w);
    static Capsule makeCollisionCapsule(const Vector &position_w, const Vector &velocity_w, float elapsedTime);   // the query capsule
    static Vector computeLaunchVelocity(const Transform &transform_o2p, float speed);
    const Vector &getPreviousSide() const { return m_previousSide; }

    // test / diagnostics support
    int getMissileId() const { return m_missileId; }
    int getMissileTypeId() const { return m_missileTypeId; }
    State getState() const { return static_cast<State>(m_state); }
    const Vector &getTargetPosition_w() const { return m_targetPosition_w; }
    float getTimeToImpact() const { return m_timeToImpact; }
    float getLaunchTime() const { return m_launchTime; }
    float getSpeed() const { return m_speed; }
    const Vector &getVelocity_w() const { return m_velocity_w; }
    const Vector &getLaunchVelocity_w() const { return m_launchVelocity_w; }
    Object *getTrail() const { return m_trail.getPointer(); }
    int getTargetComponent() const { return m_targetComponent; }
    const CachedNetworkId &getSource() const { return m_source; }

    static float getCountermeasureDistanceSquared();
    static float getTargetDistanceSquared();

private:
    Missile(const Missile &);
    Missile &operator=(const Missile &);

    void playHitEffect() const;
    void playCountermeasureEffect() const;
    void removeTrail();
    void explode(bool hit);
    void moveAlongVelocity(float elapsedTime);

    int m_missileId;                                   // +0xa0
    int m_missileTypeId;                               // +0xa4
    int m_state;                                       // +0xa8
    Watcher<Object> m_target;                          // +0xac
    Vector m_targetPosition_w;                         // +0xb4
    float m_timeToImpact;                              // +0xc0
    int m_impactTime;                                  // +0xc4
    float m_launchTime;                                // +0xc8
    float m_speed;                                     // +0xcc
    Vector m_velocity_w;                               // +0xd0
    Vector m_launchVelocity_w;                         // +0xdc
    float m_unusedE8;                                  // +0xe8 (25, never read)
    Watcher<Object> m_trail;                           // +0xec
    const ClientEffectTemplate *m_hitEffect;           // +0xf4
    const ClientEffectTemplate *m_countermeasureEffect;   // +0xf8
    Vector m_previousSide;                             // 0xfc (a random unit vector)
    int m_targetComponent;                             // +0x108
    CachedNetworkId m_source;                          // +0x110
};

SWG_ORIGINAL_LAYOUT(sizeof(Missile) == 0x120, "Missile is 0x120 bytes (operator new 0x120 in MissileManager::addMissile)");

#endif
