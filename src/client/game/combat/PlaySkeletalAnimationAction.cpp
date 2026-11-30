// PlaySkeletalAnimationAction.cpp -- see PlaySkeletalAnimationAction.h.
#include "PlaySkeletalAnimationAction.h"

#include "AnimationNotification.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "CallbackAnimationNotification.h"
#include "ClientObject.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "InstallTimer.h"
#include "Object.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "PlaybackScript.h"
#include "SkeletalAppearance2.h"
#include "TransformAnimationResolver.h"
#include "Vector.h"

#include <cmath>
#include <string>

namespace
{
    const int     cs_standardAttackerActorIndex = 0;
    const int     cs_standardDefenderActorIndex = 1;
    const uint8_t cs_ridingMountState = 0x1b;                    // States::RidingMount

    AnimationStateNameId s_combatAnimationStateId;
    AnimationStateNameId s_pistolAnimationStateId;
    AnimationStateNameId s_rifleAnimationStateId;
    std::string          s_actionName;

    SkeletalAppearance2 *skeletalAppearanceOf(Object *object)
    {
        return object ? dynamic_cast<SkeletalAppearance2 *>(object->getAppearance()) : nullptr;         // object->appearance, SkeletalAppearance2
    }

    CreatureController *creatureControllerOf(Object *object)
    {
        return object ? dynamic_cast<CreatureController *>(object->getController()) : nullptr;          // object->controller, CreatureController
    }
}

void PlaySkeletalAnimationAction::install()
{
    InstallTimer const installTimer("PlaySkeletalAnimationAction::install");
    s_combatAnimationStateId = AnimationStateNameIdManager::createId(CrcLowerString("combat"));
    s_pistolAnimationStateId = AnimationStateNameIdManager::createId(CrcLowerString("pistol"));
    s_rifleAnimationStateId  = AnimationStateNameIdManager::createId(CrcLowerString("rifle"));
}

float PlaySkeletalAnimationAction::getMountCombatYawAdjustment()
{
    // fld PI; fmul 1/180; fstp -> the float 0x3c8efa36 (one ulp above the float nearest to pi/180)
    // fld; fmul -45.0f; fstp
    const float piOver180 = 3.1415927f * 0.0055555556900799274f;
    return static_cast<float>(static_cast<double>(piOver180) * static_cast<double>(-45.0f));
}

CreatureObject *PlaySkeletalAnimationAction::getMountForObject(Object &potentialRider)
{
    ClientObject *const clientRider = potentialRider.asClientObject();          // vtable +0x44
    if (!clientRider)
        return nullptr;
    CreatureObject *const creatureRider = clientRider->asCreatureObject();       // vtable +0x60
    if (!creatureRider)
        return nullptr;
    if (!creatureRider->hasState(cs_ridingMountState))
        return nullptr;
    return creatureRider->getMountedCreature();
}

PlaySkeletalAnimationAction::PlaySkeletalAnimationAction(const PlaySkeletalAnimationActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_initialized(false), m_animationId(-1), m_animationIsAdd(false), m_notification(new CallbackAnimationNotification)
{
    m_notification->fetch();
}

PlaySkeletalAnimationAction::~PlaySkeletalAnimationAction()
{
    m_notification->release();
    m_notification = nullptr;
}

const PlaySkeletalAnimationActionTemplate &PlaySkeletalAnimationAction::getOurTemplate() const
{
    return *static_cast<const PlaySkeletalAnimationActionTemplate *>(getPlaybackActionTemplate());
}

CallbackAnimationNotification *PlaySkeletalAnimationAction::fetchNotification()
{
    m_notification->fetch();
    return m_notification;
}

SkeletalAppearance2 *PlaySkeletalAnimationAction::getActorAppearance(PlaybackScript &script, int actorIndex)
{
    return skeletalAppearanceOf(script.getActor(actorIndex));
}

void PlaySkeletalAnimationAction::cleanup(PlaybackScript &script)
{
    const PlaySkeletalAnimationActionTemplate &actionTemplate = getOurTemplate();
    if (!m_initialized || m_animationId < 0 || !actionTemplate.getStopAnimationOnAbort())
        return;
    Object *const object = script.getActor(actionTemplate.getActorIndex());
    if (!object)
        return;
    if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(object))
        appearance->getAnimationResolver().stopPrimaryAction(m_animationId, m_animationIsAdd);
}

bool PlaySkeletalAnimationAction::update(float, PlaybackScript &script)
{
    if (!m_initialized)
    {
        m_initialized = true;
        return initialize(script);
    }
    SkeletalAppearance2 *const appearance = getActorAppearance(script, getOurTemplate().getActorIndex());
    if (!appearance)
        return false;
    return !appearance->getAnimationResolver().hasActionCompleted(m_animationId, m_animationIsAdd);
}

bool PlaySkeletalAnimationAction::initialize(PlaybackScript &script)
{
    const PlaySkeletalAnimationActionTemplate &actionTemplate = getOurTemplate();

    Object *const object = script.getActor(actionTemplate.getActorIndex());
    if (!object)
        return false;

    m_notification->associateObject(object);

    SkeletalAppearance2 *const appearance = skeletalAppearanceOf(object);
    if (!appearance)
        return false;

    if (!script.getStringVariable(actionTemplate.getActionNameVariable(), s_actionName))
        return false;

    int newPosture = -1;
    if (actionTemplate.getPostureChangeEnabled())
        script.getIntVariable(actionTemplate.getPostureVariable(), newPosture);

    if (s_actionName.empty())
    {
        // no animation to play: only the posture (with the animation traversal)
        if (actionTemplate.getPostureChangeEnabled())
            handlePostureChange(*object, newPosture, false);
        return false;
    }

    CreatureObject *const mountObject = getMountForObject(*object);
    const bool isActorRiding = mountObject != nullptr;

    Object *faceTrackTargetObject = nullptr;
    CreatureController *creatureController = nullptr;
    if (actionTemplate.getFaceTrackingEnabled() && !isActorRiding)
    {
        faceTrackTargetObject = script.getActor(actionTemplate.getFaceTrackTargetActorIndex());
        creatureController = creatureControllerOf(object);
    }

    const CrcLowerString actionName(s_actionName.c_str());
    if (faceTrackTargetObject && creatureController)
        creatureController->playActionTowardsTarget(actionName, faceTrackTargetObject, m_animationId, m_animationIsAdd, m_notification);
    else
        appearance->getAnimationResolver().playAction(actionName, m_animationId, m_animationIsAdd, m_notification);

    if (actionTemplate.getPostureChangeEnabled())
        handlePostureChange(*object, newPosture, true);

    if (isActorRiding)
    {
        // a rider standing still turns its mount for the attack (the controller's speed virtual, slot 12)
        const CreatureController *const riderController = creatureControllerOf(object);
        const bool doMountOrient = riderController ? riderController->getTransformSendSpeed() <= 0.0f : true;
        if (doMountOrient)
            makeMountOrientForCombatAsNecessary(script, actionTemplate, *object, *mountObject);
    }
    return true;
}

void PlaySkeletalAnimationAction::handlePostureChange(Object &actor, int newPosture, bool skipTraversal)
{
    CreatureController *const controller = creatureControllerOf(&actor);
    if (!controller || newPosture < 0)
        return;
    controller->setAnimationPosture(newPosture, skipTraversal, true);             // controller, posture, skipTraversal, 1
    if (CreatureObject *const creature = dynamic_cast<CreatureObject *>(&actor))
        creature->setVisualPosture(static_cast<uint8_t>(newPosture));
}

void PlaySkeletalAnimationAction::makeMountOrientForCombatAsNecessary(PlaybackScript &script, const PlaySkeletalAnimationActionTemplate &actionTemplate, Object &riderObject, CreatureObject &mountObject)
{
    if (actionTemplate.getActorIndex() != cs_standardAttackerActorIndex)
        return;
    if (script.getSupportedActorCount() < 2)
        return;
    Object *const defenderObject = script.getActor(cs_standardDefenderActorIndex);
    if (!defenderObject)
        return;

    CreatureController *const riderController = creatureControllerOf(&riderObject);
    if (!riderController)
        return;
    const AnimationStatePath *const riderPath = riderController->getCurrentAnimationStatePath();
    if (!riderPath)
        return;

    bool hasCombat = false;
    bool hasPistol = false;
    bool hasRifle = false;
    const int stateCount = riderPath->getPathLength();
    for (int stateIndex = 0; stateIndex < stateCount; ++stateIndex)
    {
        const AnimationStateNameId &stateNameId = riderPath->getState(stateIndex);
        if (stateNameId == s_combatAnimationStateId)
            hasCombat = true;
        else if (stateNameId == s_pistolAnimationStateId)
            hasPistol = true;
        else if (stateNameId == s_rifleAnimationStateId)
            hasRifle = true;
    }
    if (!hasCombat || hasPistol || hasRifle)
        return;

    // the defender in the mount's object space, normalised; the mount faces 45 degrees to the left of it
    Vector defenderDirection = mountObject.rotateTranslate_w2o(defenderObject->getPosition_w());
    if (!defenderDirection.normalize())
        return;
    const double theta = std::atan2(static_cast<double>(defenderDirection.x), static_cast<double>(defenderDirection.z)) + static_cast<double>(getMountCombatYawAdjustment());
    const Vector facing_o(static_cast<float>(std::sin(theta) * 5.0), 0.0f, static_cast<float>(std::cos(theta) * 5.0));
    const Vector facing_w = mountObject.rotateTranslate_o2w(facing_o);
    if (CreatureController *const mountController = creatureControllerOf(&mountObject))
        mountController->setTurnTarget(facing_w);
}
