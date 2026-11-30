// StateHierarchyAnimationController.cpp -- see StateHierarchyAnimationController.h for the class description.
// The release build of the original logs nothing here except the install warning.
#include "StateHierarchyAnimationController.h"

#include "AnimationAction.h"
#include "AnimationNotification.h"
#include "AnimationState.h"
#include "AnimationStateHierarchyTemplate.h"
#include "AnimationStateLink.h"
#include "BasePriorityBlendAnimation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LogicalAnimationTableTemplate.h"
#include "SkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "TrackAnimationController.h"

namespace
{
    // the static names of the original (ConstCharCrcLowerString objects)
    const ConstCharCrcLowerString s_fallbackAnimation("default");
    const ConstCharCrcLowerString s_actionTrack("action");
    const ConstCharCrcLowerString s_addTrack("add");
    const ConstCharCrcLowerString s_loopTrack("loop");

    // the ids install() looks up for those names
    AnimationTrackId s_loopTrackId;
    AnimationTrackId s_actionTrackId;
    AnimationTrackId s_addTrackId;

    bool s_controllerTypeReady = false;

    constexpr float kTransitionBlendSeconds = 0.15f;

    // a link contributes a transition animation when it has one (vtable +8) and its name (+0xc) is not empty
    const CrcLowerString *transitionOf(const AnimationStateLink &link)
    {
        if (!link.hasTransitionLogicalAnimation())
            return nullptr;
        const CrcLowerString &name = link.getTransitionLogicalAnimationName();
        const char *const text = name.getString();
        return (text != nullptr && *text != '\0') ? &name : nullptr;
    }

    void lookUpTrack(const ConstCharCrcLowerString &name, AnimationTrackId &id)
    {
        if (!TrackAnimationController::getTrackIdByName(name, id))
            Warning("failed to lookup track id for [%s].", name.getString());
    }

    const AnimationTrackId &trackFor(bool additive)
    {
        return additive ? s_addTrackId : s_actionTrackId;
    }
}

// the loop, action and add track ids (a warning for each one that is missing), the flag, the ExitChain entry
void StateHierarchyAnimationController::install()
{
    lookUpTrack(s_loopTrack, s_loopTrackId);
    lookUpTrack(s_actionTrack, s_actionTrackId);
    lookUpTrack(s_addTrack, s_addTrackId);
    s_controllerTypeReady = true;
    ExitChain::add(&StateHierarchyAnimationController::remove, "StateHierarchyAnimationController");
}

void StateHierarchyAnimationController::remove()
{
    s_controllerTypeReady = false;
}

bool StateHierarchyAnimationController::isInstalled()
{
    return s_controllerTypeReady;
}

// both templates gain a reference, the start path is copied, and the start state's logical animation is played on the loop track
// (immediately, no blend, looping, "default" as the fallback)
StateHierarchyAnimationController::StateHierarchyAnimationController(AnimationEnvironment &environment, const TransformNameMap &nameMap,
                                                                     const AnimationStateHierarchyTemplate *hierarchy, const LogicalAnimationTableTemplate *table,
                                                                     int channelIndex, const AnimationStatePath &startPath)
    : TransformAnimationController(environment, &nameMap),
      m_hierarchyTemplate(hierarchy),
      m_latTemplate(table),
      m_currentState(new AnimationStatePath()),
      m_trackAnimationController(new TrackAnimationController(environment, &nameMap, channelIndex)),
      m_deferredLoopAnimationName(nullptr),
      m_deferredPlayTimeRemaining(0.0f)
{
    if (m_hierarchyTemplate != nullptr)
        m_hierarchyTemplate->fetch();
    if (m_latTemplate != nullptr)
        m_latTemplate->fetch();

    startPath.copyTo(*m_currentState);

    if (m_hierarchyTemplate == nullptr)
        return;
    const AnimationState *const startState = m_hierarchyTemplate->getConstAnimationState(*m_currentState);
    if (startState == nullptr)
        return;

    int ignoredId = 0;
    playAnimation(s_loopTrackId, startState->getLogicalAnimationName(), true, false, true, true, ignoredId, nullptr);
}

// the owned track controller and path, then the template references
StateHierarchyAnimationController::~StateHierarchyAnimationController()
{
    delete m_trackAnimationController;
    delete m_currentState;

    if (m_latTemplate != nullptr)
    {
        const LogicalAnimationTableTemplate *const table = m_latTemplate;
        m_latTemplate = nullptr;
        table->release();
    }
    if (m_hierarchyTemplate != nullptr)
    {
        const AnimationStateHierarchyTemplate *const hierarchy = m_hierarchyTemplate;
        m_hierarchyTemplate = nullptr;
        hierarchy->release();
    }
}

// a pending loop animation counts down; "fsub dt / fst / fcomp 0.0 / test ah,0x41 / jp" starts it once the unrounded remainder is zero or
// below (NaN keeps waiting).  Then the tracks advance.
void StateHierarchyAnimationController::alter(float elapsed)
{
    if (m_deferredLoopAnimationName != nullptr)
    {
        const double left = static_cast<double>(m_deferredPlayTimeRemaining) - elapsed;
        m_deferredPlayTimeRemaining = static_cast<float>(left);
        if (left <= 0.0)
        {
            int ignoredId = 0;
            playAnimation(s_loopTrackId, *m_deferredLoopAnimationName, true, false, true, true, ignoredId, nullptr);
            m_deferredLoopAnimationName = nullptr;
        }
    }
    m_trackAnimationController->alter(elapsed);
}

void StateHierarchyAnimationController::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    m_trackAnimationController->evaluateTransformComponents(transformIndex, outRotation, outTranslation);
}

void StateHierarchyAnimationController::getObjectLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    m_trackAnimationController->getObjectLocomotion(outRotation, outTranslation);
}

int StateHierarchyAnimationController::addAnimationMessageListener(AnimationMessageCallback listener, void *listenerContext)
{
    return m_trackAnimationController->addAnimationMessageListener(listener, listenerContext);
}

void StateHierarchyAnimationController::removeAnimationMessageListener(int listenerId)
{
    m_trackAnimationController->removeAnimationMessageListener(listenerId);
}

const StateHierarchyAnimationController *StateHierarchyAnimationController::asStateHierarchyAnimationController() const
{
    return this;
}

StateHierarchyAnimationController *StateHierarchyAnimationController::asStateHierarchyAnimationController()
{
    return this;
}

// the owned track controller
TrackAnimationController *StateHierarchyAnimationController::asTrackAnimationController()
{
    return m_trackAnimationController;
}

// moves the controller to `destination`.  Nothing happens without both templates, for the current path, or for a path the hierarchy
// does not know.  Skipping the traversal jumps straight to the destination's loop animation (deferred by the blend time when asked to).  Otherwise the
// state graph is walked: up from the current state towards the common ancestor (a link that leads down towards the destination ends the climb early),
// then down to the destination; every link passed contributes its transition animation to the action track (the first one interrupts, later ones queue,
// all blended).  The destination's loop animation then waits for the blend time.
void StateHierarchyAnimationController::setDestinationState(const AnimationStatePath &destination, bool skipTraversal, bool skipWithDelay)
{
    if (m_hierarchyTemplate == nullptr || m_latTemplate == nullptr)
        return;
    if (destination == *m_currentState)
        return;
    const AnimationState *const target = m_hierarchyTemplate->getConstAnimationState(destination);
    if (target == nullptr)
        return;

    if (skipTraversal)
    {
        destination.copyTo(*m_currentState);
        if (skipWithDelay)
        {
            requestDeferredLoopAnimation(target->getLogicalAnimationName(), BasePriorityBlendAnimation::getBlendTime());
        }
        else
        {
            int ignoredId = 0;
            playAnimation(s_loopTrackId, target->getLogicalAnimationName(), true, false, true, true, ignoredId, nullptr);
        }
        return;
    }

    int transitionsPlayed = 0;
    const auto playTransition = [&](const AnimationStateLink &link)
    {
        const CrcLowerString *const transition = transitionOf(link);
        if (transition == nullptr)
            return;
        int ignoredId = 0;
        playAnimation(s_actionTrackId, *transition, transitionsPlayed < 1, true, false, false, ignoredId, nullptr);
        ++transitionsPlayed;
    };

    const int shared      = AnimationStatePath::getCommonPathLength(*m_currentState, destination);
    const int fromDepth   = m_currentState->getPathLength();
    const int targetDepth = destination.getPathLength();

    const AnimationState *focus = m_hierarchyTemplate->getConstAnimationState(*m_currentState);
    if (focus == nullptr)
        return;

    // climb: at each depth first look for a link straight towards the destination (deepest first), then for a link to an ancestor
    int descendFrom = shared;
    bool tookShortcut = false;
    for (int depth = fromDepth; depth > shared && !tookShortcut; --depth)
    {
        for (int toward = targetDepth; toward > shared; --toward)
        {
            const AnimationStateLink *const link = focus->getConstLink(destination, toward);
            if (link == nullptr)
                continue;
            focus        = m_hierarchyTemplate->getConstAnimationState(destination, toward);
            descendFrom  = toward;
            tookShortcut = true;
            playTransition(*link);
            break;
        }
        if (tookShortcut)
            break;

        for (int upTo = shared; upTo < depth; ++upTo)
        {
            const AnimationStateLink *const link = focus->getConstLink(*m_currentState, upTo);
            if (link == nullptr)
                continue;
            // walk the focus up to the linked ancestor
            for (int steps = depth - upTo; steps > 0; --steps)
            {
                focus = focus->getConstParentState();
                if (focus == nullptr)
                    return;
            }
            depth = upTo + 1;          // the loop's decrement continues at the ancestor's depth
            playTransition(*link);
            break;
        }
    }

    // descend: from the current depth, jump along the deepest link that leads towards the destination
    for (int depth = descendFrom; depth < targetDepth; ++depth)
    {
        for (int toward = targetDepth; toward > depth; --toward)
        {
            const AnimationStateLink *const link = focus->getConstLink(destination, toward);
            if (link == nullptr)
                continue;
            focus = m_hierarchyTemplate->getConstAnimationState(destination, toward);
            depth = toward - 1;        // continues right after the state reached
            playTransition(*link);
            break;
        }
    }

    destination.copyTo(*m_currentState);
    requestDeferredLoopAnimation(target->getLogicalAnimationName(), BasePriorityBlendAnimation::getBlendTime());
}

const AnimationStatePath &StateHierarchyAnimationController::getDestinationPath() const
{
    return *m_currentState;
}

// the action's animation goes to the add or the action track: immediately, blended, once, no fallback
void StateHierarchyAnimationController::playAction(const CrcLowerString &actionName, const AnimationEnvironment &environment, int &animationId, bool &animationIsAdd,
                                                   AnimationNotification *listener)
{
    const CrcLowerString *animationName = nullptr;
    if (!lookupAnimationNameForAction(actionName, environment, animationName, animationIsAdd))
        return;
    playAnimation(trackFor(animationIsAdd), *animationName, true, true, false, false, animationId, listener);
}

// only the request that is still playing on its track is stopped
void StateHierarchyAnimationController::stopAction(int animationId, bool animationIsAdd)
{
    const AnimationTrackId &track = trackFor(animationIsAdd);
    int playingId = -1;
    if (m_trackAnimationController->getCurrentlyPlayingAnimationId(track, playingId) && playingId == animationId)
        m_trackAnimationController->stopAnimation(track);
}

bool StateHierarchyAnimationController::hasActionCompleted(int animationId, bool animationIsAdd) const
{
    const int lastFinished = m_trackAnimationController->getMostRecentlyCompletedAnimationId(trackFor(animationIsAdd));
    return animationId <= lastFinished;
}

bool StateHierarchyAnimationController::isPlayOnceTrackActive() const
{
    return !m_trackAnimationController->isTrackIdle(s_actionTrackId);
}

int StateHierarchyAnimationController::getLoopTrackLocomotionPriority() const
{
    return m_trackAnimationController->getTrackLocomotionPriority(s_loopTrackId);
}

int StateHierarchyAnimationController::getPlayOnceTrackLocomotionPriority() const
{
    return m_trackAnimationController->getTrackLocomotionPriority(s_actionTrackId);
}

SkeletalAnimation *StateHierarchyAnimationController::fetchAnimationForAction(const CrcLowerString &actionName, const AnimationEnvironment &environment)
{
    const CrcLowerString *animationName = nullptr;
    bool additive = false;
    if (!lookupAnimationNameForAction(actionName, environment, animationName, additive))
        return nullptr;
    return fetchAnimation(*animationName);
}

// the named animation (or, when allowed, "default") goes to the track controller; the track keeps its own reference
void StateHierarchyAnimationController::playAnimation(const AnimationTrackId &track, const CrcString &animationName, bool interrupt, bool blend, bool looping,
                                                      bool allowFallback, int &animationId, AnimationNotification *listener)
{
    SkeletalAnimation *animation = fetchAnimation(animationName);
    if (animation == nullptr)
    {
        if (!allowFallback)
            return;
        animation = fetchAnimation(s_fallbackAnimation);
        if (animation == nullptr)
            return;
    }

    const TrackAnimationController::PlayMode  mode      = interrupt ? TrackAnimationController::PM_immediate : TrackAnimationController::PM_queue;
    const TrackAnimationController::BlendMode blendMode = blend ? TrackAnimationController::BM_linearBlend : TrackAnimationController::BM_noBlend;
    const float                               blendTime = blend ? kTransitionBlendSeconds : 0.0f;

    animationId = m_trackAnimationController->playAnimation(track, animation, mode, looping, blendMode, blendTime, listener);
    animation->release();
}

// the action is looked for in the current state and then in each ancestor; the first state that has it decides the logical animation
// and whether it plays on the add track
bool StateHierarchyAnimationController::lookupAnimationNameForAction(const CrcLowerString &actionName, const AnimationEnvironment &environment,
                                                                     const CrcLowerString *&animationName, bool &additive) const
{
    if (m_hierarchyTemplate == nullptr)
        return false;

    animationName = nullptr;
    additive      = false;
    for (const AnimationState *state = m_hierarchyTemplate->getConstAnimationState(*m_currentState); state != nullptr; state = state->getConstParentState())
    {
        const AnimationAction *const action = state->getConstActionByName(actionName);
        if (action == nullptr)
            continue;
        animationName = &action->getLogicalAnimationName(environment);
        additive      = action->shouldApplyAnimationAsAdd(environment);
        break;
    }
    return animationName != nullptr;
}

// an instance of the table's template for the name (the template reference is dropped again)
SkeletalAnimation *StateHierarchyAnimationController::fetchAnimation(const CrcString &animationName)
{
    if (m_latTemplate == nullptr)
        return nullptr;
    const SkeletalAnimationTemplate *const source = m_latTemplate->fetchConstAnimationTemplate(animationName);
    if (source == nullptr)
        return nullptr;
    SkeletalAnimation *const instance = source->fetchSkeletalAnimation(getAnimationEnvironment(), getTransformNameMap());
    source->release();
    return instance;
}

void StateHierarchyAnimationController::requestDeferredLoopAnimation(const CrcString &animationName, float delaySeconds)
{
    m_deferredLoopAnimationName = &animationName;
    m_deferredPlayTimeRemaining = delaySeconds;
}
