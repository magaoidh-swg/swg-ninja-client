// ThrowSwordAction.cpp -- see ThrowSwordAction.h.
#include "ThrowSwordAction.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientEventManager.h"
#include "ClientGameAppearanceEvents.h"
#include "ClientWorld.h"
#include "CombatActionSupport.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "HardpointObject.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "PlaybackScript.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "ThrowSwordActionTemplate.h"
#include "TrackingDynamics.h"
#include "Transform.h"
#include "TransformAnimationResolver.h"
#include "Vector.h"

#include <string>

namespace
{
    const float cs_pi = 3.1415927f;
    const float cs_throwPitch = cs_pi * 0.5f;
    const float cs_degreesToRadians = cs_pi * 0.0055555556900799274f;
    const Tag   TAG_DHAC = TAG(D, H, A, C);                              // 0x44484143
    const Tag   TAG_DEPS = TAG(D, E, P, S);                              // 0x44455053

    // a swoosh trail between two hardpoints of the thrown sword's appearance, coloured by the weapon's swoosh table entry
    void createSwoosh(Object &thrown, const char *startHardpoint, const char *endHardpoint, Object &sword)
    {
        Appearance *const appearance = thrown.getAppearance();
        if (!appearance)
            return;
        const TemporaryCrcString start(startHardpoint, false);
        const TemporaryCrcString end(endHardpoint, false);
        Transform scratch;
        if (!appearance->findHardpoint(start, scratch))
            return;
        if (!appearance->findHardpoint(end, scratch))
            return;

        std::string swooshName;
        VectorArgb color = VectorArgb::solidWhite;
        SwooshAppearanceTemplate::getWeaponSwooshInfo(sword, swooshName, color);
        SwooshAppearance *swoosh;
        if (swooshName.empty())
        {
            const SwooshAppearanceTemplate *const defaultTemplate = static_cast<const SwooshAppearanceTemplate *>(AppearanceTemplateList::fetch(SwooshAppearanceTemplate::getDefaultTemplate()));
            swoosh = new SwooshAppearance(defaultTemplate, appearance, start, end);
        }
        else
        {
            const AppearanceTemplate *const swooshTemplate = AppearanceTemplateList::fetch(swooshName.c_str());
            swoosh = new SwooshAppearance(static_cast<const SwooshAppearanceTemplate *>(swooshTemplate), appearance, start, end);
            AppearanceTemplateList::release(swooshTemplate);
        }
        swoosh->setColorModifier(color);
        Object *const swooshObject = new MemoryBlockManagedObject;
        swooshObject->setAppearance(swoosh);
        RenderWorld::addObjectNotifications(*swooshObject);
        thrown.addChildObject_o(swooshObject);
    }

    void killWatched(Watcher<Object> &watcher)
    {
        if (Object *const object = watcher.getPointer())
        {
            watcher = nullptr;
            object->kill();                                                                // vtable slot 6
        }
    }
}

void ThrowSwordAction::install()
{
    // the original creates the MemoryBlockManager of the actions here; they are allocated with plain new
}

ThrowSwordAction::ThrowSwordAction(const ThrowSwordActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_started(false), m_hit(false), m_hardpointName(), m_flyingOut(true), m_catchStarted(false), m_attackerHardpointObject(),
      m_defenderHardpointObject(), m_swordObject(), m_hitDistanceSquared(0.0f), m_catchDistanceSquared(0.0f), m_finishDistanceSquared(0.0f)
{
}

ThrowSwordAction::~ThrowSwordAction() {}

const ThrowSwordActionTemplate &ThrowSwordAction::getOurTemplate() const
{
    return *static_cast<const ThrowSwordActionTemplate *>(getPlaybackActionTemplate());
}

// the thrown sword is within the distance of its target (true when there is no sword any more)
bool ThrowSwordAction::isCloseEnough(float thresholdSquared) const
{
    const Object *const sword = m_swordObject.getPointer();
    if (!sword)
        return true;
    const float distanceSquared = static_cast<TrackingDynamics *>(const_cast<Object *>(sword)->getDynamics())->getDistanceToTargetSquared();
    return distanceSquared <= thresholdSquared;
}

bool ThrowSwordAction::update(float, PlaybackScript &script)
{
    if (!m_started)
    {
        if (!initialize(script))
            return false;
        m_started = true;
    }

    if (!m_flyingOut)
    {
        // the sword is on its way back: the catch animation starts when it is close, the action ends when it is in the hand
        if (!m_catchStarted && isCloseEnough(m_catchDistanceSquared))
        {
            playCatchAnimation(script);
            m_catchStarted = true;
        }
        if (isCloseEnough(m_finishDistanceSquared))
        {
            cleanup(script);                                             // vtable slot 3
            return false;
        }
    }
    else if (isCloseEnough(m_hitDistanceSquared))
    {
        handleHit(script);
        m_flyingOut = false;
    }
    return true;
}

void ThrowSwordAction::cleanup(PlaybackScript &script)
{
    killWatched(m_swordObject);

    if (Object *const attacker = script.getActor(getOurTemplate().getAttackerActorIndex()))
        if (SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(attacker->getAppearance() ? attacker->getAppearance()->asSkeletalAppearance2() : nullptr))
        {
            const int index = skeletal->findAttachmentIndexByHardpoint(m_hardpointName);
            if (index >= 0)
                skeletal->hideAttachment(index, false);
        }

    killWatched(m_attackerHardpointObject);
    killWatched(m_defenderHardpointObject);
}

// the sword reached the defender
void ThrowSwordAction::handleHit(PlaybackScript &script)
{
    Object *const sword = m_swordObject.getPointer();
    if (m_hit)
    {
        if (sword)
        {
            const std::string eventName = CombatActionSupport::getString(script, getOurTemplate().getHitEventNameVariable());
            if (!eventName.empty())
                ClientEventManager::playEvent(CrcLowerString(eventName.c_str()), sword, CrcLowerString::getEmpty());
        }
        // the defender reacts: a new thread with the hit reaction action
        const int thread = script.addThread();
        PlaySkeletalAnimationActionTemplate *const reaction = new PlaySkeletalAnimationActionTemplate(getOurTemplate().getDefenderActorIndex(), TAG_DHAC, true, TAG_DEPS);
        reaction->fetch();
        script.addAction(thread, reaction->createPlaybackAction());
        reaction->release();
    }
    if (sword)
        static_cast<TrackingDynamics *>(sword->getDynamics())->setTarget(m_attackerHardpointObject.getPointer());                 // back to the hand
}

void ThrowSwordAction::playCatchAnimation(PlaybackScript &script)
{
    const std::string actionName = CombatActionSupport::getString(script, getOurTemplate().getCatchSwordActionNameVariable());
    if (actionName.empty())
        return;
    Object *const attacker = script.getActor(getOurTemplate().getAttackerActorIndex());
    SkeletalAppearance2 *const skeletal = attacker ? dynamic_cast<SkeletalAppearance2 *>(attacker->getAppearance()) : nullptr;
    if (!skeletal)
        return;
    int animationId = 0;
    bool animationIsAdd = false;
    skeletal->getAnimationResolver().playAction(CrcLowerString(actionName.c_str()), animationId, animationIsAdd, nullptr);
}

bool ThrowSwordAction::initialize(PlaybackScript &script)
{
    const ThrowSwordActionTemplate &actionTemplate = getOurTemplate();

    Object *const attacker = script.getActor(actionTemplate.getAttackerActorIndex());
    if (!attacker)
        return false;
    SkeletalAppearance2 *const attackerSkeletal = dynamic_cast<SkeletalAppearance2 *>(attacker->getAppearance());
    if (!attackerSkeletal)
        return false;

    // the hardpoint of the attacker the sword is attached to (an unset variable is the empty name)
    {
        std::string name;
        if (script.getStringVariable(actionTemplate.getHardpointNameVariable(), name))
            m_hardpointName.set(name.c_str(), true);
        else
            m_hardpointName.set("", false);
    }
    if (m_hardpointName.getString()[0] == '\0')
        return false;
    const int attachmentIndex = attackerSkeletal->findAttachmentIndexByHardpoint(m_hardpointName);
    if (attachmentIndex < 0)
        return false;

    // the sword flies back to this object, which follows the hardpoint of the attacker's hand
    {
        HardpointObject *const hardpointObject = new HardpointObject(m_hardpointName);
        m_attackerHardpointObject = hardpointObject;
        attacker->addChildObject_o(hardpointObject);
    }

    Object *const defender = script.getActor(actionTemplate.getDefenderActorIndex());
    if (!defender)
        return false;
    {
        HardpointObject *const hardpointObject = new HardpointObject(ConstCharCrcString("root"));
        m_defenderHardpointObject = hardpointObject;
        defender->addChildObject_o(hardpointObject);
    }

    Object *const sword = attackerSkeletal->getAttachedObject(attachmentIndex);
    if (!sword)
        return false;
    attackerSkeletal->hideAttachment(attachmentIndex, true);                                          // the sword in the hand is hidden while the copy flies

    const AppearanceTemplate *const swordAppearanceTemplate = sword->getAppearance() ? sword->getAppearance()->getAppearanceTemplate() : nullptr;
    if (!swordAppearanceTemplate)
        return false;
    Appearance *const copyAppearance = swordAppearanceTemplate->createAppearance();                   // vtable +4

    Object *const thrown = new MemoryBlockManagedObject;
    m_swordObject = thrown;
    Object *const spinner = new MemoryBlockManagedObject;
    if (cs_throwPitch != 0.0f)
    {
        Transform transform = spinner->getTransform_o2p();
        transform.pitch_l(cs_throwPitch);                                                             // the blade points along the flight direction
        spinner->setTransform_o2p(transform);                                                         // vtable +0x54
    }
    spinner->setAppearance(copyAppearance);
    thrown->addChildObject_o(spinner);

    createSwoosh(*spinner, "tr1s", "tr1e", *sword);
    createSwoosh(*spinner, "tr2s", "tr2e", *sword);

    // the copy looks like the real sword (customization) and tells the appearance it is a copy of an equipped weapon
    if (Property *const property = sword->getProperty(CustomizationDataProperty::getClassPropertyId()))
        if (CustomizationData *const customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData())
        {
            copyAppearance->setCustomizationData(customizationData);                                  // vtable +0x2c
            customizationData->release();
        }
    copyAppearance->onEvent(ClientGameAppearanceEvents::getOnInitializeCopyEquippedInCombatStateEventId());       // vtable +0xa4

    // the copy starts at the hardpoint of the sword in the attacker's hand
    Transform hardpointTransform;
    if (!attackerSkeletal->findHardpoint(m_hardpointName, hardpointTransform))                        // vtable +0x38
        return false;
    const Vector start_w = attacker->rotateTranslate_o2w(hardpointTransform.getPosition_p());
    thrown->setParentCell(attacker->getParentCell());                                                  // vtable +0x34
    // the inline setPosition_w: inside a building cell the object is attached to the cell, so the world position goes through the parent's transform (rotateTranslate_w2p)
    thrown->setPosition_w(start_w);

    thrown->addNotification(ClientWorld::getIntangibleNotification());
    RenderWorld::addObjectNotifications(*thrown);
    RenderWorld::addObjectNotifications(*spinner);
    thrown->addToWorld();                                                                              // vtable +8

    // the flight: a TrackingDynamics toward the defender's root object at the script's throw speed, spinning around the y axis at the yaw rate
    float throwSpeed = 10.0f;
    script.getFloatVariable(actionTemplate.getThrowSpeedVariable(), throwSpeed);
    float yawRate = 270.0f;
    script.getFloatVariable(actionTemplate.getYawRateVariable(), yawRate);
    thrown->setDynamics(new TrackingDynamics(thrown, m_defenderHardpointObject.getPointer(), throwSpeed, Vector(0.0f, cs_degreesToRadians * yawRate, 0.0f)));

    // the distances at which the sword hits (the defender's extent times a multiplier plus its own), starts to be caught and is back
    const float defenderRadius = defender->getAppearanceSphereRadius();
    const float swordRadius = thrown->getAppearanceSphereRadius();
    int damage = 0;
    script.getIntVariable(actionTemplate.getDamageVariable(), damage);
    m_hit = damage > 0;
    float extentMultiplier = m_hit ? 0.75f : 2.0f;
    script.getFloatVariable(m_hit ? actionTemplate.getHitExtentMultiplierVariable() : actionTemplate.getMissExtentMultiplierVariable(), extentMultiplier);
    m_hitDistanceSquared = static_cast<float>(static_cast<double>(extentMultiplier) * static_cast<double>(defenderRadius) + static_cast<double>(swordRadius));
    m_hitDistanceSquared = m_hitDistanceSquared * m_hitDistanceSquared;
    float catchTime = 1.0f;
    script.getFloatVariable(actionTemplate.getCatchTimeDurationVariable(), catchTime);
    m_finishDistanceSquared = 0.25f;                                                                   // 0x3e800000
    m_catchDistanceSquared = static_cast<float>(static_cast<double>(catchTime) * static_cast<double>(throwSpeed) * static_cast<double>(catchTime) * static_cast<double>(throwSpeed));
    return true;
}
