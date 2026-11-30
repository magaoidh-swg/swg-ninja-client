// StateHierarchyAnimationController.h -- animation controller driven by the animation state hierarchy (.ash) and the logical animation table (.lat): plays the loop
// animation of the current state, the transition animations between states and the actions of the states on a TrackAnimationController.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_STATEHIERARCHYANIMATIONCONTROLLER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_STATEHIERARCHYANIMATIONCONTROLLER_H

#include "AnimationStatePath.h"
#include "AnimationTrackId.h"
#include "TransformAnimationController.h"

class AnimationNotification;
class AnimationStateHierarchyTemplate;
class LogicalAnimationTableTemplate;
class SkeletalAnimation;
class TrackAnimationController;

class StateHierarchyAnimationController : public TransformAnimationController
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    StateHierarchyAnimationController(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap, const AnimationStateHierarchyTemplate *hierarchyTemplate,
                                      const LogicalAnimationTableTemplate *latTemplate, int channel, const AnimationStatePath &initialPath);
    virtual ~StateHierarchyAnimationController();

    virtual void alter(float time);
    virtual void evaluateTransformComponents(int localTransformIndex, Quaternion &rotation, Vector &translation);
    virtual void getObjectLocomotion(Quaternion &rotation, Vector &translation) const;
    virtual int  addAnimationMessageListener(AnimationMessageCallback callback, void *context);
    virtual void removeAnimationMessageListener(int listenerId);
    virtual const StateHierarchyAnimationController *asStateHierarchyAnimationController() const;
    virtual StateHierarchyAnimationController       *asStateHierarchyAnimationController();
    virtual TrackAnimationController                *asTrackAnimationController();

    // skipTraversal: get into the new state without the transition animations; skipWithDelay (only with skipTraversal) defers the new loop animation by the blend time
    void setDestinationState(const AnimationStatePath &destinationState, bool skipTraversal = false, bool skipWithDelay = true);
    const AnimationStatePath &getDestinationPath() const;
    void playAction(const CrcLowerString &actionName, const AnimationEnvironment &animationEnvironment, int &animationId, bool &animationIsAdd,
                    AnimationNotification *notification);
    void stopAction(int animationId, bool animationIsAdd);
    bool hasActionCompleted(int animationId, bool animationIsAdd) const;
    bool isPlayOnceTrackActive() const;
    int  getLoopTrackLocomotionPriority() const;
    int  getPlayOnceTrackLocomotionPriority() const;
    SkeletalAnimation *fetchAnimationForAction(const CrcLowerString &actionName, const AnimationEnvironment &animationEnvironment);

    TrackAnimationController &getTrackAnimationController() { return *m_trackAnimationController; }
    const AnimationStateHierarchyTemplate *getHierarchyTemplate() const { return m_hierarchyTemplate; }
    const LogicalAnimationTableTemplate   *getLogicalAnimationTableTemplate() const { return m_latTemplate; }
    const CrcString *getDeferredLoopAnimationName() const { return m_deferredLoopAnimationName; }
    float            getDeferredPlayTimeRemaining() const { return m_deferredPlayTimeRemaining; }

private:
    StateHierarchyAnimationController(const StateHierarchyAnimationController &);
    StateHierarchyAnimationController &operator=(const StateHierarchyAnimationController &);

    void playAnimation(const AnimationTrackId &trackId, const CrcString &logicalAnimationName, bool playImmediately, bool doBlend, bool playLooping, bool fallbackToDefault,
                       int &animationId, AnimationNotification *notification);
    bool lookupAnimationNameForAction(const CrcLowerString &actionName, const AnimationEnvironment &animationEnvironment, const CrcLowerString *&logicalAnimationName,
                                      bool &playOnAddTrack) const;
    SkeletalAnimation *fetchAnimation(const CrcString &logicalAnimationName);
    void requestDeferredLoopAnimation(const CrcString &logicalAnimationName, float waitTime);

    const AnimationStateHierarchyTemplate *m_hierarchyTemplate;        // +0x14
    const LogicalAnimationTableTemplate   *m_latTemplate;              // +0x18
    AnimationStatePath                    *m_currentState;             // +0x1c
    TrackAnimationController              *m_trackAnimationController; // +0x20
    const CrcString                       *m_deferredLoopAnimationName;   // +0x24
    float                                  m_deferredPlayTimeRemaining;   // +0x28
};

#endif
