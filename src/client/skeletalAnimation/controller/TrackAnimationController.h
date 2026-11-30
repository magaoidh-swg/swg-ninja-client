// TrackAnimationController.h -- an animation controller built from tracks (loop / add / action and the two combiner tracks) whose results are
// combined into one pose per transform.
//
// Objects and vtables:
//   TrackAnimationController = TransformAnimationController (0x14 bytes) followed by
//       +0x14 vector<Track *> *   +0x18 vector<TrackIndexResolver> *   +0x1c vector<int> * (physical track per track id)   +0x20 channel
//     slots: 0 deleting dtor, 1 alter, 2 evaluateTransformComponents, 3 getObjectLocomotion, 4-9 inherited,
//     10 asTrackAnimationController
//   Track
//       +0x00 controller   +0x04 PhysicalTrackTemplate *   +0x08 animation being played   +0x0c loop flag   +0x10 vector of queued requests   +0x1c idle flag
//       +0x20 Vector locomotion translation   +0x2c Quaternion locomotion rotation   +0x3c vector<Quaternion> *   +0x40 vector<Vector> * (last evaluated pose)
//       +0x44 id of the current animation (-1)   +0x48 next id to hand out (0)
//   TrackTemplate (vtable, 0x18 bytes: +4 CrcLowerString name, +0x14 AnimationTrackId)
//     LogicalTrackTemplate (0x1c bytes, +0x18 resolver index)
//     PhysicalTrackTemplate (0x3c bytes: +0x18 physical index, +0x1c / +0x28 the post-enter-idle / pre-exit-idle actions, +0x34 AnimationFactory *
//       +0x38 same-track trumping allowed)
//   StateChangeAction (slots: 0 dtor, 1 doAction) -- TrackMapperStateChangeAction (0xc bytes: +4 logical id, +8 target id)
//   AnimationFactory (slots: 0 dtor, 1 fetchSkeletalAnimation) -- AddAnimationFactory and PriorityBlendAnimationFactory
//   AddAnimation and PriorityBlendAnimation: TrackAnimationControllerBlend.cpp
// Static data: the track template vector and name map, the track counts, the ids of the standard tracks and the scratch vectors of
// the message emitter.  install() registers the standard tracks with the ids 0..6: logical_root, logical_primary, loop, add, action, action_combiner,
// add_combiner.
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRACKANIMATIONCONTROLLER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRACKANIMATIONCONTROLLER_H

#include "AnimationTrackId.h"
#include "BasePriorityBlendAnimation.h"
#include "CrcStrings.h"
#include "Quaternion.h"
#include "SkeletalAnimation.h"
#include "TransformAnimationController.h"
#include "Vector.h"

#include <map>
#include <vector>

class AnimationEnvironment;
class AnimationNotification;
class TransformNameMap;

class TrackAnimationController : public TransformAnimationController
{
public:
    class Track;
    class TrackIndexResolver;
    class TrackTemplate;
    class PhysicalTrackTemplate;
    class LogicalTrackTemplate;
    class AnimationFactory;
    class AddAnimationFactory;
    class PriorityBlendAnimationFactory;
    class AddAnimation;
    class PriorityBlendAnimation;
    friend class Track;
    friend class AddAnimation;
    friend class PriorityBlendAnimation;

    enum PlayMode
    {
        PM_queue     = 0,   // appended behind whatever the track plays or has queued
        PM_immediate = 1    // the queue is dropped and the new animation starts now
    };

    enum BlendMode
    {
        BM_noBlend     = 0,
        BM_linearBlend = 1
    };

    // what a track runs when it enters or leaves the idle state
    class StateChangeAction
    {
    public:
        virtual ~StateChangeAction();
        virtual void doAction(TrackAnimationController &owner, Track &affected) const = 0;
    protected:
        StateChangeAction();
    private:
        StateChangeAction(const StateChangeAction &);
        StateChangeAction &operator=(const StateChangeAction &);
    };

    // ---- the track registry (static) -------------------------------------------------------------------------------------------------
    static void install();
    static void remove();                                                                        // ExitChain "TrackAnimationController"
    static bool isInstalled();

    static bool                 getTrackIdByName(const CrcLowerString &name, AnimationTrackId &id);
    static int                  getTrackTemplateCount();
    static int                  getLogicalTrackTemplateCount();
    static int                  getPhysicalTrackTemplateCount();
    static const TrackTemplate &getTrackTemplate(int templateIndex);
    static void registerGlobalPostEnterIdleAction(const AnimationTrackId &physicalId, StateChangeAction *action);
    static void registerGlobalPreExitIdleAction(const AnimationTrackId &physicalId, StateChangeAction *action);

    // ids of the standard tracks, valid once install() ran
    static const AnimationTrackId &getLogicalRootTrackId();
    static const AnimationTrackId &getLogicalPrimaryTrackId();
    static const AnimationTrackId &getLoopTrackId();
    static const AnimationTrackId &getAddTrackId();
    static const AnimationTrackId &getActionTrackId();
    static const AnimationTrackId &getActionCombinerTrackId();
    static const AnimationTrackId &getAddCombinerTrackId();

    // ---- one controller --------------------------------------------------------------------------------------------------------------
    TrackAnimationController(AnimationEnvironment &environment, const TransformNameMap *nameMap, int channelIndex);
    ~TrackAnimationController() override;

    void setLogicalTrackIdMapping(const AnimationTrackId &logicalId, const AnimationTrackId &targetId);
    int  playAnimation(const AnimationTrackId &id, SkeletalAnimation *animation, PlayMode mode, bool looping, BlendMode blend, float blendSeconds,
                       AnimationNotification *listener);
    void stopAnimation(const AnimationTrackId &id);
    int  getMostRecentlyCompletedAnimationId(const AnimationTrackId &id) const;
    bool getCurrentlyPlayingAnimationId(const AnimationTrackId &id, int &playingId) const;
    bool isTrackIdle(const AnimationTrackId &id);
    bool doesTrackHaveLocomotionPriority(const AnimationTrackId &id) const;
    int  getTrackLocomotionPriority(const AnimationTrackId &id) const;
    void disableTrack(const AnimationTrackId &id);
    int  getChannel() const;

    void alter(float elapsed) override;
    void evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation) override;
    void getObjectLocomotion(Quaternion &outRotation, Vector &outTranslation) const override;
    TrackAnimationController *asTrackAnimationController() override;

    const Track *getTrackConstPtr(const AnimationTrackId &id) const;
    const Track &getTrack(const AnimationTrackId &id) const;
    Track       &getTrack(const AnimationTrackId &id);

    // ---- track templates -------------------------------------------------------------------------------------------------------------
    class TrackTemplate
    {
    public:
        virtual ~TrackTemplate();
        virtual bool hasTrackIndexResolver() const = 0;
        virtual int  getTrackIndexResolverIndex() const = 0;
        virtual int  getPhysicalTrackIndex() const = 0;

        const CrcLowerString   &getTrackName() const { return m_trackName; }
        const AnimationTrackId &getTrackId() const { return m_trackId; }
    protected:
        TrackTemplate(const CrcLowerString &name, const AnimationTrackId &id);
    private:
        TrackTemplate(const TrackTemplate &);
        TrackTemplate &operator=(const TrackTemplate &);

        CrcLowerString   m_trackName;    // +0x04
        AnimationTrackId m_trackId;      // +0x14
    };

    // a track that only names another track (through a TrackIndexResolver of the controller)
    class LogicalTrackTemplate : public TrackTemplate
    {
    public:
        LogicalTrackTemplate(const CrcLowerString &name, const AnimationTrackId &id, int resolverSlot);
        bool hasTrackIndexResolver() const override;                                             // yes
        int  getTrackIndexResolverIndex() const override;
        int  getPhysicalTrackIndex() const override;
    private:
        int m_resolverIndex;             // +0x18
    };

    // a track that owns a Track object in every controller
    class PhysicalTrackTemplate : public TrackTemplate
    {
    public:
        using ActionList = std::vector<StateChangeAction *>;

        PhysicalTrackTemplate(const CrcLowerString &name, const AnimationTrackId &id, int physicalSlot, AnimationFactory *initialAnimationSource,
                              bool trumpingAllowed);
        ~PhysicalTrackTemplate() override;

        void addPostEnterIdleAction(StateChangeAction *action) { m_postEnterIdleActions.push_back(action); }
        void addPreExitIdleAction(StateChangeAction *action) { m_preExitIdleActions.push_back(action); }
        const ActionList &getPostEnterIdleActions() const { return m_postEnterIdleActions; }
        const ActionList &getPreExitIdleActions() const { return m_preExitIdleActions; }
        bool getAllowSameTrackTrumping() const { return m_allowSameTrackTrumping; }

        SkeletalAnimation *fetchInitialAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController) const;

        bool hasTrackIndexResolver() const override;
        int  getTrackIndexResolverIndex() const override;
        int  getPhysicalTrackIndex() const override;
    private:
        int               m_physicalTrackIndex;       // +0x18
        ActionList        m_postEnterIdleActions;     // +0x1c
        ActionList        m_preExitIdleActions;       // +0x28
        AnimationFactory *m_animationFactory;         // +0x34
        bool              m_allowSameTrackTrumping;   // +0x38
    };

    // per controller and logical track: the track the logical track currently stands for
    class TrackIndexResolver
    {
    public:
        TrackIndexResolver() : m_targetTrackId(AnimationTrackId::cms_invalid) {}
        void setTargetTrackId(const AnimationTrackId &target) { m_targetTrackId = target; }
        const AnimationTrackId &getTargetTrackId() const { return m_targetTrackId; }
        int  getPhysicalTrackIndex(const std::vector<TrackIndexResolver> &allResolvers) const;
    private:
        AnimationTrackId m_targetTrackId;
    };

    // the idle action that re-points a logical track
    class TrackMapperStateChangeAction : public StateChangeAction
    {
    public:
        TrackMapperStateChangeAction(const AnimationTrackId &logicalId, const AnimationTrackId &targetId);
        void doAction(TrackAnimationController &owner, Track &affected) const override;
    private:
        AnimationTrackId m_logicalTrackId;   // +4
        AnimationTrackId m_mapToTrackId;     // +8
    };

    // ---- animation factories of the combiner tracks -------------------------------------------------------------------------------------
    class AnimationFactory
    {
    public:
        virtual ~AnimationFactory();
        virtual SkeletalAnimation *fetchSkeletalAnimation(const TransformNameMap &nameMap, TrackAnimationController &owner) const = 0;
    };

    class AddAnimationFactory : public AnimationFactory
    {
    public:
        AddAnimationFactory(const AnimationTrackId &baseId, const AnimationTrackId &addId);
        SkeletalAnimation *fetchSkeletalAnimation(const TransformNameMap &nameMap, TrackAnimationController &owner) const override;
    private:
        AnimationTrackId m_trackId1;   // +4
        AnimationTrackId m_trackId2;   // +8
    };

    class PriorityBlendAnimationFactory : public AnimationFactory
    {
    public:
        PriorityBlendAnimationFactory(const AnimationTrackId &firstId, const AnimationTrackId &secondId);
        SkeletalAnimation *fetchSkeletalAnimation(const TransformNameMap &nameMap, TrackAnimationController &owner) const override;
    private:
        AnimationTrackId m_trackId1;   // +4
        AnimationTrackId m_trackId2;   // +8
    };

    // ---- one track: what plays, what waits, the idle hooks, the last pose it produced (TrackAnimationControllerTrack.cpp) ------------
    class Track
    {
    public:
        Track(TrackAnimationController &owner, const PhysicalTrackTemplate &trackTemplate);
        ~Track();

        void alter(float elapsed, bool emitMessages = true);
        void evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation);
        void getMostRecentAnimationTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation);
        void getObjectLocomotion(Quaternion &outRotation, Vector &outTranslation) const;

        int  playAnimation(SkeletalAnimation *animation, PlayMode mode, bool looping, BlendMode blend, float blendSeconds,
                           AnimationNotification *listener);
        void stopAnimation();
        int  getMostRecentlyCompletedAnimationId() const;
        bool getCurrentlyPlayingAnimationId(int &playingId) const;

        bool isIdle() const { return m_idle; }
        SkeletalAnimation *fetchCurrentAnimation() const
        {
            if (m_playing != nullptr)
                m_playing->fetch();
            return m_playing;
        }
        const Track     &getLocomotionPriorityTrack() const;
        const CrcString &getTrackName() const;

        SkeletalAnimation *getCurrentAnimationForTesting() const { return m_playing; }
        int getQueueLengthForTesting() const { return static_cast<int>(m_waiting.size()); }

    private:
        // one queued request (0x14 bytes; takes a reference on the animation)
        struct Pending
        {
            Pending(SkeletalAnimation *queued, bool looping, BlendMode blend, float blendSeconds, int requestId);
            SkeletalAnimation *animation;    // +0x00
            bool               loop;         // +0x04
            BlendMode          blendMode;    // +0x08
            float              blendTime;    // +0x0c
            int                id;           // +0x10
        };

        Track(const Track &);
        Track &operator=(const Track &);

        void dropQueue();
        void advanceQueue();
        void startPlaying(SkeletalAnimation *animation, bool looping, BlendMode blend, float blendSeconds, int requestId);
        void leaveIdle();
        void enterIdle();
        void restartWithInitialAnimation();

        TrackAnimationController    &m_owner;            // +0x00
        const PhysicalTrackTemplate &m_template;         // +0x04
        SkeletalAnimation           *m_playing;          // +0x08
        bool                         m_looping;          // +0x0c
        std::vector<Pending *>       m_waiting;          // +0x10
        bool                         m_idle;             // +0x1c
        Vector                       m_stepTranslation;  // +0x20
        Quaternion                   m_stepRotation;     // +0x2c
        std::vector<Quaternion>     *m_lastRotations;    // +0x3c
        std::vector<Vector>         *m_lastTranslations; // +0x40
        int                          m_playingId;        // +0x44
        int                          m_nextId;           // +0x48
    };

    // ---- the combiner animations (TrackAnimationControllerBlend.cpp) -----------------------------------------------------------------
    // add combiner: the base track's pose with the add track's pose applied on top
    class AddAnimation : public SkeletalAnimation
    {
    public:
        AddAnimation(const TransformNameMap &nameMap, TrackAnimationController &owner, const AnimationTrackId &baseId, const AnimationTrackId &addId);

        bool  alterSingleCycle(float elapsed, SkeletalAnimation *&replacement, float &leftover) override;
        void  startNewCycle() override;
        int   getTransformCount() const override;
        void  evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation) override;
        int   getTransformPriority(int transformIndex) const override;
        int   getLocomotionPriority() const override;
        void  getScaledLocomotion(Quaternion &outRotation, Vector &outTranslation) const override;
        float getCycleScaledLocomotionDistance() const override;
        int   getFrameCount() const override;
        float getRecordedFramesPerSecond() const override;
        void  setPlaybackFramesPerSecond(float framesPerSecond) override;
        float getPlaybackFramesPerSecond() const override;
        int   getMessageCount() const override;
        const CrcLowerString &getMessageName(int messageIndex) const override;
        void  getSignaledMessages(std::vector<int> &indices, std::vector<float> &ages) const override;
        SkeletalAnimation *resolveSkeletalAnimation() override;
        virtual void setFrameNumber(float frame);                                                // a virtual of its own; empty
    protected:
        ~AddAnimation() override;
    private:
        int                       m_transformCount;   // +0x10
        TrackAnimationController &m_controller;       // +0x14
        AnimationTrackId          m_trackId1;         // +0x18
        AnimationTrackId          m_trackId2;         // +0x1c
        SkeletalAnimation        *m_animation1;       // +0x20
        SkeletalAnimation        *m_animation2;       // +0x24
    };

    // action combiner: a per-transform priority blend of two tracks
    class PriorityBlendAnimation : public BasePriorityBlendAnimation
    {
    public:
        PriorityBlendAnimation(const TransformNameMap &nameMap, TrackAnimationController &owner, const AnimationTrackId &firstId,
                               const AnimationTrackId &secondId);
        const Track &getLocomotionPriorityTrack() const;
        void startNewCycle() override;
    protected:
        ~PriorityBlendAnimation() override;
        int                      getAnimationCount() const override;
        const SkeletalAnimation *getAnimation(int componentIndex) const override;
        SkeletalAnimation       *getAnimation(int componentIndex) override;
        bool doAlterSingleCycle(float elapsed, SkeletalAnimation *&replacement, float &leftover) override;
        void doEvaluateTransformComponents(int componentIndex, int transformIndex, Quaternion &outRotation, Vector &outTranslation) override;
    private:
        bool readyToDisableTrack() const;
        void disableTrack();

        TrackAnimationController &m_controller;          // +0x18
        AnimationTrackId          m_trackId1;            // +0x1c
        AnimationTrackId          m_trackId2;            // +0x20
        Track                    *m_track1;              // +0x24
        Track                    *m_track2;              // +0x28
        int                       m_optionalTrackIndex;  // +0x2c
    };

private:
    TrackAnimationController(const TrackAnimationController &);
    TrackAnimationController &operator=(const TrackAnimationController &);

    static const AnimationTrackId &registerPhysicalTrack(const CrcLowerString &name, AnimationFactory *initialAnimationSource, bool trumpingAllowed);
    static const AnimationTrackId &registerLogicalTrack(const CrcLowerString &name);

    void initializePhysicalTrackMap();
    void updatePhysicalTrackMap();
    void emitAnimationMessages(SkeletalAnimation &source) const;
    void validateChannelIndex() const;

    std::vector<Track *>            *m_tracks;               // +0x14
    std::vector<TrackIndexResolver> *m_trackIndexResolvers;  // +0x18
    std::vector<int>                *m_physicalTrackMap;     // +0x1c
    int                              m_channel;              // +0x20
};

#endif
