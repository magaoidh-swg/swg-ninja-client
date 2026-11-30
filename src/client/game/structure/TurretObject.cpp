// TurretObject.cpp -- see TurretObject.h.
#include "TurretObject.h"

#include "AlterResult.h"
#include "ClientWeaponObjectTemplate.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "InstallTimer.h"
#include "ObjectExternals.h"
#include "Vector.h"

#include <cmath>

namespace
{
    Object *defaultCreateProjectile(const ClientWeaponObjectTemplate &, bool, bool)
    {
        ObjectExternals::unimplemented("ClientWeaponObjectTemplate::createProjectile: the turret creates no projectile");
        return 0;
    }
    void defaultSetExpirationTime(Object &, float) {}
    void defaultSetFacing(Object &, CellProperty *, const Vector &, const Vector &) {}
    void defaultSetSpeed(Object &, float) {}
    void defaultSetTarget(Object &, const Object *) {}

    // clamp(min, value, max) as inlines it: result = min; if (min <= value) { result = value; if (max < value) result = max; } -- a NaN value gives min
    float clampToLimit(float minimum, float value, float maximum)
    {
        if (!(minimum <= value))
            return minimum;
        if (maximum < value)
            return maximum;
        return value;
    }

    // Vector::theta / phi as inlines them: fpatan(x, z) and fpatan(-y, fsqrt(x * x + z * z)).  The x87 arctangent is evaluated beyond float precision
    // and rounded once, which the double atan2 rounded to float reproduces far more closely than atan2f (the float overloads Vector::theta / phi use).  The
    // squares and the root stay float: the game runs the FPU at 24 bit precision (PC_24), where each of them is rounded to float.
    float x87Theta(const Vector &v) { return static_cast<float>(std::atan2(static_cast<double>(v.x), static_cast<double>(v.z))); }
    float x87Phi(const Vector &v)
    {
        const float horizontal = std::sqrt(v.x * v.x + v.z * v.z);
        return static_cast<float>(std::atan2(-static_cast<double>(v.y), static_cast<double>(horizontal)));
    }
}

TurretObject::Externals &TurretObject::externals()
{
    static Externals s_externals = {&defaultCreateProjectile, &defaultSetExpirationTime, &defaultSetFacing, &defaultSetSpeed, &defaultSetTarget};
    return s_externals;
}

void TurretObject::install()
{
    InstallTimer const installTimer("TurretObject::install");
    ExitChain::add(&TurretObject::remove, "TurretObject::remove", 0, false);
}

// a bare ret in the release client
void TurretObject::remove() {}

TurretObject::TurretObject(const float yawMaximumRadiansPerSecond)
    : Object(),
      m_yawMaximumRadiansPerSecond(yawMaximumRadiansPerSecond),
      m_barrel(0),
      m_pitchMinimumRadians(0.0f),
      m_pitchMaximumRadians(0.0f),
      m_pitchMaximumRadiansPerSecond(0.0f),
      m_weaponObjectTemplate(0),
      m_muzzleTransform_o2p(),
      m_speed(0.0f),
      m_expirationTime(0.0f),
      m_projectile(),
      m_target(),
      m_debugFireTimerTime(2.0f),
      m_debugFireTimerValue(0.0f)
{
}

// the barrel is detached (vtable slot 14, detachFromObject keeping the cell) and deleted, the weapon template reference released
// (vtable slot 2) and the projectile watcher detached
TurretObject::~TurretObject()
{
    if (m_barrel)
    {
        m_barrel->detachFromObjectKeepCell();
        delete m_barrel;
    }
    m_barrel = 0;

    if (m_weaponObjectTemplate)
    {
        m_weaponObjectTemplate->releaseReference();
        m_weaponObjectTemplate = 0;
    }
    m_projectile = static_cast<Object *>(0);
}

// the previous barrel is deleted (vtable slot 0 with flag 1)
void TurretObject::setBarrel(Object *const object, const float pitchMinimumRadians, const float pitchMaximumRadians, const float pitchMaximumRadiansPerSecond)
{
    if (m_barrel)
        delete m_barrel;

    m_barrel = object;
    m_pitchMinimumRadians = pitchMinimumRadians;
    m_pitchMaximumRadians = pitchMaximumRadians;
    m_pitchMaximumRadiansPerSecond = pitchMaximumRadiansPerSecond;
}

// the new template gets a reference (vtable slot 1); the original does not release the previous template
void TurretObject::setWeapon(const ClientWeaponObjectTemplate *const weaponObjectTemplate, const Transform &muzzleTransform_o2p, const float speed, const float expirationTime)
{
    m_weaponObjectTemplate = weaponObjectTemplate;
    if (m_weaponObjectTemplate)
        m_weaponObjectTemplate->addReference();

    m_muzzleTransform_o2p = muzzleTransform_o2p;
    m_speed = speed;
    m_expirationTime = expirationTime;
}

const Object *TurretObject::fire(const Object *const target, const bool hit)
{
    m_target = target;

    if (m_projectile.getPointer())
    {
        delete m_projectile.getPointer();
        m_projectile = static_cast<Object *>(0);
    }

    if (m_weaponObjectTemplate)
        m_projectile = externals().createProjectile(*m_weaponObjectTemplate, !hit, false);

    return m_projectile.getPointer();
}

float TurretObject::alter(float elapsedTime)
{
    const float result = Object::alter(elapsedTime);
    if (result == AlterResult::cms_kill)
        return AlterResult::cms_kill;

    Object *const projectile = m_projectile.getPointer();
    if (!projectile)
        return 0.0f;   // alter next frame

    const Object *const target = m_target.getPointer();
    if (!target)
    {
        delete projectile;   // the watcher is cleared by the deletion
        return 0.0f;
    }

    // the aim point: the origin of the target, raised by the radius of its appearance sphere when it has an appearance
    Vector targetPosition_w;
    if (target->getAppearance())
    {
        const float radius = target->getAppearanceSphereRadius();
        const Vector position = target->getTransform_o2w().getPosition_p();
        targetPosition_w = Vector(radius * Vector::unitY.x + position.x, radius * Vector::unitY.y + position.y, radius * Vector::unitY.z + position.z);
    }
    else
        targetPosition_w = target->getTransform_o2w().getPosition_p();

    // yaw toward the target, at most m_yawMaximumRadiansPerSecond * elapsedTime this frame
    {
        const Vector facing_o = rotateTranslate_w2o(targetPosition_w);
        if (facing_o != Vector::zero)
        {
            const float maximumYawThisFrame = elapsedTime * m_yawMaximumRadiansPerSecond;
            const float yaw = clampToLimit(-maximumYawThisFrame, x87Theta(facing_o), maximumYawThisFrame);
            yaw_o(yaw);   // rotation counter, rotationChanged
        }
    }

    if (!m_barrel)
        return 0.0f;

    {
        const Vector facing_o = m_barrel->rotateTranslate_w2o(targetPosition_w);
        if (facing_o != Vector::zero)
        {
            const float maximumPitchThisFrame = elapsedTime * m_pitchMaximumRadiansPerSecond;
            const float pitch = clampToLimit(-maximumPitchThisFrame, x87Phi(facing_o), maximumPitchThisFrame);
            m_barrel->pitch_o(pitch);
        }
    }

    // fire once the barrel points at the target (or the direction is degenerate)
    Vector facing_o = m_barrel->rotateTranslate_w2o(targetPosition_w);
    const bool holdFire = (facing_o != Vector::zero) && facing_o.normalize() && !(facing_o.dot(Vector::unitZ) > 0.99f);   // float constant
    if (holdFire)
        return 0.0f;

    Transform muzzleHardpoint;
    muzzleHardpoint.multiply(m_barrel->getTransform_o2w(), m_muzzleTransform_o2p);

    Externals &ext = externals();
    ext.projectileSetExpirationTime(*projectile, m_expirationTime);
    ext.projectileSetFacing(*projectile, getParentCell(), muzzleHardpoint.getPosition_p(), target->getTransform_o2w().getPosition_p());
    ext.projectileSetSpeed(*projectile, m_speed);
    ext.projectileSetTarget(*projectile, target);
    projectile->addToWorld();                                                                                                                // vtable slot 2
    m_projectile = static_cast<Object *>(0);                                                                                                 // the watcher lets go
    return 0.0f;
}
