// UseLightningAction.cpp -- see UseLightningAction.h.
#include "UseLightningAction.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientWorld.h"
#include "CombatActionSupport.h"
#include "InstallTimer.h"
#include "LightningAppearance.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "Random.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "Transform.h"
#include "UseLightningActionTemplate.h"
#include "Vector.h"

#include <cmath>
#include <string>

namespace
{
    const float cs_twoPi = 6.2831855f;
    // The static initialiser of the original computes PI * (1/180)f in float: 0x3c8efa36 (one ulp above the float nearest
    // to pi/180, 0x3c8efa35)
    const float cs_piOver180 = 3.1415927f * 0.0055555556900799274f;
    const float cs_defaultRotationRate = 3.1415927f;   // 0x40490fdb written by the constructor at +0x464
    const float cs_endPointHeightFraction = 0.2f;      // (float10)0.2
}

void UseLightningAction::install()
{
    InstallTimer const installTimer("UseLightningAction::install");
    // the original creates the MemoryBlockManager of the actions here; the reconstruction allocates them with plain new
}

UseLightningAction::UseLightningAction(const UseLightningActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_started(false), m_currentTime(0.0f), m_totalTime(1.0f), m_growEndTime(0.25f), m_deathStartTime(0.75f), m_level(1),
      m_attacker(), m_defender(), m_hardpointCount(0), m_boltCount(0), m_boltObject(), m_boltRotationRadius(0.0f), m_boltAngleOffsets(), m_boltBaseRotation(0.0f),
      m_rotationRate(cs_defaultRotationRate), m_loopSound(), m_appearanceTemplate(nullptr)
{
    m_loopSound.invalidate();
}

UseLightningAction::~UseLightningAction()
{
    realCleanup();
}

const UseLightningActionTemplate &UseLightningAction::getOurTemplate() const
{
    return *static_cast<const UseLightningActionTemplate *>(getPlaybackActionTemplate());
}

void UseLightningAction::cleanup(PlaybackScript &)
{
    realCleanup();
}

// stop the loop sound, release the appearance template, kill the bolt object
void UseLightningAction::realCleanup()
{
    if (m_loopSound.isValid())
    {
        CombatActionSupport::stopSound(m_loopSound, 0.0f);
        m_loopSound.invalidate();
    }
    if (m_appearanceTemplate)
    {
        AppearanceTemplateList::release(m_appearanceTemplate);
        m_appearanceTemplate = nullptr;
    }
    if (Object *const boltObject = m_boltObject.getPointer())
        boltObject->kill();                                            // vtable slot 6
}

bool UseLightningAction::update(float deltaTime, PlaybackScript &script)
{
    if (!m_started)
    {
        m_started = true;
        return initialize(script);
    }

    m_boltBaseRotation = deltaTime * m_rotationRate + m_boltBaseRotation;

    float currentTime = deltaTime + m_currentTime;
    if (m_totalTime <= currentTime)
        currentTime = m_totalTime;
    m_currentTime = currentTime;

    // the bolts' start fraction (the death phase) and end fraction (the grow phase)
    float startFraction;
    if (m_deathStartTime <= currentTime)
        startFraction = (m_totalTime <= m_deathStartTime) ? 1.0f : (currentTime - m_deathStartTime) / (m_totalTime - m_deathStartTime);
    else
        startFraction = 0.0f;
    float endFraction;
    if (m_growEndTime < currentTime || m_growEndTime <= 0.0f)
        endFraction = 1.0f;
    else
        endFraction = currentTime / m_growEndTime;

    for (int boltIndex = 0; boltIndex < m_boltCount; ++boltIndex)
        if (!updateBolt(boltIndex, startFraction, endFraction))
            return false;

    if (m_totalTime <= m_currentTime)
    {
        realCleanup();
        if (m_defender.getPointer())
        {
            const std::string endSound = CombatActionSupport::getString(script, getOurTemplate().getEndSoundVariableTag());
            if (!endSound.empty())
                CombatActionSupport::attachSound(endSound.c_str(), m_defender.getPointer(), nullptr);      // with the empty hardpoint
        }
    }
    return m_currentTime < m_totalTime;
}

bool UseLightningAction::initialize(PlaybackScript &script)
{
    const UseLightningActionTemplate &actionTemplate = getOurTemplate();

    std::string name;
    if (!script.getStringVariable(actionTemplate.getAppearanceTemplateVariableTag(), name))
        return false;
    m_appearanceTemplate = AppearanceTemplateList::fetch(name.c_str());
    if (!m_appearanceTemplate)
        return false;

    m_attacker = script.getActor(actionTemplate.getAttackerActorIndex());
    if (!m_attacker.getPointer())
        return false;

    // the defender is the attacker's animation target, else the script's defender actor
    Object *defender = nullptr;
    if (Appearance *const attackerAppearance = m_attacker->getAppearance())
        if (SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(attackerAppearance->asSkeletalAppearance2()))      // vtable +0x74
            defender = const_cast<Object *>(skeletal->getTargetObject());
    if (!defender)
        defender = script.getActor(actionTemplate.getDefenderActorIndex());
    m_defender = defender;
    if (!m_defender.getPointer())
        return false;

    // one or two emitter hardpoints; an empty name plays nothing on that channel
    std::string hardpointName;
    if (script.getStringVariable(actionTemplate.getHardpointVariableTag(0), hardpointName) && !hardpointName.empty())
    {
        m_emitterHardpoint[0].set(hardpointName.c_str(), true);
        ++m_hardpointCount;
    }
    if (script.getStringVariable(actionTemplate.getHardpointVariableTag(1), hardpointName) && !hardpointName.empty())
    {
        m_emitterHardpoint[1].set(hardpointName.c_str(), true);
        ++m_hardpointCount;
    }
    if (m_hardpointCount < 1)
        return false;

    if (!script.getIntVariable(actionTemplate.getLevelVariableTag(), m_level))
        return false;
    if (m_level < 1 || m_level > LightningAppearance::getMaxBoltCount())
        return false;
    m_boltCount = m_level;

    if (!script.getFloatVariable(actionTemplate.getTotalTimeVariableTag(), m_totalTime))
        return false;
    if (m_totalTime <= 0.0f)
        return false;

    float growTimeFraction = 0.0f;
    if (!script.getFloatVariable(actionTemplate.getGrowTimeFractionVariableTag(), growTimeFraction))
        return false;
    if (!(growTimeFraction >= 0.0f) || !(growTimeFraction <= 1.0f))
        return false;
    m_growEndTime = growTimeFraction * m_totalTime;

    float deathTimeFraction = 0.0f;
    if (!script.getFloatVariable(actionTemplate.getDeathTimeFractionVariableTag(), deathTimeFraction))
        return false;
    if (!(deathTimeFraction >= 0.0f) || !(deathTimeFraction <= 1.0f))
        return false;
    m_deathStartTime = (1.0f - deathTimeFraction) * m_totalTime;

    // the begin sound plays once on the attacker's first emitter hardpoint, the loop sound is kept until the bolts die
    std::string soundName;
    if (script.getStringVariable(actionTemplate.getBeginSoundVariableTag(), soundName) && !soundName.empty())
        CombatActionSupport::attachSound(soundName.c_str(), m_attacker.getPointer(), m_emitterHardpoint[0].getString());
    if (script.getStringVariable(actionTemplate.getLoopSoundVariableTag(), soundName) && !soundName.empty())
        m_loopSound = CombatActionSupport::attachSound(soundName.c_str(), m_attacker.getPointer(), m_emitterHardpoint[0].getString());

    m_boltBaseRotation = Random::randomReal(cs_twoPi);                        // a random 31 bit integer * 2PI * 2^-31

    if (!script.getFloatVariable(actionTemplate.getBeamRotationRadiusVariableTag(), m_boltRotationRadius))
        return false;
    float rateInDegreesPerSecond = 0.0f;
    if (!script.getFloatVariable(actionTemplate.getBeamDpsRotationRateVariableTag(), rateInDegreesPerSecond))
        return false;
    m_rotationRate = rateInDegreesPerSecond * cs_piOver180;

    m_boltAngleOffsets.reserve(static_cast<size_t>(m_level));
    const float factor = cs_twoPi / static_cast<float>(m_level);
    for (int i = 0; i < m_level; ++i)
        m_boltAngleOffsets.push_back(static_cast<float>(i) * factor);
    return true;
}

bool UseLightningAction::updateBolt(int boltIndex, float startFraction, float endFraction)
{
    if (!m_boltObject.getPointer())
    {
        Object *const boltObject = new MemoryBlockManagedObject;
        m_boltObject = boltObject;
        boltObject->setPosition_p(Vector::xyz111);                                         // a position other than the origin
        Appearance *const appearance = m_appearanceTemplate->createAppearance();           // vtable +4
        boltObject->setAppearance(appearance);
        LightningAppearance *const lightning = static_cast<LightningAppearance *>(appearance);
        lightning->setEnabled(true);
        lightning->setPaused(false);
        boltObject->addNotification(ClientWorld::getIntangibleNotification());
        RenderWorld::addObjectNotifications(*boltObject);
        boltObject->addToWorld();                                                          // vtable +8
    }
    Object *const boltObject = m_boltObject.getPointer();
    LightningAppearance *const lightning = static_cast<LightningAppearance *>(boltObject->getAppearance());

    Object *const attacker = m_attacker.getPointer();
    if (!attacker || !attacker->getAppearance())
        return false;

    Transform hardpointTransform;
    if (!attacker->getAppearance()->findHardpoint(m_emitterHardpoint[boltIndex / m_level], hardpointTransform))     // vtable +0x38
        return false;
    const Vector startPosition_w = attacker->rotateTranslate_o2w(hardpointTransform.getPosition_p());

    Object *const defender = m_defender.getPointer();
    if (!defender)
        return false;

    // the beam rotates around the longitudinal axis: the attacker's x and y axes in world space scaled by cos / sin of the bolt angle
    const Vector axisX_w = attacker->rotate_o2w(Vector::unitX);
    const Vector axisY_w = attacker->rotate_o2w(Vector::unitY);
    const double angle = static_cast<double>(m_boltAngleOffsets[static_cast<size_t>(boltIndex % m_level)]) + static_cast<double>(m_boltBaseRotation);
    const double circleX = std::cos(angle) * static_cast<double>(m_boltRotationRadius);
    const float  circleY = static_cast<float>(std::sin(angle) * static_cast<double>(m_boltRotationRadius));
    const Vector offsetX_w(static_cast<float>(static_cast<double>(axisX_w.x) * circleX), static_cast<float>(static_cast<double>(axisX_w.y) * circleX), static_cast<float>(static_cast<double>(axisX_w.z) * circleX));
    const Vector offsetY_w(axisY_w.x * circleY, axisY_w.y * circleY, axisY_w.z * circleY);

    // the end point: the defender's appearance sphere centre, a fifth of the radius up its y axis, plus the rotation offsets
    const Vector defenderUp_w = defender->rotate_o2w(Vector::unitY);
    const double radius = static_cast<double>(defender->getAppearanceSphereRadius()) * static_cast<double>(cs_endPointHeightFraction);
    const Vector center_w = defender->getAppearanceSphereCenter_w();
    // the up offset (stored as a float) + the centre + the x offset are summed in extended precision and rounded once (modelled in double)
    const float upX = static_cast<float>(static_cast<double>(defenderUp_w.x) * radius);
    const float upY = static_cast<float>(static_cast<double>(defenderUp_w.y) * radius);
    const float upZ = static_cast<float>(static_cast<double>(defenderUp_w.z) * radius);
    const Vector endBase(static_cast<float>(static_cast<double>(upX) + center_w.x + offsetX_w.x),
                         static_cast<float>(static_cast<double>(upY) + center_w.y + offsetX_w.y),
                         static_cast<float>(static_cast<double>(upZ) + center_w.z + offsetX_w.z));
    const Vector endPosition_w(endBase.x + offsetY_w.x, endBase.y + offsetY_w.y, endBase.z + offsetY_w.z);

    boltObject->setParentCell(attacker->getParentCell());                                       // vtable +0x34

    const Vector delta(endPosition_w.x - startPosition_w.x, endPosition_w.y - startPosition_w.y, endPosition_w.z - startPosition_w.z);
    const Vector boltStart_w(delta.x * startFraction + startPosition_w.x, delta.y * startFraction + startPosition_w.y, delta.z * startFraction + startPosition_w.z);
    const Vector boltEnd_w(delta.x * endFraction + startPosition_w.x, delta.y * endFraction + startPosition_w.y, delta.z * endFraction + startPosition_w.z);
    lightning->setBolt(boltIndex, boltStart_w, boltEnd_w);
    return true;
}
