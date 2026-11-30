// ShipDebrisSplit.cpp -- see ShipDebrisSplit.h.
#include "ShipDebrisSplit.h"

#include "AxialBox.h"
#include "ClientWorld.h"
#include "DynamicDebrisObject.h"
#include "DynamicMeshAppearance.h"
#include "Plane.h"
#include "Random.h"
#include "RenderWorld.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const float cs_velocityRandomScale = 2.3283064e-10f;
    const float cs_spinRandomScale = 3.259629e-09f;
    const float cs_oneOverTwoTo31 = 4.656613e-10f;
    const float cs_maximumPush = 30.0f;
    const float cs_maximumSpin = 4.0f;
    const float cs_stillSpinSquared = 0.05f;

    // fld -limit; fcomp: below -limit gives -limit; fcomp limit; test ah, 0x41: above limit gives limit (an unordered value is kept)
    float clampSymmetric(float value, float limit)
    {
        if (value < -limit)
            return -limit;
        if (value > limit)
            return limit;
        return value;
    }

    // the rotate_l2p copy: x' = (m02*z + m01*y) + x*m00, y' = (m12*z + m10*x) + m11*y, z' = (m22*z + m20*x) + m21*y
    Vector rotateL2P_4361f0(const X87::Rounder &r, const Transform &t, const Vector &v)
    {
        const Transform::matrix_t &m = t.getMatrix();
        const double x = v.x, y = v.y, z = v.z;
        return Vector(F(r(r(r(D(m[0][2]) * z) + r(D(m[0][1]) * y)) + r(x * m[0][0]))), F(r(r(r(D(m[1][2]) * z) + r(D(m[1][0]) * x)) + r(D(m[1][1]) * y))),
                      F(r(r(r(D(m[2][2]) * z) + r(D(m[2][0]) * x)) + r(D(m[2][1]) * y))));
    }

    // a random value in [low, high]: fild draw; fld high; fsub low; fmulp; fmul 2^-31; fadd low
    float randomBetween(const X87::Rounder &r, float low, float high)
    {
        const int draw = Random::random();
        return F(r(r(r.mul(static_cast<double>(draw), r(D(high) - low)) * cs_oneOverTwoTo31) + low));
    }
}

void ShipDebrisSplit::computeMotion(const Vector &shipVelocity, const Vector &offset, const Vector &pieceCenter, const Vector &pieceSphereCenter, float objectRadius,
                                    Vector &velocity, Vector &spin)
{
    const X87::Rounder r;

    // the push away from the ship's center: (center of the piece + offset of the object) * (0.5 + random / 2^32), at most 30 per axis
    const float directionZ = F(r(D(pieceCenter.z) + offset.z));
    const float directionY = F(r(D(pieceCenter.y) + offset.y));
    const float directionX = F(r(D(pieceCenter.x) + offset.x));
    const int pushDraw = Random::random();
    const double pushFactor = r(r.mul(static_cast<double>(pushDraw), cs_velocityRandomScale) + 0.5f);
    const float pushX = clampSymmetric(F(r(D(directionX) * pushFactor)), cs_maximumPush);
    const float pushY = clampSymmetric(F(r(D(directionY) * pushFactor)), cs_maximumPush);
    const float pushZ = clampSymmetric(F(r(D(directionZ) * pushFactor)), cs_maximumPush);

    // the spin: the piece's sphere center (x, z, y) over the object's radius (when above 0), times 1 + random * 3.26e-9
    float spinX = pieceSphereCenter.x;
    float spinY = pieceSphereCenter.z;
    float spinZ = pieceSphereCenter.y;
    if (objectRadius > 0.0f)                                                             // fcomp 0; test ah, 0x41; jne
    {
        const double inverse = r(1.0 / D(objectRadius));
        spinX = F(r(D(pieceSphereCenter.x) * inverse));
        spinY = F(r(D(pieceSphereCenter.z) * inverse));
        spinZ = F(r(inverse * pieceSphereCenter.y));
    }
    const int spinDraw = Random::random();
    const double spinFactor = r(r.mul(static_cast<double>(spinDraw), cs_spinRandomScale) + 1.0f);
    spinX = F(r(D(spinX) * spinFactor));
    spinY = F(r(D(spinY) * spinFactor));
    spinZ = F(r(spinFactor * spinZ));

    // a nearly still piece spins up by up to 4 on its strongest axis
    if (r(r(r(D(spinX) * spinX) + r(D(spinY) * spinY)) + r(D(spinZ) * spinZ)) < cs_stillSpinSquared)
    {
        const float absY = std::fabs(spinY);
        const float absX = std::fabs(spinX);
        const float absZ = std::fabs(spinZ);
        if (absX > absY && absX > absZ)
            spinX = randomBetween(r, spinX, F(r(D(spinX) + cs_maximumSpin)));
        else if (absY > absX && absY > absZ)
            spinY = randomBetween(r, spinY, F(r(D(spinY) + cs_maximumSpin)));
        else if (absZ > absX && absZ > absY)
            spinZ = randomBetween(r, spinZ, F(r(D(spinZ) + cs_maximumSpin)));
    }
    spin = Vector(clampSymmetric(spinX, cs_maximumSpin), clampSymmetric(spinY, cs_maximumSpin), clampSymmetric(spinZ, cs_maximumSpin));

    velocity = Vector(F(r(D(shipVelocity.x) + pushX)), F(r(D(shipVelocity.y) + pushY)), F(r(D(shipVelocity.z) + pushZ)));
}

bool ShipDebrisSplit::splitShipComponent(const ShipObject &ship, Object &object, const std::vector<Plane> &planes, std::vector<Object *> *debris)
{
    const X87::Rounder r;
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();

    const Vector k = ship.getTransform_o2w().getLocalFrameK_p();
    const double speed = ship.getCurrentSpeed();
    const Vector shipVelocity(F(r(D(k.x) * speed)), F(r(D(k.y) * speed)), F(r(D(k.z) * speed)));

    const int savedBias = DynamicMeshAppearance::getDetailLevelBias();
    DynamicMeshAppearance::setDetailLevelBias(h.getShipDestroyDetailBias());             // CuiPreferences::getShipDestroyDetailBias

    const Vector shipCenter = ship.getTransform_o2w().rotateTranslate_l2p(ship.getAppearanceSphereCenter());
    const Vector objectCenter = object.getTransform_o2w().rotateTranslate_l2p(object.getAppearanceSphereCenter());
    const Vector offset(F(r(D(objectCenter.x) - shipCenter.x)), F(r(D(objectCenter.y) - shipCenter.y)), F(r(D(objectCenter.z) - shipCenter.z)));

    // the trailing damage threshold: half of the half diagonal of the object's box (half extents, (y*y + x*x) + z*z)
    const AxialBox box = object.getTangibleExtent();
    const float halfX = F(r(r(D(box.getMax().x) - box.getMin().x) * 0.5f));
    const float halfY = F(r(r(D(box.getMax().y) - box.getMin().y) * 0.5f));
    const float halfZ = F(r(D(F(r(D(box.getMax().z) - box.getMin().z))) * 0.5f));
    const float minimumTrailRadius = F(r(r(std::sqrt(r(r(r(D(halfY) * halfY) + r(D(halfX) * halfX)) + r(D(halfZ) * halfZ)))) * 0.5f));

    std::vector<DynamicDebrisObject *> pieces;
    if (!DynamicDebrisObject::splitObjectByPlanes(object, planes, pieces, minimumTrailRadius))
        return false;                                                                    // (the original leaves the detail level bias at the ship's here)

    const float lifespan = h.getShipDebrisLifespan();                                    // CuiPreferences::getShipDebrisLifespan
    for (std::vector<DynamicDebrisObject *>::const_iterator it = pieces.begin(); it != pieces.end(); ++it)
    {
        DynamicDebrisObject *const piece = *it;
        if (!piece)
            continue;
        piece->setTransform_o2w(object.getTransform_o2w());

        const AxialBox pieceBox = piece->getTangibleExtent();
        const float inverse = F(r(1.0 / 2.0));
        const Vector boxCenter(F(r(D(inverse) * F(r(D(pieceBox.getMin().x) + pieceBox.getMax().x)))),
                               F(r(D(inverse) * F(r(D(pieceBox.getMin().y) + pieceBox.getMax().y)))),
                               F(r(D(inverse) * F(r(D(pieceBox.getMin().z) + pieceBox.getMax().z)))));
        const Vector pieceCenter = rotateL2P_4361f0(r, piece->getTransform_o2w(), boxCenter);

        Vector velocity;
        Vector spin;
        computeMotion(shipVelocity, offset, pieceCenter, piece->getAppearanceSphereCenter(), object.getAppearanceSphereRadius(), velocity, spin);

        piece->setup(lifespan, velocity, spin);
        RenderWorld::addObjectNotifications(*piece);
        piece->addNotification(ClientWorld::getIntangibleNotification());
        piece->addToWorld();                                                             // Object slot 2
        piece->scheduleForAlter();                                                       // Object slot 15
        if (debris)
            debris->push_back(piece);
    }

    DynamicMeshAppearance::setDetailLevelBias(savedBias);
    return true;
}
