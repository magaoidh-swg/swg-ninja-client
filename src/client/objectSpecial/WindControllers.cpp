// WindControllers.cpp -- see WindControllers.h (clientGame).
#include "WindControllers.h"

#include "AlterResult.h"
#include "Object.h"
#include "SkeletalAppearance2.h"
#include "SpecialSupport.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    ClientWind::VelocityFunction s_velocityFunction;
    ClientWind::SkeletalVelocityFunction s_skeletalVelocityFunction;
    bool s_reportedUnbound;

    const float cms_pi = 3.1415927f;
    const float cms_half = 0.5f;
    const float cms_negativeHalf = -0.5f;

    // the wind rotated into the frame of an object: x = (wz*m20 + wy*m10) + wx*m00 ...
    Vector windInFrame(const Transform &t, const Vector &wind)
    {
        const X87::Rounder rd;
        return SpecialSupport::inverseRotate(t, wind.x, wind.y, wind.z, rd);
    }

    // pass the wind speed to the skeletal appearance of the owner: speed limited to `limit`, along the +z axis
    void applyToSkeleton(Object &owner, float speed, float limit)
    {
        using SpecialSupport::d;
        using SpecialSupport::f;
        Appearance *const appearance = owner.getAppearance();
        if (!appearance)
            return;
        SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2());      // Appearance slot 30
        if (!skeletal)
            return;
        const X87::Rounder rd;
        const float v = (limit < speed) ? limit : speed;                    // fld limit; fcomp speed; test ah,5; jnp: the limit only when limit < speed (ordered); an unordered speed passes through
        const Vector velocity(f(rd(d(Vector::unitZ.x) * v)), f(rd(d(Vector::unitZ.y) * v)), f(rd(d(Vector::unitZ.z) * v)));
        if (s_skeletalVelocityFunction)
            s_skeletalVelocityFunction(skeletal, velocity);
        else
            skeletal->setDesiredVelocity(velocity);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void ClientWind::setVelocityFunction(VelocityFunction function) { s_velocityFunction = function; }
void ClientWind::setSkeletalVelocityFunction(SkeletalVelocityFunction function) { s_skeletalVelocityFunction = function; }

Vector ClientWind::getVelocity()
{
    Vector velocity(0.0f, 0.0f, 0.0f);
    if (s_velocityFunction)
        s_velocityFunction(velocity);
    else if (!s_reportedUnbound)
    {
        s_reportedUnbound = true;
        UtilityDiag::unimplemented("ClientWind::getVelocity: the client weather wind is not reconstructed; banners and flags see no wind");
    }
    return velocity;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// BannerController

BannerController::BannerController(Object *owner, float windScale, float angleScale, float speedLimit)
: Controller(owner), m_windScale(windScale), m_angleScale(angleScale), m_speedLimit(speedLimit)
{
}

// Controller::~Controller
BannerController::~BannerController() {}

// the swing angle: -((wind.z) * windScale * angleScale), clamped to +-pi/2
float BannerController::swingAngle(const Vector &wind) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const double dot = rd(rd(rd(d(Vector::unitZ.z) * wind.z) + rd(d(Vector::unitZ.y) * wind.y)) + rd(d(Vector::unitZ.x) * wind.x));
    const float v = f(-rd(rd(dot * m_windScale) * m_angleScale));
    const float limit = f(rd(d(cms_pi) * cms_half));
    const float negativeLimit = f(rd(d(cms_pi) * cms_negativeHalf));
    const float *const smaller = (v < limit) ? &v : &limit;
    return (negativeLimit < *smaller) ? *smaller : negativeLimit;
}

// the square root of (y*y + z*z) + x*x, times the wind scale
float BannerController::windStrength(const Vector &wind) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const double sum = rd(rd(rd(d(wind.y) * wind.y) + rd(d(wind.z) * wind.z)) + rd(d(wind.x) * wind.x));
    return f(rd(rd(std::sqrt(sum)) * m_windScale));
}

float BannerController::realAlter(float)
{
    Object *const owner = getOwner();
    if (!owner)
        return AlterResult::cms_kill;
    Object *const parent = owner->isChildObject() ? owner->getAttachedTo() : nullptr;
    if (!parent)
        return AlterResult::cms_kill;

    const Vector wind = windInFrame(parent->getTransform_o2w(), ClientWind::getVelocity());
    const float angle = swingAngle(wind);
    owner->resetRotate_o2p();                    // the nine rotation floats of the transform, the rotation counter, rotationChanged(false)
    owner->pitch_o(angle);                       // pitch about x, counter, reorthonormalize every 255, rotationChanged(false) (only for a non zero angle)
    const float strength = windStrength(wind);
    applyToSkeleton(*owner, strength, m_speedLimit);
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// FlagController

FlagController::FlagController(Object *owner, float windScale, float speedLimit) : Controller(owner), m_windScale(windScale), m_speedLimit(speedLimit) {}

// Controller::~Controller
FlagController::~FlagController() {}

// fpatan(x, z) of the wind in the frame of the object
float FlagController::turnAngle(const Vector &wind) const
{
    float result;
    const float x = wind.x, z = wind.z;
    __asm
    {
        fld dword ptr [x]
        fld dword ptr [z]
        fpatan
        fstp dword ptr [result]
    }
    return result;
}

// sqrt(z*z + x*x) times the wind scale
float FlagController::windStrength(const Vector &wind) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const double sum = rd(rd(d(wind.z) * wind.z) + rd(d(wind.x) * wind.x));
    return f(rd(rd(std::sqrt(sum)) * m_windScale));
}

float FlagController::realAlter(float)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    Object *const owner = getOwner();
    if (!owner)
        return AlterResult::cms_kill;

    const X87::Rounder rd;
    const Vector wind = windInFrame(owner->getTransform_o2w(), ClientWind::getVelocity());
    const float strengthSquared = f(rd(rd(rd(d(wind.z) * wind.z) + rd(d(wind.y) * wind.y)) + rd(d(wind.x) * wind.x)));
    const float strength = windStrength(wind);
    if (0.0f < strengthSquared)
        owner->yaw_o(turnAngle(wind));           // yaw about y of the owner, counter, reorthonormalize every 255, rotationChanged(false) (a non zero angle only)
    applyToSkeleton(*owner, strength, m_speedLimit);
    return 0.0f;
}
