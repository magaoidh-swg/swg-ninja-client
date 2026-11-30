// SpaceAvoidanceManager.h -- the sphere sweep of the space obstacle avoidance (Missile::avoidObstacles, the autopilot look-ahead).
//
#ifndef SWG_SHARED_COLLISION_WORLD_SPACEAVOIDANCEMANAGER_H
#define SWG_SHARED_COLLISION_WORLD_SPACEAVOIDANCEMANAGER_H

class Object;
class Transform;
class Vector;

namespace SpaceAvoidanceManager
{
    // Returns true with `out` set when a collider blocks the sweep and a way around it exists.
    bool getAvoidancePosition(const Transform &start_o2w, float radius, const Vector &velocity, const Vector &end_w, Vector &out, const Object *ignore, bool includeDynamic);

    // `ship` needs a CollisionProperty (the original dereferences it); without one the answer is false.
    bool getAvoidancePositionForObject(Object &ship, const Vector &velocity, const Vector &end_w, Vector &out, bool includeDynamic);

    // the two byte flags (useBoundingSphereCenter) and (warnOnFailure); the original has no writer, they exist for the tests
    void setDebugFlags(bool useBoundingSphereCenter, bool warnOnFailure);
}

#endif
