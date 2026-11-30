// ShipObjectDestructionSequence.cpp -- ShipObjectDestruction (see ship/ShipObjectDestruction.h): the timed destruction of a ship with a destruction
// sequence in its client data file.
#include "ShipObjectDestruction.h"

#include "AlterResult.h"
#include "Audio.h"
#include "AudioTypes.h"
#include "AxialBox.h"
#include "CameraMath.h"
#include "ClientDataFile.h"
#include "ClientDataFileParts.h"
#include "ClientEffect.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplate.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "CollisionWorld.h"
#include "DynamicMeshAppearance.h"
#include "Fatal.h"
#include "Game.h"
#include "ObjectAudioAdapter.h"
#include "Random.h"
#include "RenderWorld.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const float cs_pi = 3.1415927f;
    const float cs_twoToMinus31 = 4.656613e-10f;
    const float cs_planeOffsetScale = 3.0267983e-10f;   // a draw gives 0 .. 0.65 of the half diagonal
    const float cs_planeOffsetBase = 0.1f;
    const float cs_randomTimeScale = 2.7939678e-10f;    // a draw gives 0 .. 0.6 s
    const float cs_randomTimeBase = 0.3f;
    const float cs_minimumTime = 0.1f;
    const float cs_maximumTime = 20.0f;
    const float cs_rollRateFactor = 0.005f;
    const float cs_pitchRateFactor = 0.001f;
    const float cs_minimumPieceFactor = 0.02f;
    const float cs_trailFactor = 0.3f;
    const float cs_spinNormalFactor = 0.01f;
    const float cs_pushFactor = 0.005f;
    const float cs_explosionDelayFactor = 0.2f;
    const float cs_turnFraction = 0.05f;                // the first plane of a copied piece turns by up to pi / 20
    const float cs_lineLengthFactor = 3.0f;
    const float cs_lineTurnLow = 0.9f;
    const float cs_lineTurnHigh = 1.1f;
    const float cs_approximateMiddle = 0.34375f;        // the approximate magnitude
    const float cs_approximateSmallest = 0.25f;
    const float cs_debrisLifetime = 10.0f;              // 0x41200000
    const float cs_finaleTimer = 2.0f;                  // 0x40000000
    const float cs_firstSoundFade = 20.0f;              // 0x41a00000
    const float cs_otherSoundFade = 3.0f;               // 0x40400000
    const float cs_emptyFinaleBox = 50.0f;              // 0x42480000

    // float(pi + pi), the static initialiser (fld pi; fadd st0, st0; fstp)
    const float s_twoPi = static_cast<float>(static_cast<double>(cs_pi) + static_cast<double>(cs_pi));
    // never written in the original (zero), so the push of the pieces after a cut is zero (its random
    // draws are still made)
    const float s_pushVelocityScale = 0.0f;
    const float s_pushSpinScale = 0.0f;

    // the debug line of the last sequence explosion (set them to 0); no code
    // of this build reads them
    Vector s_debugLineStart(0.0f, 0.0f, 0.0f);
    Vector s_debugLineEnd(0.0f, 0.0f, 0.0f);
    Vector s_debugHitPoint(0.0f, 0.0f, 0.0f);

    // The leftover explosion period is the exception handler address that ClientDataFile::processBreakpoints pushes at [ebp-8] of its frame.  The
    // original's addPlane copies its never initialised default element from the caller's stack, and in the constructor that stack is where the frame of
    // processBreakpoints was: [ebp-0xc] (the saved ExceptionList, the address of the constructor's own frame record: a main thread stack address below
    // the image base 0x400000) lands in explosionTimer and [ebp-8] in explosionPeriod.  Read as floats: a positive denormal (below every frame time,
    // so the explosions of these planes play on the first frame) and 3.57e-38 (so they play again every frame).  Any stack address below 2^23 gives
    // the same behaviour; 0x0012fe00 is stored for it.
    const uint32_t cs_leftoverExplosionTimerBits = 0x0012fe00u;
    const uint32_t cs_leftoverExplosionPeriodBits = 0x0144434bu;

    float floatFromBits(uint32_t bits)
    {
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        return f;
    }

    // ---- the compiler emitted vector routines of the original ------------------------------------------------------------------------------------

    // result in st0: (z*z + x*x) + y*y
    double lengthSquared_4af240(const X87::Rounder &r, const Vector &v)
    {
        return r(r(r(D(v.z) * v.z) + r(D(v.x) * v.x)) + r(D(v.y) * v.y));
    }

    // (max - min) / 2: the half size of a box
    Vector halfSize(const X87::Rounder &r, const AxialBox &box)
    {
        const Vector &a = box.getMax();
        const Vector &b = box.getMin();
        return Vector(F(r(D(F(r(D(a.x) - b.x))) * 0.5)), F(r(D(F(r(D(a.y) - b.y))) * 0.5)), F(r(D(F(r(D(a.z) - b.z))) * 0.5)));
    }

    // (max + min) / 2: the center of a box (the sums stored to floats first)
    Vector centerOf(const X87::Rounder &r, const AxialBox &box)
    {
        const Vector &a = box.getMax();
        const Vector &b = box.getMin();
        return Vector(F(r(D(F(r(D(b.x) + a.x))) * 0.5)), F(r(D(F(r(D(b.y) + a.y))) * 0.5)), F(r(D(F(r(D(b.z) + a.z))) * 0.5)));
    }

    // the half size with x and y kept in registers until the multiply (z is stored first)
    Vector halfSize_53de00(const X87::Rounder &r, const AxialBox &box)
    {
        const Vector &a = box.getMax();
        const Vector &b = box.getMin();
        return Vector(F(r(r(D(a.x) - b.x) * 0.5)), F(r(r(D(a.y) - b.y) * 0.5)), F(r(D(F(r(D(a.z) - b.z))) * 0.5)));
    }

    // this = a: a x b
    Vector cross_435d40(const X87::Rounder &r, const Vector &a, const Vector &b)
    {
        return Vector(F(r(r(D(a.y) * b.z) - r(D(a.z) * b.y))), F(r(r(D(a.z) * b.x) - r(D(b.z) * a.x))), F(r(r(D(a.x) * b.y) - r(D(a.y) * b.x))));
    }

    // the radius test of the pieces: fsqrt of the squared length of the half size, kept in the register for the compare
    double radiusOf(const X87::Rounder &r, const AxialBox &box)
    {
        return r(std::sqrt(lengthSquared_4af240(r, halfSize(r, box))));
    }

    // the approximate magnitude of the machine code: the two smaller of |x|, |y|, |z| times 0.25 and 0.34375 plus the largest.
    // |x| and |y| are stored floats, |z| stays in the register; the swaps store and load through floats like the fstp / fld pairs.
    double approximateMagnitude(const X87::Rounder &r, double dx, double dy, double dz)
    {
        float smallest = std::fabs(F(dx));
        float middle = F(std::fabs(dy));
        double top = std::fabs(dz);
        if (middle < smallest)                                   // fld b; fcomp a; test ah, 5; jp
        {
            const float t = smallest;
            smallest = middle;
            middle = t;
        }
        if (top < D(smallest))                                   // fcom [lo]; test ah, 5; jp
        {
            const float t = F(top);
            top = D(smallest);
            smallest = t;
        }
        if (top < D(middle))                                     // fcom [mid]
        {
            const float t = F(top);
            top = D(middle);
            middle = t;
        }
        return r(r(r(D(smallest) * cs_approximateSmallest) + r(D(middle) * cs_approximateMiddle)) + top);
    }

    // a random value in [low, high): fild draw; fld high; fsub low; fmulp; fmul 2^-31; fadd low (in the register)
    double randomBetween(const X87::Rounder &r, float low, float high)
    {
        const int draw = Random::random();
        return r(r(r.mul(static_cast<double>(draw), r(D(high) - low)) * cs_twoToMinus31) + low);
    }

    // ---- the production seams ---------------------------------------------------------------------------------------------------------------------

    Object *defaultGetCamera() { return Game::getCamera(); }

    void defaultPlayEffectAt(const ClientEffectTemplate &effectTemplate, const CellProperty *cell, const Vector &position_p, const Vector &up_p, float scale)
    {
        ClientEffect *const effect = effectTemplate.createClientEffect(cell, position_p, up_p);
        if (!effect)
            return;
        effect->setUniformScale(scale);
        effect->execute();                                                                   // slot 1
        delete effect;                                                                       // slot 0 with 1
    }

    void defaultPlayEffectOn(const ClientEffectTemplate &effectTemplate, Object &object, const Transform &transform_o, float scale)
    {
        ClientEffect *const effect = effectTemplate.createClientEffect(&object, transform_o);
        if (!effect)
            return;
        effect->setUniformScale(scale);
        effect->execute();
        delete effect;
    }

    ShipObjectDestruction::Hooks &storage()
    {
        static ShipObjectDestruction::Hooks s_hooks = { &defaultGetCamera, &defaultPlayEffectAt, &defaultPlayEffectOn };
        return s_hooks;
    }

    // a new piece of a cut in the world: the transform of the object, the motion, the render / intangible
    // notifications, the world, the alter list, (for the random re-cut of alter: an infinite lifetime and a place in the sequence's list), and the client
    // effects and sounds of the object that lie on its side
    void putPieceIntoWorld(Object &object, DynamicDebrisObject &piece, const Vector &velocity, const Vector &spin, const Plane &partition,
                           std::vector<Watcher<DynamicDebrisObject> > *keepInSequence)
    {
        piece.setTransform_o2w(object.getTransform_o2w());
        piece.setup(cs_debrisLifetime, velocity, spin);
        RenderWorld::addObjectNotifications(piece);
        piece.addNotification(ClientWorld::getIntangibleNotification());
        piece.addToWorld();                                                                  // slot 2
        piece.scheduleForAlter();                                                            // slot 15
        if (keepInSequence)
        {
            piece.setInfiniteLifetime(true);
            keepInSequence->push_back(Watcher<DynamicDebrisObject>(&piece));
        }
        ClientEffectManager::transferOwnerShipOfAllClientEffects(&object, &piece, &partition, false);
        // the plane argument is pushed but not read: the sounds attached to the object now follow the piece.  The sound code knows an Object
        // through its adapter; an object without one has no attached sound.
        if (const AudioObject *const previous = ObjectAudio::findAdapter(&object))
            Audio::transferOwnershipOfSounds(*previous, ObjectAudio::adapterFor(&piece));
    }
}

ShipObjectDestruction::Hooks &ShipObjectDestruction::hooks() { return storage(); }

void ShipObjectDestruction::resetHooks()
{
    Hooks &h = storage();
    h.getCamera = &defaultGetCamera;
    h.playEffectAt = &defaultPlayEffectAt;
    h.playEffectOn = &defaultPlayEffectOn;
}

const Vector &ShipObjectDestruction::getDebugLineStart() { return s_debugLineStart; }
const Vector &ShipObjectDestruction::getDebugLineEnd() { return s_debugLineEnd; }
const Vector &ShipObjectDestruction::getDebugHitPoint() { return s_debugHitPoint; }

// ======================================================================================================================================================
// Math

// a plane through a random point within 0.1 .. 0.75 of the half diagonal around the box center, with a random normal
Plane ShipObjectDestruction::Math::randomPlane(const AxialBox &box, Vector *point_out)
{
    const X87::Rounder r;
    const Vector half = halfSize(r, box);
    const Vector center = centerOf(r, box);                                                  // (min + max) stored, then / 2
    const int draw = Random::random();
    const double factor = r(r.mul(static_cast<double>(draw), D(cs_planeOffsetScale)) + cs_planeOffsetBase);
    // (z*z + y*y) + x*x of the half size, fsqrt, times the factor
    const double length = r(std::sqrt(r(r(r(D(half.z) * half.z) + r(D(half.y) * half.y)) + r(D(half.x) * half.x))));
    const float scale = F(r(factor * length));
    const Vector u = Vector::randomUnit();
    // the x and y products stay in registers, the z product is stored
    const Vector point(F(r(D(center.x) + r(D(scale) * u.x))), F(r(D(center.y) + r(D(scale) * u.y))), F(r(D(center.z) + D(F(r(D(scale) * u.z))))));
    const Vector normal = Vector::randomUnit();
    const float d = F(-r(r(r(D(point.z) * normal.z) + r(D(point.y) * normal.y)) + r(D(point.x) * normal.x)));
    if (point_out)
        *point_out = point;
    return Plane(normal, d);
}

void ShipObjectDestruction::Math::explosionLine(const TimedPlane &timedPlane, const AxialBox &box, const Plane &plane, const Transform &object_o2w,
                                                const Transform &camera_o2w, Vector &start_o, Vector &end_o)
{
    const X87::Rounder r;
    const Vector half = halfSize(r, box);
    const float radius = F(r(std::sqrt(lengthSquared_4af240(r, half))));
    const Vector center = centerOf(r, box);
    const float length = F(r(D(radius) * cs_lineLengthFactor));
    const float progress = F(r(D(timedPlane.timeLeft) / timedPlane.timeTotal));

    // the point of the plane nearest the box center (((c.z*n.z + c.y*n.y) + c.x*n.x) + d, stored as a float)
    const Vector &n = plane.getNormal();
    const float distance = F(r(r(r(r(D(center.z) * n.z) + r(D(center.y) * n.y)) + r(D(center.x) * n.x)) + plane.getD()));
    const Vector projection(F(r(D(distance) * n.x)), F(r(D(distance) * n.y)), F(r(D(distance) * n.z)));
    const Vector point(F(r(D(center.x) - projection.x)), F(r(D(center.y) - projection.y)), F(r(D(center.z) - projection.z)));

    // a frame on the plane (K = the normal), at that point, rolled by 2 pi times the fraction of the time left
    Transform t;
    const Vector j = Vector::perpendicular(n);
    const Vector i = cross_435d40(r, j, n);
    t.setLocalFrameIJK_p(i, j, n);
    Transform::matrix_t &m = t.getMatrix();
    m[0][3] = F(r(D(point.x) + m[0][3]));
    m[1][3] = F(r(D(m[1][3]) + point.y));
    m[2][3] = F(r(D(m[2][3]) + point.z));
    t.roll_l(F(r(D(s_twoPi) * progress)));

    // the start: unit x times three radii through the frame (the three products stored)
    const float ux = F(r(D(Vector::unitX.x) * length));
    const float uy = F(r(D(Vector::unitX.y) * length));
    const float uz = F(r(D(Vector::unitX.z) * length));
    start_o = Vector(F(r(r(r(r(D(m[0][1]) * uy) + r(D(m[0][2]) * uz)) + r(D(ux) * m[0][0])) + m[0][3])),
                     F(r(r(r(r(D(m[1][0]) * ux) + r(D(m[1][1]) * uy)) + r(D(m[1][2]) * uz)) + m[1][3])),
                     F(r(r(r(r(D(m[2][0]) * ux) + r(D(m[2][1]) * uy)) + r(D(m[2][2]) * uz)) + m[2][3])));

    // the end: rolled a random 0.9 pi .. 1.1 pi further, the same products kept in registers this time
    const float low = F(r(D(cs_pi) * cs_lineTurnLow));
    const float high = F(r(D(cs_pi) * cs_lineTurnHigh));
    t.roll_l(F(randomBetween(r, low, high)));
    const double ex = r(D(Vector::unitX.x) * length);
    const double ey = r(D(Vector::unitX.y) * length);
    const double ez = r(D(Vector::unitX.z) * length);
    end_o = Vector(F(r(r(r(r(D(m[0][1]) * ey) + r(D(m[0][2]) * ez)) + r(ex * m[0][0])) + m[0][3])),
                   F(r(r(r(r(D(m[1][0]) * ex) + r(D(m[1][1]) * ey)) + r(D(m[1][2]) * ez)) + m[1][3])),
                   F(r(r(r(r(D(m[2][0]) * ex) + r(D(m[2][1]) * ey)) + r(D(m[2][2]) * ez)) + m[2][3])));

    // the line runs toward the camera: seen from the camera, a direction away from it (z < 0 in the camera's space) swaps the ends
    const Vector direction(F(r(D(end_o.x) - start_o.x)), F(r(D(end_o.y) - start_o.y)), F(r(D(end_o.z) - start_o.z)));
    const Vector direction_w = CameraMath::rotateL2P_4361f0(object_o2w, direction);
    const Vector direction_c = CameraMath::rotateP2L_571cb0(camera_o2w, direction_w);
    if (direction_c.z < 0.0f)                                                                // fcomp 0; test ah, 5; jp
    {
        const Vector swap = start_o;
        start_o = end_o;
        end_o = swap;
    }
}

// after a hit: a frame with J along the hit normal (I = normal x perpendicular, K = perpendicular) at the hit point
Transform ShipObjectDestruction::Math::hitTransform(const Vector &point_o, const Vector &normal_o)
{
    const X87::Rounder r;
    Transform t;
    const Vector k = Vector::perpendicular(normal_o);
    const Vector i = cross_435d40(r, normal_o, k);
    t.setLocalFrameIJK_p(i, normal_o, k);
    Transform::matrix_t &m = t.getMatrix();
    m[0][3] = F(r(D(point_o.x) + m[0][3]));
    m[1][3] = F(r(D(m[1][3]) + point_o.y));
    m[2][3] = F(r(D(m[2][3]) + point_o.z));
    return t;
}

// the pieces fly apart along the cut normal (in the world) by 0.005 radii per second, and spin a little about the normal on top of the spin of
// the object (the normal's y in the x spin and its x in the y spin, as the original adds them)
void ShipObjectDestruction::Math::splitMotion(const Vector &velocity, const Vector &spinRates, const Vector &planeNormal, const Vector &planeNormal_w, float radius,
                                              Vector &frontVelocity, Vector &frontSpin, Vector &backVelocity, Vector &backSpin)
{
    const X87::Rounder r;
    frontSpin = Vector(F(r(r(D(planeNormal.y) * cs_spinNormalFactor) + spinRates.x)), F(r(r(D(planeNormal.x) * cs_spinNormalFactor) + spinRates.y)), spinRates.z);

    // the x product stored before its multiply, y and z multiplied in the register and stored
    const float frontPushX = F(r(D(F(r(D(planeNormal_w.x) * radius))) * cs_pushFactor));
    const float frontPushY = F(r(r(D(planeNormal_w.y) * radius) * cs_pushFactor));
    const float frontPushZ = F(r(r(D(planeNormal_w.z) * radius) * cs_pushFactor));
    frontVelocity = Vector(F(r(D(frontPushX) + velocity.x)), F(r(D(velocity.y) + frontPushY)), F(r(D(velocity.z) + frontPushZ)));

    // the other piece spins the other way; with the negated radius the x and y products are stored before their multiply, z stays in the
    // register through the add
    backSpin = Vector(-frontSpin.x, -frontSpin.y, -frontSpin.z);
    const double negativeRadius = -D(radius);
    const float backPushY = F(r(D(F(r(D(planeNormal_w.y) * negativeRadius))) * cs_pushFactor));
    const float backPushX = F(r(D(F(r(D(planeNormal_w.x) * negativeRadius))) * cs_pushFactor));
    const double backPushZ = r(r(D(planeNormal_w.z) * negativeRadius) * cs_pushFactor);
    backVelocity = Vector(F(r(D(backPushX) + velocity.x)), F(r(D(velocity.y) + backPushY)), F(r(backPushZ + velocity.z)));
}

// the middle of the two piece centers (z summed in the register)
Vector ShipObjectDestruction::Math::splitCenter(const AxialBox &frontBox, const AxialBox &backBox)
{
    const X87::Rounder r;
    const Vector a = centerOf(r, frontBox);
    const Vector b = centerOf(r, backBox);
    const float sumY = F(r(D(a.y) + b.y));
    const float sumX = F(r(D(a.x) + b.x));
    const double sumZ = r(D(a.z) + b.z);
    return Vector(F(r(D(sumX) * 0.5f)), F(r(D(sumY) * 0.5f)), F(r(sumZ * 0.5f)));
}

float ShipObjectDestruction::Math::boxRadius(const AxialBox &box)
{
    const X87::Rounder r;
    return F(radiusOf(r, box));
}

const ClientEffectTemplate *ShipObjectDestruction::getRandomSequenceExplosion(const DestructionSequence *sequence, float radius, float &scale)
{
    if (!sequence)
        return 0;
    const std::vector<DestructionSequence::ClientEffectData> &explosions = sequence->getSequenceExplosions();
    if (explosions.empty())
        return 0;
    const int count = static_cast<int>(explosions.size());
    const int index = Random::random() % count;                                              // cdq; idiv
    const DestructionSequence::ClientEffectData &data = explosions[static_cast<size_t>(index)];
    const X87::Rounder r;
    if (data.m_nominalSize > 0.0f)                                                           // fcomp 0; test ah, 0x41; jne
        scale = F(r(D(radius) / data.m_nominalSize));
    else
        scale = 1.0f;
    return data.m_clientEffectTemplate;
}

// ======================================================================================================================================================
// TimedPlane

// the next explosion after the time left fraction of the period, plus a random delay that also delays the cut.  The period of the planes the
// constructor adds is ~3.6e-38 (see cs_leftoverExplosionPeriodBits): the product is below the float range, where the x87 register keeps its exponent and only
// the store denormalises (Rounder::full)
void ShipObjectDestruction::TimedPlane::resetExplosionTimer(float minimumDelay, float maximumDelay)
{
    const X87::Rounder r;
    explosionTimer = F(r.full(r.full(D(timeLeft) / timeTotal) * explosionPeriod));
    if (maximumDelay > minimumDelay)                                                         // fld max; fcomp min; test ah, 0x41; jne
    {
        const double delay = randomBetween(r, minimumDelay, maximumDelay);
        explosionTimer = F(r.full(delay + explosionTimer));
        timeLeft = F(r.full(delay + timeLeft));
    }
}

bool ShipObjectDestruction::TimedPlane::playSequenceExplosions(Object &object)
{
    const int count = object.getNumberOfChildObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const child = object.getChildObject(i);
        if (!child)
            continue;
        Plane childPlane = plane;
        childPlane.transform_p2l(child->getTransform_o2p());
        static_cast<void>(playSequenceExplosion(*child, childPlane));
    }
    static_cast<void>(playSequenceExplosion(object, plane));
    resetExplosionTimer(0.0f, 0.0f);
    return true;
}

// one explosion where a line across the object (see Math::explosionLine) hits its appearance, the explosion's size from the object's sphere
bool ShipObjectDestruction::TimedPlane::playSequenceExplosion(Object &object, const Plane &objectPlane)
{
    Object *const camera = hooks().getCamera();
    if (!camera)
        return false;
    const Appearance *const appearance = object.getAppearance();                             // +0x28
    if (!appearance)
        return false;

    Vector start_o;
    Vector end_o;
    Math::explosionLine(*this, object.getTangibleExtent(), objectPlane, object.getTransform_o2w(), camera->getTransform_o2w(), start_o, end_o);
    const Transform &o2p = object.getTransform_o2p();                                        // +0x50
    s_debugLineStart = CameraMath::rotateTranslateL2P_53dda0(o2p, start_o);
    s_debugLineEnd = CameraMath::rotateTranslateL2P_53dda0(o2p, end_o);

    CollisionInfo info;
    const CollideParameters parameters(0, 0);                                                // CollideParameters::cms_default
    if (appearance->collide(start_o, end_o, &parameters, &info))                             // Appearance slot 3
    {
        s_debugHitPoint = CameraMath::rotateTranslateL2P_53dda0(o2p, info.m_point);
        const Transform transform = Math::hitTransform(info.m_point, info.m_normal);
        const float radius = object.getAppearanceSphereRadius();
        float scale = 1.0f;
        const ClientEffectTemplate *const effectTemplate = owner->getRandomSequenceExplosion(radius, scale);
        if (effectTemplate)
            hooks().playEffectOn(*effectTemplate, object, transform, scale);
    }
    return true;
}

// ======================================================================================================================================================
// DestructionPiece

ShipObjectDestruction::DestructionPiece::DestructionPiece(ShipObjectDestruction *owner, Object *object) :
    m_object(object),
    m_planes(),
    m_owner(owner)
{
}

ShipObjectDestruction::DestructionPiece::~DestructionPiece()
{
}

void ShipObjectDestruction::DestructionPiece::addPlane(const Plane &plane, float time, float leftoverExplosionTimer, float leftoverExplosionPeriod)
{
    TimedPlane element;
    element.plane = Plane();                                                                 // normal Vector::unitZ, d 0
    element.timeLeft = 0.0f;
    element.timeTotal = 0.0f;
    element.explosionTimer = leftoverExplosionTimer;
    element.explosionPeriod = leftoverExplosionPeriod;
    element.owner = 0;
    m_planes.push_back(element);                                                             // resize(size + 1, element)

    // fcom 0.1; test ah, 5; jp: below 0.1 takes 0.1; fcom 20; test ah, 0x41; jne: above 20 takes 20 (an unordered time is kept)
    float clamped = time;
    if (time < cs_minimumTime)
        clamped = cs_minimumTime;
    else if (time > cs_maximumTime)
        clamped = cs_maximumTime;
    TimedPlane &last = m_planes.back();
    last.plane = plane;
    last.timeTotal = clamped;
    last.timeLeft = clamped;
    last.owner = m_owner;
}

void ShipObjectDestruction::DestructionPiece::copyPlanes(const DestructionPiece &source, unsigned int startIndex)
{
    m_planes.clear();
    const unsigned int count = static_cast<unsigned int>(source.m_planes.size());
    if (count <= startIndex)
        return;

    const X87::Rounder r;
    const AxialBox box = getObject()->getTangibleExtent();                                   // the original reads the object without a test
    const float radius = F(r(std::sqrt(lengthSquared_4af240(r, halfSize_53de00(r, box)))));
    const Vector center = centerOf(r, box);
    m_planes.reserve(count - startIndex);
    m_planes.insert(m_planes.end(), source.m_planes.begin() + static_cast<std::ptrdiff_t>(startIndex), source.m_planes.end());

    // the explosions come faster on a smaller piece: the period is the total time over the piece's radius (when the radius is above 1), and the first one
    // waits up to a fifth of the total time
    for (std::vector<TimedPlane>::iterator it = m_planes.begin(); it != m_planes.end(); ++it)
    {
        if (getObject() != 0)
        {
            const double size = r(D(1.0f) * radius);
            if (size > 1.0)                                                                  // fcom 1; test ah, 0x41; jne
                it->explosionPeriod = F(r(D(it->timeTotal) / size));
        }
        it->resetExplosionTimer(0.0f, F(r(D(it->timeTotal) * cs_explosionDelayFactor)));
    }

    // the planes the piece lies wholly behind of (its center more than its radius on the front side) are dropped
    while (!m_planes.empty())
    {
        TimedPlane &first = m_planes.front();
        const Vector &n = first.plane.getNormal();
        const double distance = r(r(r(r(D(center.y) * n.y) + r(D(center.z) * n.z)) + r(D(center.x) * n.x)) + first.plane.getD());
        if (!(distance > D(radius)))                                                         // fcomp radius; test ah, 0x41; jne
        {
            // the first plane that cuts the piece is turned by up to pi / 20 in pitch and yaw about its point nearest the origin
            const float negativeD = -first.plane.getD();
            const Vector point(F(r(D(negativeD) * n.x)), F(r(D(negativeD) * n.y)), F(r(D(negativeD) * n.z)));
            Transform t;
            const Vector j = Vector::perpendicular(n);
            const Vector i = cross_435d40(r, j, n);
            t.setLocalFrameIJK_p(i, j, n);
            const Vector offset = CameraMath::rotateL2P_4361f0(t, point);
            Transform::matrix_t &m = t.getMatrix();
            m[0][3] = F(r(D(m[0][3]) + offset.x));
            m[1][3] = F(r(D(m[1][3]) + offset.y));
            m[2][3] = F(r(D(m[2][3]) + offset.z));
            const float limit = F(r(D(cs_pi) * cs_turnFraction));
            const float negativeLimit = -limit;
            t.pitch_l(F(randomBetween(r, negativeLimit, limit)));
            t.yaw_l(F(randomBetween(r, negativeLimit, limit)));
            const Vector normal = t.getLocalFrameK_p();
            const float d = F(-r(r(r(D(point.x) * normal.x) + r(D(point.z) * normal.z)) + r(D(point.y) * normal.y)));
            first.plane = Plane(normal, d);
            return;
        }
        m_planes.erase(m_planes.begin());                                                    // the rest moves up
    }
}

bool ShipObjectDestruction::DestructionPiece::update(float elapsedTime, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float rollRate, float pitchRate)
{
    front = 0;
    back = 0;
    Object *const object = getObject();
    if (!object)
        return false;
    if (m_planes.empty())
        return false;
    const X87::Rounder r;
    TimedPlane &first = m_planes.front();
    const double explosion = r(D(first.explosionTimer) - elapsedTime);                       // fst: the register keeps the difference
    first.explosionTimer = F(explosion);
    const double time = r(D(first.timeLeft) - elapsedTime);
    first.timeLeft = F(time);
    if (time <= 0.0)                                                                         // fcomp 0; test ah, 0x41; jp
    {
        if (!split(*object, first.plane, front, back, rollRate, pitchRate))
            Warning("ShipObjectDestruction failed to split object");
        return false;
    }
    if (explosion <= 0.0 && ShipObjectDestruction::getPlaySequenceExplosion())
        static_cast<void>(first.playSequenceExplosions(*object));
    return true;
}

bool ShipObjectDestruction::DestructionPiece::split(Object &object, const Plane &plane, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float rollRate,
                                                    float pitchRate)
{
    front = 0;
    back = 0;
    // the motion the pieces start from: a piece's own, a ship's (its K axis times its speed, the sequence's roll and pitch rates), else at rest
    Vector velocity(0.0f, 0.0f, 0.0f);
    Vector spin(0.0f, 0.0f, 0.0f);
    const X87::Rounder r;
    if (DynamicDebrisObject *const debris = dynamic_cast<DynamicDebrisObject *>(&object))
    {
        velocity = debris->getVelocity();
        spin = debris->getSpinRates();
    }
    else
    {
        ClientObject *const clientObject = object.asClientObject();
        ShipObject *const ship = clientObject ? clientObject->asShipObject() : 0;           // RTTI Object -> ShipObject
        if (ship)
        {
            const Vector k = ship->getTransform_o2w().getLocalFrameK_p();
            const float speed = ship->getCurrentSpeed();
            velocity = Vector(F(r(D(k.x) * speed)), F(r(D(k.y) * speed)), F(r(D(k.z) * speed)));
        }
        spin = Vector(pitchRate, 0.0f, rollRate);
    }

    const float radius = Math::boxRadius(getObject()->getTangibleExtent());                  // the piece's half diagonal (stored)
    const int savedBias = DynamicMeshAppearance::getDetailLevelBias();
    DynamicMeshAppearance::setDetailLevelBias(ShipObjectExternals::hooks().getCapshipDestroyDetailBias());   // CuiPreferences

    DynamicDebrisObject *frontPiece = 0;
    DynamicDebrisObject *backPiece = 0;
    if (!DynamicDebrisObject::splitObject(object, plane, frontPiece, backPiece, F(r(D(m_owner->getRadius()) * cs_trailFactor))))
        return false;                                                                        // (the original leaves the detail level bias at the capital ship's)
    front = frontPiece;
    back = backPiece;

    const Vector normal_w = CameraMath::rotateL2P_4361f0(object.getTransform_o2w(), plane.getNormal());
    Vector frontVelocity, frontSpin, backVelocity, backSpin;
    Math::splitMotion(velocity, spin, plane.getNormal(), normal_w, radius, frontVelocity, frontSpin, backVelocity, backSpin);
    if (frontPiece)
        putPieceIntoWorld(object, *frontPiece, frontVelocity, frontSpin, plane, 0);
    if (backPiece)
    {
        const Plane negated(Vector(-plane.getNormal().x, -plane.getNormal().y, -plane.getNormal().z), -plane.getD());
        putPieceIntoWorld(object, *backPiece, backVelocity, backSpin, negated, 0);
    }
    DynamicMeshAppearance::setDetailLevelBias(savedBias);

    // the split explosion between the two pieces (one piece alone stands for both)
    if (!frontPiece && !backPiece)
        return true;
    if (!backPiece)
        backPiece = frontPiece;
    else if (!frontPiece)
        frontPiece = backPiece;
    if (!ShipObjectDestruction::getShowSplitExplosion())
        return true;
    const Vector center = Math::splitCenter(frontPiece->getTangibleExtent(), backPiece->getTangibleExtent());
    const DestructionSequence *const sequence = m_owner->getDestructionSequence();
    if (!sequence)
        return true;
    const DestructionSequence::ClientEffectData &effect = sequence->getClientEffectDataSplit();
    if (!effect.m_clientEffectTemplate)
        return true;
    float scale = 1.0f;
    if (effect.m_nominalSize > 0.0f)
        scale = F(r(D(radius) / effect.m_nominalSize));
    const Vector position = CameraMath::rotateTranslateL2P_53dda0(frontPiece->getTransform_o2p(), center);
    hooks().playEffectAt(*effect.m_clientEffectTemplate, m_owner->getParentCell(), position, normal_w, scale);
    return true;
}

// ======================================================================================================================================================
// ShipObjectDestruction

ShipObjectDestruction::ShipObjectDestruction(ShipObject &ship, float /*severity: pushed, not read*/) :
    Object(),
    m_ship(&ship),
    m_pieces(),
    m_minimumPieceRadius(0.0f),
    m_ambientSounds(),
    m_debris(),
    m_finaleTimer(cs_finaleTimer),
    m_radius(0.0f),
    m_center(0.0f, 0.0f, 0.0f),
    m_rollRate(0.0f),
    m_pitchRate(0.0f),
    m_clientDataFile(0)
{
    const X87::Rounder r;
    m_rollRate = F(r(D(cs_pi) * cs_rollRateFactor));
    m_pitchRate = F(r(D(cs_pi) * cs_pitchRateFactor));
    m_clientDataFile = ship.getClientData();
    if (m_clientDataFile)
        m_clientDataFile->addReference();                                                    // slot 1

    // the hull turns away from the camera: roll the other way when the camera is on the ship's +x side, pitch the other way when it is behind
    if (Object *const camera = hooks().getCamera())
    {
        const Vector camera_s = CameraMath::rotateTranslateP2L_429520(ship.getTransform_o2w(), camera->getTransform_o2w().getPosition_p());
        if (camera_s.x > 0.0f)                                                               // fcomp 0; test ah, 0x41; jne
            m_rollRate = -m_rollRate;
        if (camera_s.z < 0.0f)                                                               // fcomp 0; test ah, 5; jp
            m_pitchRate = -m_pitchRate;
    }

    const AxialBox box = ship.getTangibleExtent();
    CollisionWorld::removeObject(&ship);
    m_center = centerOf(r, box);
    const double radius = r(std::sqrt(lengthSquared_4af240(r, halfSize(r, box))));
    m_radius = F(radius);
    m_minimumPieceRadius = F(r(radius * cs_minimumPieceFactor));

    DestructionPiece *const piece = new DestructionPiece(this, &ship);                       // operator new 0x18
    m_pieces.push_back(piece);
    RenderWorld::addObjectNotifications(*this);
    addNotification(ClientWorld::getIntangibleNotification());
    addToWorld();
    scheduleForAlter();

    const DestructionSequence *const sequence = getDestructionSequence();
    if (sequence)
        sequence->applyChildObjects(*m_ship.getPointer());

    if (getRandomizePlanes())
    {
        // ten random planes, each after 0.3 .. 0.9 s.  In the original the never initialised part of addPlane's element is the frame of the random plane
        // function there (addPlane's [ebp-0x14] / [ebp-0x10] are the random plane function's [ebp-0x10] / [ebp-0xc]: both are called with the constructor's
        // esp after the time is pushed): its second Vector::randomUnit wrote the normal to [ebp-0x18 .. ebp-0x10] and the random point was stored to
        // [ebp-0xc .. ebp-4], so explosionTimer = normal.z and explosionPeriod = point.x.
        for (int i = 0; i < 10; ++i)
        {
            const int draw = Random::random();
            const float time = F(r(r.mul(static_cast<double>(draw), D(cs_randomTimeScale)) + cs_randomTimeBase));
            Vector point;
            const Plane plane = Math::randomPlane(ship.getTangibleExtent(), &point);
            piece->addPlane(plane, time, plane.getNormal().z, point.x);
        }
        return;
    }
    if (!sequence)
        return;

    // the ambient sounds at the ship (a sound without its template keeps an empty id); alter moves them around the ship
    const Vector position = ship.getTransform_o2w().getPosition_p();
    const std::vector<DestructionSequence::AmbientSoundData> &ambientSounds = sequence->getAmbientSounds();
    for (std::vector<DestructionSequence::AmbientSoundData>::const_iterator it = ambientSounds.begin(); it != ambientSounds.end(); ++it)
    {
        if (it->m_soundTemplate == 0)
            m_ambientSounds.push_back(SoundId());
        else
            m_ambientSounds.push_back(Audio::playSound(it->m_soundTemplateName.c_str(), position, static_cast<const AudioCell *>(nullptr)));
    }

    // the breakpoint planes of the sequence, every one of them (probability + 1), the first after half the sequence time, each further one after half
    // of the time before it
    const std::vector<Breakpoint> &breakpoints = sequence->getBreakpoints();
    if (!m_clientDataFile)
        return;
    std::vector<Plane> planes;
    if (!m_clientDataFile->processBreakpoints(ship, breakpoints, 1.0f, planes))
        return;
    if (planes.empty())
    {
        Warning("ShipObjectDestruction found no planes to split with");
        return;
    }
    const float length = sequence->getSequenceTimeLength();
    float fraction = 0.5f;
    for (std::vector<Plane>::const_iterator it = planes.begin(); it != planes.end(); ++it)
    {
        piece->addPlane(*it, F(r(D(fraction) * length)), floatFromBits(cs_leftoverExplosionTimerBits), floatFromBits(cs_leftoverExplosionPeriodBits));
        fraction = F(r(D(fraction) * 0.5f));
    }
}

ShipObjectDestruction::~ShipObjectDestruction()
{
    for (std::vector<SoundId>::const_iterator it = m_ambientSounds.begin(); it != m_ambientSounds.end(); ++it)
        Audio::stopSound(*it, it == m_ambientSounds.begin() ? cs_firstSoundFade : cs_otherSoundFade);
    for (std::vector<DestructionPiece *>::iterator it = m_pieces.begin(); it != m_pieces.end(); ++it)
        delete *it;
    m_pieces.clear();
    if (m_clientDataFile)
    {
        m_clientDataFile->releaseReference();                                                // slot 2
        m_clientDataFile = 0;
    }
}

const DestructionSequence *ShipObjectDestruction::getDestructionSequence() const
{
    return m_clientDataFile ? m_clientDataFile->getDestructionSequence() : 0;
}

const ClientEffectTemplate *ShipObjectDestruction::getRandomSequenceExplosion(float radius, float &scale) const
{
    return getRandomSequenceExplosion(getDestructionSequence(), radius, scale);
}

int ShipObjectDestruction::getNumberOfAmbientSounds() const
{
    return static_cast<int>(m_ambientSounds.size());
}

// after a cut every piece that is a DynamicDebrisObject is pushed away from the cut object's center (more for a near and small piece) and
// spun up.  Both scales are zero in this build, so the motion stays; one Vector::randomUnit is drawn per piece.
void ShipObjectDestruction::pushPieces(Object &splitObject)
{
    const X87::Rounder r;
    const AxialBox box = splitObject.getTangibleExtent();
    const Vector center_w = CameraMath::rotateTranslateL2P_53dda0(splitObject.getTransform_o2w(), centerOf(r, box));
    const double radiusExtended = r(std::sqrt(lengthSquared_4af240(r, halfSize(r, box))));
    const float radius = F(radiusExtended);
    if (!(radiusExtended > 0.0))                                                             // fcomp 0; test ah, 0x41; jne
        return;
    for (size_t i = 0; i < m_pieces.size(); ++i)
    {
        Object *const object = m_pieces[i]->getObject();
        DynamicDebrisObject *const debris = dynamic_cast<DynamicDebrisObject *>(object);
        if (!debris)
            continue;
        const AxialBox pieceBox = object->getTangibleExtent();
        const Vector pieceCenter_w = CameraMath::rotateTranslateL2P_53dda0(object->getTransform_o2w(), centerOf(r, pieceBox));
        const double pieceRadiusExtended = r(std::sqrt(lengthSquared_4af240(r, halfSize(r, pieceBox))));
        const float pieceRadius = F(pieceRadiusExtended);
        if (!(pieceRadiusExtended > 0.0))
            continue;
        const double dx = r(D(pieceCenter_w.x) - center_w.x);
        const double dy = r(D(pieceCenter_w.y) - center_w.y);
        const double dz = r(D(pieceCenter_w.z) - center_w.z);
        const double gap = r(approximateMagnitude(r, dx, dy, dz) - pieceRadius);
        float nearness = 1.0f;
        if (gap > D(radius))                                                                 // fcom radius; test ah, 0x41; jne
            nearness = F(r(D(radius) / gap));
        Vector direction(F(dx), F(dy), F(dz));
        if (!direction.approximateNormalize())
            continue;
        const float strength = F(r(r(r(D(nearness) * nearness) * radius) / pieceRadius));
        const double push = r(D(s_pushVelocityScale) * strength);
        const Vector pushVelocity(F(r(D(direction.x) * push)), F(r(D(direction.y) * push)), F(r(D(direction.z) * push)));
        const Vector &velocity = debris->getVelocity();
        debris->setVelocity(Vector(F(r(D(pushVelocity.x) + velocity.x)), F(r(D(pushVelocity.y) + velocity.y)), F(r(D(pushVelocity.z) + velocity.z))));
        const float spinAmount = F(r(r(D(cs_pi) * strength) * s_pushSpinScale));
        const Vector u = Vector::randomUnit();
        const Vector spinAdd(F(r(D(spinAmount) * u.x)), F(r(D(spinAmount) * u.y)), F(r(D(spinAmount) * u.z)));
        const Vector &spin = debris->getSpinRates();
        debris->setSpinRates(Vector(F(r(D(spinAdd.x) + spin.x)), F(r(D(spinAdd.y) + spin.y)), F(r(D(spinAdd.z) + spin.z))));
    }
}

float ShipObjectDestruction::alter(float elapsedTime)
{
    const X87::Rounder r;

    // the hull rolls and pitches away from the camera and this object follows it
    if (ShipObject *const ship = m_ship.getPointer())
    {
        // fst; fcomp 0; test ah, 0x44; jnp: an angle of 0 is skipped (Object::roll_o / pitch_o: the same test on the stored float, the count of rotations
        // and the reorthonormalisation every 255 of them, rotationChanged(false))
        ship->roll_o(F(r(D(elapsedTime) * m_rollRate)));
        ship->pitch_o(F(r(D(elapsedTime) * m_pitchRate)));
        setTransform_o2p(ship->getTransform_o2p());                                          // the 12 floats, positionAndRotationChanged(false, old position)
    }

    // the ambient sounds sit on the line from the center to the camera, at most a radius away
    if (Object *const camera = hooks().getCamera())
    {
        const Vector center_w = CameraMath::rotateTranslateL2P_53dda0(getTransform_o2w(), m_center);
        const Vector position = getTransform_o2w().getPosition_p();
        // (the original adds the position to the already translated center once more)
        const Vector anchor(F(r(D(center_w.x) + position.x)), F(r(D(center_w.y) + position.y)), F(r(D(center_w.z) + position.z)));
        const Vector cameraPosition = camera->getTransform_o2w().getPosition_p();
        const double dz = r(D(cameraPosition.z) - anchor.z);
        const double dy = r(D(cameraPosition.y) - anchor.y);
        const double dx = r(D(cameraPosition.x) - anchor.x);
        Vector direction(F(dx), F(dy), F(dz));
        const float distance = F(approximateMagnitude(r, dx, dy, dz));
        if (direction.approximateNormalize())
        {
            const DestructionSequence *const sequence = getDestructionSequence();
            if (sequence)
            {
                const std::vector<DestructionSequence::AmbientSoundData> &ambientSounds = sequence->getAmbientSounds();
                if (ambientSounds.size() == m_ambientSounds.size() && !m_ambientSounds.empty())
                {
                    for (size_t i = 0; i < m_ambientSounds.size(); ++i)
                    {
                        const float reach = (m_radius < distance) ? m_radius : distance;    // fcomp; test ah, 5; jnp
                        const double offset = r(D(ambientSounds[i].m_distanceFactor) * reach);
                        const float offsetZ = F(r(D(direction.z) * offset));
                        const float offsetY = F(r(D(direction.y) * offset));
                        const float offsetX = F(r(offset * direction.x));
                        Audio::setSoundPosition_w(m_ambientSounds[i], Vector(F(r(D(offsetX) + anchor.x)), F(r(D(offsetY) + anchor.y)), F(r(D(offsetZ) + anchor.z))));
                    }
                }
            }
        }
    }

    // the pieces count their planes down; a cut piece leaves the list, its pieces with planes left after the first come back at the end
    std::vector<DestructionPiece *> newPieces;
    size_t index = 0;
    while (index < m_pieces.size())
    {
        DestructionPiece *const piece = m_pieces[index];
        DynamicDebrisObject *front = 0;
        DynamicDebrisObject *back = 0;
        Object *const object = piece->getObject();
        if (!object)
        {
            m_pieces.erase(m_pieces.begin() + static_cast<std::ptrdiff_t>(index));
            delete piece;
            continue;
        }
        if (piece->update(elapsedTime, front, back, m_rollRate, m_pitchRate))
        {
            ++index;
            continue;
        }

        pushPieces(*object);
        if (front)
        {
            front->setInfiniteLifetime(true);
            m_debris.push_back(Watcher<DynamicDebrisObject>(front));
        }
        if (back)
        {
            back->setInfiniteLifetime(true);
            m_debris.push_back(Watcher<DynamicDebrisObject>(back));
        }
        if (piece->getNumberOfPlanes() > 1)
        {
            DynamicDebrisObject *const sides[2] = { front, back };
            for (int side = 0; side < 2; ++side)
            {
                if (!sides[side])
                    continue;
                if (radiusOf(r, sides[side]->getTangibleExtent()) > D(m_minimumPieceRadius))   // fcomp; test ah, 0x41; jne
                {
                    DestructionPiece *const next = new DestructionPiece(this, sides[side]);
                    next->copyPlanes(*piece, 1);
                    newPieces.push_back(next);
                }
            }
        }
        m_pieces.erase(m_pieces.begin() + static_cast<std::ptrdiff_t>(index));
        ShipObject *const ship = m_ship.getPointer();
        if (ship != object)
            object->kill();                                                                  // slot 6
        else if (ship->isShipKillableByDestructionSequence())
            object->kill();
        else
            ship->hideShipPostDestruction();
        delete piece;
    }
    if (!newPieces.empty())
        m_pieces.insert(m_pieces.end(), newPieces.begin(), newPieces.end());

    if (!m_pieces.empty())
        return 0.0f;

    // every plane is cut: the big pieces are cut once more at random, one per frame (which also slows the finale timer to half speed)
    m_finaleTimer = F(r(D(m_finaleTimer) - elapsedTime));
    for (size_t i = 0; i < m_debris.size(); ++i)
    {
        DynamicDebrisObject *const object = m_debris[i].getPointer();
        if (!object || object->getKill() || !object->getInfiniteLifetime())
            continue;
        if (!(radiusOf(r, object->getTangibleExtent()) > D(m_minimumPieceRadius)))
            continue;
        const Plane plane = Math::randomPlane(object->getTangibleExtent());
        DynamicDebrisObject *front = 0;
        DynamicDebrisObject *back = 0;
        if (!DynamicDebrisObject::splitObject(*object, plane, front, back, F(r(D(cs_trailFactor) * m_radius))))
            continue;
        DynamicDebrisObject *const sides[2] = { front, back };
        for (int side = 0; side < 2; ++side)
        {
            DynamicDebrisObject *const newPiece = sides[side];
            if (!newPiece)
                continue;
            putPieceIntoWorld(*object, *newPiece, object->getVelocity(), object->getSpinRates(), plane, &m_debris);   // both sides with the same plane here
        }
        object->kill();
        m_finaleTimer = F(r(r(D(elapsedTime) * 0.5f) + m_finaleTimer));
        break;
    }
    if (!(m_finaleTimer <= 0.0f))                                                            // fcomp 0; test ah, 0x41; jp
        return 0.0f;

    // the finale: every piece flies off (faster the smaller it is, up to the sequence's radius), with the split effect, and counts its lifetime down;
    // the finale effect plays over the box of their centers (50 m around the origin of the world without pieces)
    const DestructionSequence *const sequence = getDestructionSequence();
    if (!sequence)
        return AlterResult::cms_kill;
    const DestructionSequence::ClientEffectData &finale = sequence->getClientEffectDataFinale();
    if (!finale.m_clientEffectTemplate)
        return AlterResult::cms_kill;
    AxialBox box;
    if (m_debris.empty())
    {
        box.setMin(Vector(-cs_emptyFinaleBox, -cs_emptyFinaleBox, -cs_emptyFinaleBox));
        box.setMax(Vector(cs_emptyFinaleBox, cs_emptyFinaleBox, cs_emptyFinaleBox));
    }
    else
    {
        for (size_t i = 0; i < m_debris.size(); ++i)
        {
            DynamicDebrisObject *const object = m_debris[i].getPointer();
            if (!object)
                continue;
            if (!object->getKill() && object->getInfiniteLifetime())
            {
                const AxialBox pieceBox = object->getTangibleExtent();
                const Vector center_w = CameraMath::rotateTranslateL2P_53dda0(object->getTransform_o2w(), centerOf(r, pieceBox));
                const Vector half = halfSize(r, pieceBox);
                // (x*x + z*z) + y*y
                const float pieceRadius = F(r(std::sqrt(r(r(r(D(half.x) * half.x) + r(D(half.z) * half.z)) + r(D(half.y) * half.y)))));
                box.add(center_w);
                float speed = m_radius;
                const double limit = r(D(m_minimumPieceRadius) + m_minimumPieceRadius);
                if (D(pieceRadius) > limit)                                                  // fcomp st1; test ah, 0x41; jne
                    speed = F(r(r(limit / pieceRadius) * m_radius));
                const Vector u = Vector::randomUnit();
                const Vector spinAdd(F(r(D(u.x) * cs_pi)), F(r(D(u.y) * cs_pi)), F(r(D(u.z) * cs_pi)));
                const Vector &spin = object->getSpinRates();
                const Vector newSpin(F(r(D(spinAdd.x) + spin.x)), F(r(D(spinAdd.y) + spin.y)), F(r(D(spinAdd.z) + spin.z)));
                const Vector push(F(r(D(u.x) * speed)), F(r(D(u.y) * speed)), F(r(D(u.z) * speed)));
                const Vector &velocity = object->getVelocity();
                const Vector newVelocity(F(r(D(push.x) + velocity.x)), F(r(D(push.y) + velocity.y)), F(r(D(push.z) + velocity.z)));
                object->setup(cs_debrisLifetime, newVelocity, newSpin);
                object->setInfiniteLifetime(false);
                const DestructionSequence::ClientEffectData &split = sequence->getClientEffectDataSplit();
                if (split.m_clientEffectTemplate)
                {
                    float scale = 1.0f;
                    if (split.m_nominalSize > 0.0f)
                    {
                        const Vector h = halfSize(r, pieceBox);
                        // (z*z + y*y) + x*x
                        scale = F(r(r(std::sqrt(r(r(r(D(h.z) * h.z) + r(D(h.y) * h.y)) + r(D(h.x) * h.x)))) / split.m_nominalSize));
                    }
                    hooks().playEffectAt(*split.m_clientEffectTemplate, getParentCell(), center_w, object->getTransform_o2w().getLocalFrameJ_p(), scale);
                }
            }
            m_debris[i] = 0;
        }
        m_debris.clear();                                                                    // the destructors
    }
    float scale = 1.0f;
    if (finale.m_nominalSize > 0.0f)
    {
        const Vector h = halfSize(r, box);
        // (y*y + z*z) + x*x
        scale = F(r(r(std::sqrt(r(r(r(D(h.y) * h.y) + r(D(h.z) * h.z)) + r(D(h.x) * h.x)))) / finale.m_nominalSize));
    }
    const double sumX = r(D(box.getMin().x) + box.getMax().x);
    const double sumY = r(D(box.getMin().y) + box.getMax().y);
    const float sumZ = F(r(D(box.getMin().z) + box.getMax().z));
    const Vector center(F(r(sumX * 0.5f)), F(r(sumY * 0.5f)), F(r(D(sumZ) * 0.5f)));
    hooks().playEffectAt(*finale.m_clientEffectTemplate, getParentCell(), center, getTransform_o2w().getLocalFrameJ_p(), scale);
    return AlterResult::cms_kill;
}
