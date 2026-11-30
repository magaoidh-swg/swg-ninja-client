// CreatureControllerMath.h -- the x87 evaluation orders of the small vector / frame computations the creature controllers inline (compiler emitted copies of
// Transform / Vector members whose operand order differs from the out-of-line members).  The operand orders here are those of the original client.
// Doubles stand for the 53 bit precision control of the original; every store to a
// float member rounds.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATURECONTROLLERMATH_H
#define SWG_CLIENT_GAME_OBJECT_CREATURECONTROLLERMATH_H

#include "Object.h"
#include "Transform.h"
#include "Vector.h"

#include <cmath>

namespace CreatureControllerMath
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // x = (((pz * m02) + py * m01) + px * m00) + m03, y = (((pz * m12) + px * m10) + py * m11) + m13, z = (((pz * m22) + px * m20) + py * m21) + m23
    inline Vector worldPosition(const Object *cellObject, const Transform &transform)
    {
        if (!cellObject)
            return Vector(0.0f, 0.0f, 0.0f);
        const float px = transform.matrix[0][3], py = transform.matrix[1][3], pz = transform.matrix[2][3];
        const Transform &t = cellObject->getTransform_o2w();
        return Vector(f(d(pz) * d(t.matrix[0][2]) + d(py) * d(t.matrix[0][1]) + d(px) * d(t.matrix[0][0]) + d(t.matrix[0][3])),
                      f(d(pz) * d(t.matrix[1][2]) + d(px) * d(t.matrix[1][0]) + d(py) * d(t.matrix[1][1]) + d(t.matrix[1][3])),
                      f(d(pz) * d(t.matrix[2][2]) + d(px) * d(t.matrix[2][0]) + d(py) * d(t.matrix[2][1]) + d(t.matrix[2][3])));
    }

    // x = ((kz * m02) + ky * m01) + kx * m00, y = ((kz * m12) + kx * m10) + ky * m11, z = ((kz * m22) + kx * m20) + ky * m21
    inline Vector worldDirection(const Object *cellObject, const Transform &transform)
    {
        if (!cellObject)
            return Vector(0.0f, 0.0f, 0.0f);
        const float kx = transform.matrix[0][2], ky = transform.matrix[1][2], kz = transform.matrix[2][2];
        const Transform &t = cellObject->getTransform_o2w();
        return Vector(f(d(kz) * d(t.matrix[0][2]) + d(ky) * d(t.matrix[0][1]) + d(kx) * d(t.matrix[0][0])),
                      f(d(kz) * d(t.matrix[1][2]) + d(kx) * d(t.matrix[1][0]) + d(ky) * d(t.matrix[1][1])),
                      f(d(kz) * d(t.matrix[2][2]) + d(kx) * d(t.matrix[2][0]) + d(ky) * d(t.matrix[2][1])));
    }

    // x = (z * m20 + y * m10) + x * m00, y = (z * m21 + x * m01) + y * m11, z = (z * m22 + x * m02) + y * m12
    inline Vector rotateP2L(const Transform &t, const Vector &v)
    {
        return Vector(f((d(v.z) * d(t.matrix[2][0]) + d(v.y) * d(t.matrix[1][0])) + d(v.x) * d(t.matrix[0][0])),
                      f((d(v.z) * d(t.matrix[2][1]) + d(v.x) * d(t.matrix[0][1])) + d(v.y) * d(t.matrix[1][1])),
                      f((d(v.z) * d(t.matrix[2][2]) + d(v.x) * d(t.matrix[0][2])) + d(v.y) * d(t.matrix[1][2])));
    }

    inline void rebuildFrameServer(Transform &t, const Vector &j)
    {
        const double kx = d(t.matrix[0][2]), ky = d(t.matrix[1][2]), kz = d(t.matrix[2][2]);
        const double jx = d(j.x), jy = d(j.y), jz = d(j.z);
        t.matrix[0][1] = j.x;
        t.matrix[1][1] = j.y;
        t.matrix[2][1] = j.z;
        const double ix = jy * kz - jz * ky;        // unrounded until its store
        const double iy = jz * kx - kz * jx;
        const float izf = f(ky * jx - jy * kx);     // stored and reloaded
        t.matrix[2][0] = izf;
        t.matrix[0][2] = f(jz * iy - jy * d(izf));
        t.matrix[1][2] = f(d(izf) * jx - jz * ix);
        t.matrix[2][2] = f(jy * ix - iy * jx);
        t.matrix[0][0] = f(ix);
        t.matrix[1][0] = f(iy);
    }

    // both frames: the up vector and the ground normal
    // the turn threshold: pi * (1/180) in radians per degree, times 10
    inline float turnRadiansPerDegree() { return f(d(3.1415927f) * d(0.0055555557f)); }
    inline float turnThresholdRadiansPerSecond() { return f(d(turnRadiansPerDegree()) * d(10.0f)); }

    // the heading of an object: fpatan(m02, m22) of its object-to-world transform, stored as a float
    inline float turnYaw(const Transform &objectToWorld) { return f(std::atan2(d(objectToWorld.matrix[0][2]), d(objectToWorld.matrix[2][2]))); }

    // the look-at query: the facts about the owner / appearance / target the function reads from the objects, in the order the original tests them
    struct LookAtQuery
    {
        bool ownerIsIncapacitatedOrDead;   // the owner is a creature in posture 13 / 14
        bool inCombatState;                // the animation controller's destination path has the "combat" state
        bool hasSkeletalAppearance;        // vtable +0x74 answers
        bool hasTargetObject;
        bool targetPositionValid;          // byte +0xdc, answered when there is no target object
        bool targetIsPlayersMount;         // the local player rides exactly the target
        float minimumDot;
    };

    // CreatureController::allowLookAtTarget from the posture test on.  `targetPosition` is the translation of the target's object-to-world transform, `owner` the owner's object-to-world transform.
    // The direction to the target in the owner's frame (y dropped, x87: dx unrounded, dy / dz stored, dz multiplied once unrounded and once rounded)
    // must lie within the cone: dot with the owner's forward axis >= minimumDot (an unordered dot fails).
    inline bool lookAtAllowed(const LookAtQuery &q, const Transform &owner, const Vector &targetPosition)
    {
        if (q.ownerIsIncapacitatedOrDead)
            return false;
        if (q.inCombatState)
            return false;
        if (!q.hasSkeletalAppearance)
            return false;
        if (!q.hasTargetObject)
            return q.targetPositionValid;
        if (q.targetIsPlayersMount)
            return false;
        const double dx = d(targetPosition.x) - d(owner.matrix[0][3]);
        const float dy = f(d(targetPosition.y) - d(owner.matrix[1][3]));
        const double dzExact = d(targetPosition.z) - d(owner.matrix[2][3]);
        const float dz = f(dzExact);
        const double lz = (dzExact * d(owner.matrix[2][2]) + d(dy) * d(owner.matrix[1][2])) + dx * d(owner.matrix[0][2]);
        const double lx = (d(dz) * d(owner.matrix[2][0]) + d(dy) * d(owner.matrix[1][0])) + dx * d(owner.matrix[0][0]);
        Vector local(f(lx), 0.0f, f(lz));
        if (!local.normalize())
            return false;
        const double dot = (d(local.z) * d(Vector::unitZ.z) + d(local.x) * d(Vector::unitZ.x)) + d(Vector::unitZ.y) * d(local.y);
        return dot >= d(q.minimumDot);
    }

    // Game::install: cos(half of the look-at field of view); radians per degree = pi * (1/180), and the field of view is
    // radians per degree * 160: a field of view of 160 degrees
    inline float lookAtMinimumDot()
    {
        const float radiansPerDegree = f(d(3.1415927f) * d(0.0055555557f));
        const float fieldOfView = f(d(radiansPerDegree) * d(160.0f));
        return f(std::cos(d(fieldOfView) * d(0.5f)));
    }

    struct TurnState
    {
        float lastYaw;      // controller +0x3c
        int direction;      // +0x40
        float timer;        // +0x44
    };

    // CreatureController::updateTurnState from the yaw on (the caller has checked that the animation is valid, time > 0 and the owner exists).  Returns true when the skeletal appearance's yaw
    // direction is set (always unless the turn logic is disabled); `direction` is then the value passed to SkeletalAppearance2::setYawDirection and is stored
    // in the state.  The yaw is stored as the last yaw in both cases.
    inline bool turnStep(TurnState &state, float yaw, float time, bool turnLogicDisabled, bool turningAnimationDisabled, float threshold)
    {
        bool setDirection = false;
        if (!turnLogicDisabled)
        {
            int direction;
            if (turningAnimationDisabled)
                direction = 0;
            else
            {
                const double pi = d(3.1415927f);
                const double difference = d(yaw) - d(state.lastYaw);        // extended precision, not stored
                const double rate = difference / d(time);
                if (rate > d(threshold))
                {
                    direction = (difference <= pi) ? 1 : -1;                // an unordered difference takes the -1 branch
                    state.timer = 0.5f;
                }
                else if (rate < -d(threshold))
                {
                    direction = (difference >= -pi) ? -1 : 1;               // an unordered difference takes the +1 branch
                    state.timer = 0.5f;
                }
                else
                {
                    // the timer runs down; only a value below zero is replaced by zero (an unordered value stays); the direction is kept while it is positive
                    const float remaining = f(d(state.timer) - d(time));
                    const float chosen = (remaining < 0.0f) ? 0.0f : remaining;
                    state.timer = chosen;
                    direction = (chosen > 0.0f) ? state.direction : 0;
                }
            }
            state.direction = direction;
            setDirection = true;
        }
        state.lastYaw = yaw;
        return setDirection;
    }

    inline void rebuildFrameGround(Transform &t, const Vector &j)
    {
        const double kx = d(t.matrix[0][2]), ky = d(t.matrix[1][2]), kz = d(t.matrix[2][2]);
        const double jx = d(j.x), jy = d(j.y), jz = d(j.z);
        t.matrix[0][1] = j.x;
        t.matrix[1][1] = j.y;
        t.matrix[2][1] = j.z;
        const double ix = kz * jy - ky * jz;
        const double iy = kx * jz - kz * jx;
        const double iz = ky * jx - kx * jy;
        const float m22 = f(jy * ix - iy * jx);
        const float m12 = f(iz * jx - jz * ix);
        const float m02 = f(jz * iy - jy * iz);
        t.matrix[0][0] = f(ix);
        t.matrix[1][0] = f(iy);
        t.matrix[2][0] = f(iz);
        t.matrix[0][2] = m02;
        t.matrix[1][2] = m12;
        t.matrix[2][2] = m22;
    }
}

#endif
