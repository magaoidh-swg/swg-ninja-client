// FaceTargetAction.cpp -- see FaceTargetAction.h.
#include "FaceTargetAction.h"

#include "CombatActionMath.h"
#include "CreatureController.h"
#include "FaceTargetActionTemplate.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "SkeletalAppearance2.h"
#include "Transform.h"
#include "X87Precision.h"

namespace
{
    // the two dynamic initialisers of the file; the products of two floats are exact at 53 bits, so the start-up precision does not matter
    const float cs_pi = 3.1415927f;                                    // 0x40490fdb
    const float cs_defaultMaxRotationalSpeed = cs_pi + cs_pi;
    const float cs_degree = cs_pi * 0.0055555556900799274f;            // pi * (1/180)f, as in ThrowSwordAction
    const float cs_defaultIgnoreDeadReckoningDuration = 5.0f;
}

// the threshold is computed here (fld; fmul 10.0; fstp): one rounding of a float product, the same at 24 and 53 bits
FaceTargetAction::FaceTargetAction(const FaceTargetActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_initialized(false), m_maxRotationalSpeed(cs_defaultMaxRotationalSpeed), m_onTargetThresholdAngle(cs_degree * 10.0f),
      m_timeToLive(1.0f)
{
}

FaceTargetAction::~FaceTargetAction() {}

float FaceTargetAction::getDefaultMaxRotationalSpeed() { return cs_defaultMaxRotationalSpeed; }
float FaceTargetAction::getDegreeInRadians() { return cs_degree; }
float FaceTargetAction::getDefaultIgnoreDeadReckoningDuration() { return cs_defaultIgnoreDeadReckoningDuration; }

const FaceTargetActionTemplate &FaceTargetAction::getOurTemplate() const
{
    return *static_cast<const FaceTargetActionTemplate *>(getPlaybackActionTemplate());
}

bool FaceTargetAction::update(float deltaTime, PlaybackScript &script)
{
    const FaceTargetActionTemplate &actionTemplate = getOurTemplate();
    Object *const rotator = script.getActor(actionTemplate.getRotationActorIndex());
    if (!rotator)
        return false;
    Object *const target = script.getActor(actionTemplate.getTargetActorIndex());
    if (!target)
        return false;

    if (!m_initialized)
    {
        // only a skeletal actor turns (dynamic_cast Appearance -> SkeletalAppearance2)
        if (!dynamic_cast<SkeletalAppearance2 *>(rotator->getAppearance()))
            return false;
        // the variables overwrite the defaults only when the script has them (the getter's result is ignored)
        script.getFloatVariable(actionTemplate.getMaxRotationalSpeedVariable(), m_maxRotationalSpeed);
        script.getFloatVariable(actionTemplate.getOnTargetThresholdAngleVariable(), m_onTargetThresholdAngle);
        script.getFloatVariable(actionTemplate.getMaxTimeToLiveVariable(), m_timeToLive);
        if (CreatureController *const controller = dynamic_cast<CreatureController *>(rotator->getController()))
        {
            float duration = cs_defaultIgnoreDeadReckoningDuration;
            script.getFloatVariable(actionTemplate.getIgnoreDeadReckoningDurationVariable(), duration);
            controller->setServerSnapDuration(duration);                                                            // vtable slot 13 (+0x34)
        }
        m_initialized = true;
    }

    // the target in the rotator's space (rotateTranslate_p2l of the target's world position), its yaw = fpatan(x, z)
    const Vector targetPosition_w = target->getTransform_o2w().getPosition_p();
    const Vector targetPosition_o = rotator->getTransform_o2w().rotateTranslate_p2l(targetPosition_w);
    const float yaw = CombatActionMath::fpatanToFloat(targetPosition_o.x, targetPosition_o.z);

    // on target: -threshold <= yaw <= threshold (an unordered yaw keeps turning, as the jp branches of the original do)
    const float threshold = m_onTargetThresholdAngle;
    if (-threshold <= yaw && yaw <= threshold)
        return false;

    // at most maxRotationalSpeed * deltaTime this frame; the comparison uses the unrounded product
    const X87::Rounder r;
    const double step = r(static_cast<double>(deltaTime) * m_maxRotationalSpeed);
    float amount;
    if (!(yaw < 0.0f))
    {
        const float stepFloat = static_cast<float>(step);
        amount = (step < yaw) ? stepFloat : yaw;
    }
    else
    {
        const float negativeStep = static_cast<float>(-step);
        amount = (yaw < negativeStep) ? negativeStep : yaw;
    }
    rotator->yaw_o(amount);                                        // inline Object::yaw_o: yaw_l, the rotation counter (reorthonormalize at 255), slot 21

    const double timeToLive = r(static_cast<double>(m_timeToLive) - deltaTime);
    m_timeToLive = static_cast<float>(timeToLive);
    return timeToLive > 0.0;
}
