// CreatureAnimation.cpp -- the animation drive of CreatureController (see CreatureController.h): the animation state path of the owner, the look-at / aim target, the
// root motion of the skeletal animation, the turn direction and the combat visuals of the attached / worn appearances.
//
#include "Fatal.h"
#include "CreatureController.h"

#include "AnimationPostureMapper.h"
#include "AnimationPriorityMap.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "Appearance.h"
#include "ClientGameAppearanceEvents.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "LookAtTransformModifier.h"
#include "StateHierarchyAnimationController.h"
#include "CreatureBuildingExternals.h"
#include "CreatureControllerMath.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "GameObjectTypes.h"
#include "NetworkIdManager.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "Quaternion.h"
#include "clientGraphics/Graphics.h"
#include "SkeletalAnimationConfig.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "Tag.h"
#include "Transform.h"
#include "TransformAnimationResolver.h"

#include <cmath>
#include <vector>

namespace
{
    CreatureBuildingExternals::Hooks &cbHooks() { return CreatureBuildingExternals::hooks(); }

    // x87 with the 53 bit precision control: double arithmetic, floats are stored with a rounding
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // the animation state name ids created by installAnimationNames
    AnimationStateNameId s_combat;                // "combat"
    AnimationStateNameId s_aimed;                 // "aimed"
    AnimationStateNameId s_sittingChair;          // "sitting_chair"
    AnimationStateNameId s_riding;                // "riding"
    AnimationStateNameId s_swimming;              // "swimming"
    AnimationStateNameId s_incapacitatedWater;    // "incapacitated_water"
    int s_locomotionPriority = 0;
    bool s_namesValid = false;
    bool s_logAnimationStatePathActivity = false;
    bool s_printTargetSource = false;
    bool s_flagsRegistered = false;


    ClientObjectExternals::Hooks &coHooks() { return ClientObjectExternals::hooks(); }

    const Tag TAG_ATRG = TAG_STR("ATRG");   // the attack target object variable of the combat playback scripts

    // the appearance of the owner as a skeletal appearance (the original reads *(owner + 0x28)->vtable[0x78] or assumes it once m_animationValid is set)
    SkeletalAppearance2 *skeletalAppearanceOf(Object *object)
    {
        if (!object)
            return 0;
        Appearance *const appearance = object->getAppearance();
        return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : 0;
    }

    void ensureNames()
    {
        if (s_namesValid)
            return;
        s_combat = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("combat"));
        s_aimed = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("aimed"));
        s_sittingChair = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("sitting_chair"));
        s_riding = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("riding"));
        s_swimming = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("swimming"));
        s_incapacitatedWater = AnimationStateNameIdManager::createId(ConstCharCrcLowerString("incapacitated_water"));
        s_locomotionPriority = AnimationPriorityMap::getPriorityValue(ConstCharCrcLowerString("locomotion"));
        s_namesValid = true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// install

// the animation part
void CreatureController::installAnimationNames()
{
    s_namesValid = false;
    ensureNames();
    if (!s_flagsRegistered)
    {
        s_flagsRegistered = true;
        DebugFlags::registerFlag(s_logAnimationStatePathActivity, "ClientGame/CreatureController", "logAnimationStatePathActivity");
        DebugFlags::registerFlag(s_printTargetSource, "ClientGame/CreatureController", "printTargetSource");
    }
}

// ActionGeneratorSkeletalAnimation::alterSingleCycle reaches into the appearance directly; the skeletal animation library reaches it through
// SkeletalAppearanceHooks (SkeletalAnimationConfig.h), bound here:
//   appearance + 4 (the appearance template) -> the alwaysPlayActionGeneratorAnimations byte; no template -> the frame test
//   Graphics::getFrameNumber
//   the action lookup (resolver at appearance + 0x68, action name, &id, &isAdd, NULL); the id / isAdd answers are dropped
namespace
{
    bool hookAlwaysPlayActionGeneratorAnimations(SkeletalAppearance2 *appearance)
    {
        const AppearanceTemplate *const appearanceTemplate = appearance ? appearance->getAppearanceTemplate() : 0;
        return appearanceTemplate && static_cast<const SkeletalAppearanceTemplate *>(appearanceTemplate)->getAlwaysPlayActionGeneratorAnimations();
    }

    void hookPlayAction(SkeletalAppearance2 *appearance, const CrcLowerString &actionName)
    {
        int animationId = 0;
        bool animationIsAdd = false;
        appearance->getAnimationResolver().playAction(actionName, animationId, animationIsAdd, 0);
    }

    int hookGraphicsFrameNumber() { return Graphics::getFrameNumber(); }
}

void CreatureController::installSkeletalAppearanceHooks()
{
    SkeletalAppearanceHooks hooks;
    hooks.getAlwaysPlayActionGeneratorAnimations = &hookAlwaysPlayActionGeneratorAnimations;
    hooks.playAction = &hookPlayAction;
    hooks.getGraphicsFrameNumber = &hookGraphicsFrameNumber;
    SkeletalAppearanceHooks::install(hooks);
}

bool CreatureController::getLogAnimationStatePathActivity() { return s_logAnimationStatePathActivity; }
void CreatureController::setLogAnimationStatePathActivity(bool enable) { s_logAnimationStatePathActivity = enable; }

int CreatureController::getLocomotionPriority()
{
    ensureNames();
    return s_locomotionPriority;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the owner's skeletal appearance

SkeletalAppearance2 *CreatureController::getSkeletalAppearance() const
{
    return skeletalAppearanceOf(const_cast<CreatureController *>(this)->getOwner());
}

// the owner's appearance is a skeletal appearance (its vtable slot 30 answers) -> the animation part of the controller is valid
void CreatureController::initializeAnimationValidity()
{
    if (getSkeletalAppearance())
        m_animationValid = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the animation state path

// root, the extra token, "combat" when aimed, the state of the posture ("riding" / "sitting_chair" / "swimming" / "incapacitated_water" / the posture map entry)
// and "aimed" when the creature has the aiming state
void CreatureController::buildAnimationStatePath(CreatureObject &creature, AnimationStatePath &path, bool aimed, int postureOverride) const
{
    ensureNames();
    path.clearPath();
    path.appendState(AnimationStateNameIdManager::getRootId());
    if (m_hasExtraAnimationToken)
        path.appendState(m_extraAnimationToken);
    if (aimed)
        path.appendState(s_combat);

    const int posture = postureOverride < 0 ? static_cast<int>(static_cast<signed char>(creature.getVisualPosture())) : postureOverride;   // movsx [creature + 0x3d4]

    bool append = false;
    AnimationStateNameId chosen;
    bool postureStateFromMap = false;
    if (posture == 0)
    {
        if (creature.getHasMount() || creature.getSeatType() != 0)
        {
            chosen = s_riding;
            append = true;
        }
        else
            postureStateFromMap = true;
    }
    else if (posture == 8 && creature.isSittingOnChairAnimation())        // byte +0x8d9
    {
        chosen = s_sittingChair;
        append = true;
    }
    else
        postureStateFromMap = true;

    if (postureStateFromMap)
    {
        if (m_groundFlag && !creature.getHasMount())                       // swimming (+0x55) and not riding
        {
            chosen = (posture >= 0xc && posture <= 0xe) ? s_incapacitatedWater : s_swimming;
            append = true;
        }
        else
        {
            AnimationStateNameId mapped;                                   // -1
            append = AnimationPostureMapper::mapPosture(posture, mapped);
            chosen = mapped;
        }
    }
    if (append)
        path.appendState(chosen);

    if (creature.hasState(CreatureObject::S_aiming))
        path.appendState(s_aimed);
}

// the path of this frame; when it differs from the one of the last frame the resolver gets the new destination state
void CreatureController::updateAnimationState(bool aimed)
{
    if (!m_animationValid)
        return;
    CreatureObject *const creature = getCreatureOwner();
    if (!creature)
        return;
    buildAnimationStatePath(*creature, *m_currentStatePath, aimed, -1);
    if (*m_currentStatePath == *m_previousStatePath)
        return;
    if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
        appearance->getAnimationResolver().setDestinationState(*m_currentStatePath, false, true);
    m_currentStatePath->copyTo(*m_previousStatePath);
    m_postureRequested = false;                                            // +0x2d
}

// the posture override jumps the resolver to the state of that posture (the controller's aim flag decides about "combat")
void CreatureController::setAnimationPosture(int posture, bool skipTraversal, bool skipWithDelay)
{
    Object *target = 0;
    bool aimed = false;
    getLookAtTarget(target, aimed);
    CreatureObject *const creature = getCreatureOwner();
    if (!creature)
        return;
    AnimationStatePath path;
    buildAnimationStatePath(*creature, path, aimed, posture);
    if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
        appearance->getAnimationResolver().setDestinationState(path, skipTraversal, skipWithDelay);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// target

void CreatureController::updateAnimationTarget(Object *target)
{
    if (!m_animationValid)
        return;
    if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
        appearance->setTargetObject(target);
}

// Called by ClientCombatPlaybackManager::handleCombatAction and HardpointTargetAction: the Watcher at +0x28 (created on first
// use) watches the target, the flag goes to +0x2c, and the skeletal appearance of the owner (+0x28 of the owner, vtable +0x78) gets the target at once -- unlike
// updateAnimationTarget this does not test m_animationValid (the appearance part was missing)
void CreatureController::setLookAtOverride(Object *target, bool flag)
{
    if (!m_lookAtOverrideWatcher)
        m_lookAtOverrideWatcher = new Watcher<Object>;
    *m_lookAtOverrideWatcher = target;
    m_targetFlag = flag;                                                   // +0x2c
    if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
        appearance->setTargetObject(target);
}

// the cleanup after in realAlter: the watcher is removed from the target's watched-by list and nulled
void CreatureController::releaseLookAtOverride()
{
    if (m_lookAtOverrideWatcher && m_lookAtOverrideWatcher->getPointer())
        *m_lookAtOverrideWatcher = static_cast<Object *>(0);               // *(watcher + 4) = 0
}

// where does the creature look at?  The override of the player controller, else the attack target of the combat playback script the creature is the
// attacker of (or the first defender), else a script that targets the creature (look at nothing, aimed), else the creature's look-at target
void CreatureController::getLookAtTargetSource(Object *&target, bool &flag) const
{
    target = 0;
    flag = false;
    if (!m_animationValid)
        return;
    Object *const owner = const_cast<CreatureController *>(this)->getOwner();
    if (m_lookAtOverrideWatcher && m_lookAtOverrideWatcher->getPointer())
    {
        target = m_lookAtOverrideWatcher->getPointer();
        flag = m_targetFlag;
        return;
    }

    PlaybackScriptManager::ConstPlaybackScriptVector scripts;
    PlaybackScriptManager::getPlaybackScriptsForActor(owner, scripts);      // after the clear
    for (PlaybackScriptManager::ConstPlaybackScriptVector::const_iterator i = scripts.begin(); i != scripts.end(); ++i)
    {
        if ((*i)->getActor(0) == owner)
        {
            target = (*i)->getObjectVariable(TAG_ATRG);
            if (target)
            {
                flag = true;
                return;
            }
            getFirstDefender(target, flag);
            return;
        }
    }

    getFirstDefender(target, flag);
    if (flag)
        return;

    for (PlaybackScriptManager::ConstPlaybackScriptVector::const_iterator i = scripts.begin(); i != scripts.end(); ++i)
    {
        const int actorCount = (*i)->getSupportedActorCount();
        for (int actor = 1; actor < actorCount; ++actor)
            if ((*i)->getActor(actor) == owner && (*i)->isActorActive(actor))
            {
                target = 0;
                flag = true;
                return;
            }
    }

    // the look-at target of the creature (owner + 0x598)
    if (CreatureObject *const creature = getCreatureOwner())
    {
        const NetworkId &lookAt = creature->getLookAtTarget().getNetworkId();
        if (lookAt != NetworkId::cms_invalid)
        {
            target = NetworkIdManager::getObjectById(lookAt);
            flag = false;
        }
    }
}

// the look-at target of the frame and whether the creature is aimed; a rider of a creature mount is not aimed when the config disables the rider combat
// animation state
void CreatureController::getLookAtTarget(Object *&target, bool &flag) const
{
    getLookAtTargetSource(target, flag);
    if (!flag)
        return;
    if (!cbHooks().disableVehicleRiderCombatAnimationState())
        return;
    Object *const owner = const_cast<CreatureController *>(this)->getOwner();
    if (!owner)
        return;
    ClientObject *const clientObject = owner->asClientObject();             // vtable +0x40
    CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;   // vtable +0x5c
    if (!creature)
        return;
    if (!creature->hasState(CreatureObject::S_ridingMount))
        return;
    CreatureObject *const mount = creature->getMountedCreature();
    if (!mount)
        return;
    if (GameObjectTypes::isTypeOf(mount->getGameObjectType(), 0x10000))
        flag = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the look-at query

bool CreatureController::allowLookAtTarget(const SkeletalAppearance2 &lookerAppearance)
{
    Object *const owner = const_cast<Object *>(lookerAppearance.getOwner());   // appearance + 0xc
    if (!owner)
        return false;
    CreatureControllerMath::LookAtQuery query;
    query.minimumDot = CreatureControllerMath::lookAtMinimumDot();
    ClientObject *const ownerClient = owner->asClientObject();                 // vtable +0x40
    CreatureObject *const ownerCreature = ownerClient ? ownerClient->asCreatureObject() : 0;   // vtable +0x5c
    query.ownerIsIncapacitatedOrDead = ownerCreature && (ownerCreature->getVisualPosture() == CreatureObject::P_incapacitated || ownerCreature->getVisualPosture() == CreatureObject::P_dead);   // 0xd / 0xe

    query.inCombatState = false;
    if (const TransformAnimationController *const controller = lookerAppearance.getAnimationController())
    {
        ensureNames();
        const StateHierarchyAnimationController *const stateController = static_cast<const StateHierarchyAnimationController *>(controller);
        query.inCombatState = stateController->getDestinationPath().hasState(s_combat);
    }

    const SkeletalAppearance2 *const appearance = static_cast<const SkeletalAppearance2 *>(lookerAppearance.asSkeletalAppearance2());   // vtable +0x74
    query.hasSkeletalAppearance = appearance != 0;
    query.hasTargetObject = false;
    query.targetPositionValid = false;
    query.targetIsPlayersMount = false;
    Vector targetPosition(0.0f, 0.0f, 0.0f);
    if (appearance)
    {
        const Object *const target = appearance->getTargetObject();
        query.hasTargetObject = target != 0;
        query.targetPositionValid = appearance->isTargetPositionValid();       // byte +0xdc
        if (target)
        {
            // the local player's creature; a target that is the mount the player rides is not looked at
            Object *const playerObject = coHooks().getPlayer ? coHooks().getPlayer() : 0;
            ClientObject *const playerClient = playerObject ? playerObject->asClientObject() : 0;
            CreatureObject *const player = playerClient ? playerClient->asCreatureObject() : 0;
            query.targetIsPlayersMount = player && player->getHasMount() && player->getMountedCreature() == target;
            const Transform &targetTransform = target->getTransform_o2w();
            targetPosition = Vector(targetTransform.matrix[0][3], targetTransform.matrix[1][3], targetTransform.matrix[2][3]);
        }
    }
    return CreatureControllerMath::lookAtAllowed(query, owner->getTransform_o2w(), targetPosition);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// combat visuals

// OnEquippedEnteredCombat / OnEquippedExitedCombat to every attached appearance and every worn appearance
void CreatureController::updateCombatVisuals(bool inCombat)
{
    SkeletalAppearance2 *const appearance = getSkeletalAppearance();
    if (!appearance)
        return;
    const uint32_t eventId = inCombat ? ClientGameAppearanceEvents::getOnEquippedEnteredCombatEventId()
                                      : ClientGameAppearanceEvents::getOnEquippedExitedCombatEventId();
    const int attachedCount = appearance->getAttachedAppearanceCount();
    for (int i = 0; i < attachedCount; ++i)
        if (Appearance *const attached = appearance->getAttachedAppearance(i))
            attached->onEvent(eventId);                                     // vtable slot 41 (+0xa4)
    const int wearableCount = appearance->getWearableCount();
    for (int i = 0; i < wearableCount; ++i)
        if (SkeletalAppearance2 *const wearable = appearance->getWearableAppearance(i))
            wearable->onEvent(eventId);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// root motion

// the locomotion of the animation (a rotation and a translation in the owner's frame for this frame) moves the owner
void CreatureController::applyAnimationLocomotion(float time)
{
    if (!m_animationValid)
        return;
    Object *const owner = getOwner();
    SkeletalAppearance2 *const appearance = skeletalAppearanceOf(owner);
    if (!owner || !appearance)
        return;

    Quaternion rotation;
    Vector translation(0.0f, 0.0f, 0.0f);
    appearance->getObjectLocomotion(rotation, translation, time);

    if (rotation.w != Quaternion::identity.w || rotation.x != Quaternion::identity.x || rotation.y != Quaternion::identity.y ||
        rotation.z != Quaternion::identity.z)
    {
        Transform rotationTransform;
        rotation.getTransform(&rotationTransform);
        const Transform current = owner->getTransform_o2p();                // +0x50 .. +0x7c
        Transform result;
        result.multiply(current, rotationTransform);
        const Vector oldPosition(current.matrix[0][3], current.matrix[1][3], current.matrix[2][3]);   // +0x5c / +0x6c / +0x7c before the store
        owner->setTransform_o2p(result);                                    // the 12 floats are stored, then vtable +0x58 (positionAndRotationChanged) with the old position
        (void)oldPosition;
    }

    if (translation.x != Vector::zero.x || translation.y != Vector::zero.y || translation.z != Vector::zero.z)
    {
        const Transform &o2p = owner->getTransform_o2p();
        // each component sums z first, then y, then x
        const Vector inParent(f((d(translation.z) * d(o2p.matrix[0][2]) + d(translation.y) * d(o2p.matrix[0][1])) + d(translation.x) * d(o2p.matrix[0][0])),
                              f((d(translation.z) * d(o2p.matrix[1][2]) + d(translation.y) * d(o2p.matrix[1][1])) + d(translation.x) * d(o2p.matrix[1][0])),
                              f((d(translation.z) * d(o2p.matrix[2][2]) + d(translation.y) * d(o2p.matrix[2][1])) + d(translation.x) * d(o2p.matrix[2][0])));
        owner->move_p(inParent);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// action with a transition target / turn state

bool CreatureController::isLocomotionBlockedByAction(bool strict) const
{
    if (!m_animationValid)
        return false;
    SkeletalAppearance2 *const appearance = getSkeletalAppearance();
    if (!appearance)
        return false;
    const TransformAnimationResolver &resolver = appearance->getAnimationResolver();
    if (!resolver.isPrimaryPlayOnceTrackActive())
        return false;
    const int playOnce = resolver.getPrimaryPlayOnceTrackLocomotionPriority();
    const int loop = resolver.getPrimaryLoopTrackLocomotionPriority();
    if (playOnce < loop)
        return false;
    if (!strict)
        return true;
    return getLocomotionPriority() <= playOnce;
}

// no function table entry; called from the player controller: remember the transition target and play the action
void CreatureController::playActionTowardsTarget(const CrcLowerString &actionName, Object *target, int &animationId, bool &animationIsAdd, AnimationNotification *notification)
{
    if (!m_animationValid)
        return;
    *m_transitionWatcher = target;
    if (SkeletalAppearance2 *const appearance = getSkeletalAppearance())
        appearance->getAnimationResolver().playAction(actionName, m_transitionState, m_flag54, notification);
    animationId = m_transitionState;
    animationIsAdd = m_flag54;
    m_hasTransitionTarget = true;                                           // +0x49
}

void CreatureController::clearTransitionTarget()
{
    if (m_transitionWatcher->getPointer())
        *m_transitionWatcher = static_cast<Object *>(0);
    m_hasTransitionTarget = false;
}

// while the action runs the creature turns towards the transition target; when it is over (or no animation blocks the locomotion) the target is dropped
void CreatureController::checkTransitionTarget()
{
    if (!m_animationValid)
        return;
    SkeletalAppearance2 *const appearance = getSkeletalAppearance();
    if (!appearance)
        return;
    if (appearance->getAnimationResolver().hasActionCompleted(m_transitionState, m_flag54))
    {
        clearTransitionTarget();
        return;
    }
    if (!isLocomotionBlockedByAction(false))
    {
        clearTransitionTarget();
        return;
    }
    Object *const target = m_transitionWatcher->getPointer();
    if (!target)
    {
        clearTransitionTarget();
        return;
    }
    const Transform &o2w = target->getTransform_o2w();
    setTurnTarget(Vector(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]));
}

// the turn direction (-1, 0, 1) for the turn animations from the change of the owner's heading since the last frame
void CreatureController::updateTurnState(float time)
{
    if (!m_animationValid)
        return;
    if ((time < 0.0f) != (time == 0.0f))   // nothing for a time that is <= 0 (an unordered time continues)
        return;
    Object *const owner = getOwner();
    if (!owner)
        return;
    const float yaw = CreatureControllerMath::turnYaw(owner->getTransform_o2w());   // fpatan(m02, m22), stored to [ebp - 4]
    CreatureControllerMath::TurnState state;
    state.lastYaw = m_lastYaw;
    state.direction = m_turnDirection;
    state.timer = m_turnTimer;
    const bool setDirection = CreatureControllerMath::turnStep(state, yaw, time, m_turnLogicDisabled, cbHooks().disableCreatureTurningAnimation(),
                                                                CreatureControllerMath::turnThresholdRadiansPerSecond());
    m_lastYaw = state.lastYaw;
    m_turnTimer = state.timer;
    if (setDirection)
    {
        if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(owner))
            appearance->setYawDirection(state.direction);
        m_turnDirection = state.direction;
    }
}
