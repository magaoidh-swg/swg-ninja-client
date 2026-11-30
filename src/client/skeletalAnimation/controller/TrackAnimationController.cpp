// TrackAnimationController.cpp -- see TrackAnimationController.h for the description of the class family.
#include "TrackAnimationController.h"
#include "AnimationControllerHooks.h"
#include "AnimationEnvironment.h"
#include "AnimationNotification.h"
#include "ConfigClientSkeletalAnimation.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "Object.h"
#include "SkeletalAnimationCommon.h"
#include <algorithm>
#include <limits>

namespace
{
    // the ordering of the track template map: CrcString::operator< on the track names (the key is a pointer to the name inside the template)
    struct TrackNameLess
    {
        bool operator()(const CrcLowerString *a, const CrcLowerString *b) const { return *a < *b; }
    };
    typedef std::map<const CrcLowerString *, TrackAnimationController::TrackTemplate *, TrackNameLess> TrackTemplateMap;

    // static state of the class
    bool                                                   s_installed = false;
    std::vector<TrackAnimationController::TrackTemplate *> s_trackTemplates;
    TrackTemplateMap                                      *s_trackTemplateMap = nullptr;
    AnimationTrackId                                       s_loopTrackId;
    AnimationTrackId                                       s_addTrackId;
    AnimationTrackId                                       s_actionTrackId;
    AnimationTrackId                                       s_addCombinerTrackId;
    AnimationTrackId                                       s_actionCombinerTrackId;
    AnimationTrackId                                       s_logicalRootTrackId;
    AnimationTrackId                                       s_logicalPrimaryTrackId;
    int                                                    s_physicalTrackCount = 0;
    int                                                    s_logicalTrackCount = 0;
    std::vector<AnimationTrackId>                          s_logicalTrackIdByResolverIndex;
    std::vector<const CrcLowerString *>                    s_emittedMessageNames;
    std::vector<int>                                       s_emittedMessageIndices;
    std::vector<int>                                       s_physicalTrackTemplateByTrackIndex;
    std::vector<float>                                     s_elapsedTimeSinceMessageTriggers;
    bool                                                   s_logAnimationMessages = false;
    bool                                                   s_logUnappliedAnimationTime = false;
    int                                                    s_maxAnimationChannelCount = 0;

    // the track names (static ConstCharCrcLowerString objects of the original: "action_combiner", "logical_root"
    // "logical_primary", "add_combiner" and the string literals "loop" / "add" / "action")
    const ConstCharCrcLowerString cms_loopTrackName("loop");
    const ConstCharCrcLowerString cms_addTrackName("add");
    const ConstCharCrcLowerString cms_actionTrackName("action");
    const ConstCharCrcLowerString cms_addCombinerTrackName("add_combiner");
    const ConstCharCrcLowerString cms_actionCombinerTrackName("action_combiner");
    const ConstCharCrcLowerString cms_logicalRootTrackName("logical_root");
    const ConstCharCrcLowerString cms_logicalPrimaryTrackName("logical_primary");

    const char *const kCharacterSection = "ClientSkeletalAnimation/Character";
}

// ----------------------------------------------------------------------------------------------------------------------
// StateChangeAction / TrackMapperStateChangeAction
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::StateChangeAction::StateChangeAction() {}
TrackAnimationController::StateChangeAction::~StateChangeAction() {}

TrackAnimationController::TrackMapperStateChangeAction::TrackMapperStateChangeAction(const AnimationTrackId &logicalTrackId, const AnimationTrackId &mapToTrackId)
    : StateChangeAction(), m_logicalTrackId(logicalTrackId), m_mapToTrackId(mapToTrackId)
{
}

// only re-maps the logical track
void TrackAnimationController::TrackMapperStateChangeAction::doAction(TrackAnimationController &controller, Track &) const
{
    controller.setLogicalTrackIdMapping(m_logicalTrackId, m_mapToTrackId);
}

// ----------------------------------------------------------------------------------------------------------------------
// TrackTemplate family
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::TrackTemplate::TrackTemplate(const CrcLowerString &trackName, const AnimationTrackId &trackId) : m_trackName(trackName), m_trackId(trackId) {}
TrackAnimationController::TrackTemplate::~TrackTemplate() {}

TrackAnimationController::LogicalTrackTemplate::LogicalTrackTemplate(const CrcLowerString &trackName, const AnimationTrackId &trackId, int resolverIndex)
    : TrackTemplate(trackName, trackId), m_resolverIndex(resolverIndex)
{
}
bool TrackAnimationController::LogicalTrackTemplate::hasTrackIndexResolver() const { return true; }
int  TrackAnimationController::LogicalTrackTemplate::getTrackIndexResolverIndex() const { return m_resolverIndex; }
int  TrackAnimationController::LogicalTrackTemplate::getPhysicalTrackIndex() const { return 0; }

TrackAnimationController::PhysicalTrackTemplate::PhysicalTrackTemplate(const CrcLowerString &trackName, const AnimationTrackId &trackId, int physicalTrackIndex,
                                                                       AnimationFactory *animationFactory, bool allowSameTrackTrumping)
    : TrackTemplate(trackName, trackId), m_physicalTrackIndex(physicalTrackIndex), m_postEnterIdleActions(), m_preExitIdleActions(),
      m_animationFactory(animationFactory), m_allowSameTrackTrumping(allowSameTrackTrumping)
{
}

TrackAnimationController::PhysicalTrackTemplate::~PhysicalTrackTemplate()
{
    delete m_animationFactory;
    for (size_t i = 0; i < m_postEnterIdleActions.size(); ++i)
        delete m_postEnterIdleActions[i];
    for (size_t i = 0; i < m_preExitIdleActions.size(); ++i)
        delete m_preExitIdleActions[i];
}

SkeletalAnimation *TrackAnimationController::PhysicalTrackTemplate::fetchInitialAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController) const
{
    if (m_animationFactory)
        return m_animationFactory->fetchSkeletalAnimation(transformNameMap, animationController);
    return nullptr;
}

bool TrackAnimationController::PhysicalTrackTemplate::hasTrackIndexResolver() const { return false; }
int  TrackAnimationController::PhysicalTrackTemplate::getTrackIndexResolverIndex() const { return 0; }            // the original returns 0 without a check
int  TrackAnimationController::PhysicalTrackTemplate::getPhysicalTrackIndex() const { return m_physicalTrackIndex; }

int TrackAnimationController::TrackIndexResolver::getPhysicalTrackIndex(const std::vector<TrackIndexResolver> &trackIndexResolvers) const
{
    AnimationTrackId lookupTrackId = m_targetTrackId;
    int loopCount = 0;
    do
    {
        const TrackTemplate &trackTemplate = getTrackTemplate(lookupTrackId.getTrackIdValue());
        if (!trackTemplate.hasTrackIndexResolver())
            return trackTemplate.getPhysicalTrackIndex();
        lookupTrackId = trackIndexResolvers[static_cast<size_t>(trackTemplate.getTrackIndexResolverIndex())].m_targetTrackId;
        ++loopCount;
    } while (loopCount < getLogicalTrackTemplateCount());
    return 0;
}

// ----------------------------------------------------------------------------------------------------------------------
// AnimationFactory family
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::AnimationFactory::~AnimationFactory() {}

TrackAnimationController::AddAnimationFactory::AddAnimationFactory(const AnimationTrackId &trackId1, const AnimationTrackId &trackId2) : m_trackId1(trackId1), m_trackId2(trackId2) {}

// new AddAnimation, refcount 1
SkeletalAnimation *TrackAnimationController::AddAnimationFactory::fetchSkeletalAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController) const
{
    SkeletalAnimation *const animation = new AddAnimation(transformNameMap, animationController, m_trackId1, m_trackId2);
    animation->fetch();
    return animation;
}

TrackAnimationController::PriorityBlendAnimationFactory::PriorityBlendAnimationFactory(const AnimationTrackId &trackId1, const AnimationTrackId &trackId2)
    : m_trackId1(trackId1), m_trackId2(trackId2)
{
}

SkeletalAnimation *TrackAnimationController::PriorityBlendAnimationFactory::fetchSkeletalAnimation(const TransformNameMap &transformNameMap, TrackAnimationController &animationController) const
{
    SkeletalAnimation *const animation = new PriorityBlendAnimation(transformNameMap, animationController, m_trackId1, m_trackId2);
    animation->fetch();
    return animation;
}

// ----------------------------------------------------------------------------------------------------------------------
// static interface
// ----------------------------------------------------------------------------------------------------------------------

void TrackAnimationController::install()
{
    s_physicalTrackCount = 0;
    s_logicalTrackCount = 0;
    s_trackTemplateMap = new TrackTemplateMap();

    // the standard tracks, in the order of the original (the track id is the index into the template vector)
    s_logicalRootTrackId = registerLogicalTrack(cms_logicalRootTrackName);
    s_logicalPrimaryTrackId = registerLogicalTrack(cms_logicalPrimaryTrackName);
    s_loopTrackId = registerPhysicalTrack(cms_loopTrackName, nullptr, false);
    s_addTrackId = registerPhysicalTrack(cms_addTrackName, nullptr, true);
    s_actionTrackId = registerPhysicalTrack(cms_actionTrackName, nullptr, true);
    s_actionCombinerTrackId = registerPhysicalTrack(cms_actionCombinerTrackName, new PriorityBlendAnimationFactory(s_actionTrackId, s_loopTrackId), false);
    s_addCombinerTrackId = registerPhysicalTrack(cms_addCombinerTrackName, new AddAnimationFactory(s_logicalPrimaryTrackId, s_addTrackId), false);   // the add track must be second: AddAnimation takes the first animation as the base

    // logical_root maps to the add combiner while an add animation plays, otherwise to logical_primary
    registerGlobalPreExitIdleAction(s_addTrackId, new TrackMapperStateChangeAction(s_logicalRootTrackId, s_addCombinerTrackId));
    registerGlobalPostEnterIdleAction(s_addTrackId, new TrackMapperStateChangeAction(s_logicalRootTrackId, s_logicalPrimaryTrackId));
    // logical_primary maps to the action combiner while an action plays (the way back is done by PriorityBlendAnimation::disableTrack)
    registerGlobalPreExitIdleAction(s_actionTrackId, new TrackMapperStateChangeAction(s_logicalPrimaryTrackId, s_actionCombinerTrackId));

    DebugFlags::registerFlag(s_logAnimationMessages, kCharacterSection, "logAnimationMessages");
    DebugFlags::registerFlag(s_logUnappliedAnimationTime, kCharacterSection, "logUnappliedAnimationTime");
    s_maxAnimationChannelCount = ConfigClientSkeletalAnimation::getControllerMaxChannelCount();
    s_installed = true;
    ExitChain::add(TrackAnimationController::remove, "TrackAnimationController");
}

void TrackAnimationController::remove()
{
    if (s_trackTemplateMap)
    {
        s_trackTemplateMap->clear();
        delete s_trackTemplateMap;
        s_trackTemplateMap = nullptr;
    }
    for (size_t i = 0; i < s_trackTemplates.size(); ++i)
        delete s_trackTemplates[i];
    std::vector<TrackTemplate *>().swap(s_trackTemplates);
    std::vector<AnimationTrackId>().swap(s_logicalTrackIdByResolverIndex);
    std::vector<const CrcLowerString *>().swap(s_emittedMessageNames);
    std::vector<int>().swap(s_emittedMessageIndices);
    std::vector<int>().swap(s_physicalTrackTemplateByTrackIndex);
    DebugFlags::unregisterFlag(s_logAnimationMessages);       // the original leaves the flags registered
    DebugFlags::unregisterFlag(s_logUnappliedAnimationTime);
    s_installed = false;
}

bool TrackAnimationController::isInstalled() { return s_installed; }

bool TrackAnimationController::getTrackIdByName(const CrcLowerString &trackName, AnimationTrackId &trackId)
{
    if (s_trackTemplateMap)
    {
        const TrackTemplateMap::const_iterator it = s_trackTemplateMap->find(&trackName);
        if (it != s_trackTemplateMap->end())
        {
            trackId = it->second->getTrackId();
            return true;
        }
    }
    trackId = AnimationTrackId::cms_invalid;
    return false;
}

int TrackAnimationController::getTrackTemplateCount() { return static_cast<int>(s_trackTemplates.size()); }
int TrackAnimationController::getLogicalTrackTemplateCount() { return s_logicalTrackCount; }
int TrackAnimationController::getPhysicalTrackTemplateCount() { return s_physicalTrackCount; }

const TrackAnimationController::TrackTemplate &TrackAnimationController::getTrackTemplate(int index)
{
    return *s_trackTemplates[static_cast<size_t>(index)];
}

void TrackAnimationController::registerGlobalPostEnterIdleAction(const AnimationTrackId &physicalTrackId, StateChangeAction *stateChangeAction)
{
    PhysicalTrackTemplate *const trackTemplate = static_cast<PhysicalTrackTemplate *>(s_trackTemplates[static_cast<size_t>(physicalTrackId.getTrackIdValue())]);
    trackTemplate->addPostEnterIdleAction(stateChangeAction);
}

void TrackAnimationController::registerGlobalPreExitIdleAction(const AnimationTrackId &physicalTrackId, StateChangeAction *stateChangeAction)
{
    PhysicalTrackTemplate *const trackTemplate = static_cast<PhysicalTrackTemplate *>(s_trackTemplates[static_cast<size_t>(physicalTrackId.getTrackIdValue())]);
    trackTemplate->addPreExitIdleAction(stateChangeAction);
}

const AnimationTrackId &TrackAnimationController::getLoopTrackId() { return s_loopTrackId; }
const AnimationTrackId &TrackAnimationController::getAddTrackId() { return s_addTrackId; }
const AnimationTrackId &TrackAnimationController::getActionTrackId() { return s_actionTrackId; }
const AnimationTrackId &TrackAnimationController::getAddCombinerTrackId() { return s_addCombinerTrackId; }
const AnimationTrackId &TrackAnimationController::getActionCombinerTrackId() { return s_actionCombinerTrackId; }
const AnimationTrackId &TrackAnimationController::getLogicalRootTrackId() { return s_logicalRootTrackId; }
const AnimationTrackId &TrackAnimationController::getLogicalPrimaryTrackId() { return s_logicalPrimaryTrackId; }

const AnimationTrackId &TrackAnimationController::registerPhysicalTrack(const CrcLowerString &trackName, AnimationFactory *animationFactory, bool allowSameTrackTrumping)
{
    const TrackTemplateMap::iterator found = s_trackTemplateMap->find(&trackName);
    if (found != s_trackTemplateMap->end())
    {
        delete animationFactory;                  // the factory of a re-registration is destroyed
        return found->second->getTrackId();
    }
    const int newTrackIdValue = static_cast<int>(s_trackTemplates.size());
    TrackTemplate *const trackTemplate = new PhysicalTrackTemplate(trackName, AnimationTrackId(newTrackIdValue), s_physicalTrackCount, animationFactory, allowSameTrackTrumping);
    ++s_physicalTrackCount;
    s_trackTemplates.push_back(trackTemplate);
    (*s_trackTemplateMap)[&trackTemplate->getTrackName()] = trackTemplate;
    s_physicalTrackTemplateByTrackIndex.push_back(newTrackIdValue);
    return trackTemplate->getTrackId();
}

const AnimationTrackId &TrackAnimationController::registerLogicalTrack(const CrcLowerString &trackName)
{
    const TrackTemplateMap::iterator found = s_trackTemplateMap->find(&trackName);
    if (found != s_trackTemplateMap->end())
        return found->second->getTrackId();
    const int newTrackIdValue = static_cast<int>(s_trackTemplates.size());
    TrackTemplate *const trackTemplate = new LogicalTrackTemplate(trackName, AnimationTrackId(newTrackIdValue), s_logicalTrackCount);
    ++s_logicalTrackCount;
    s_trackTemplates.push_back(trackTemplate);
    (*s_trackTemplateMap)[&trackTemplate->getTrackName()] = trackTemplate;
    s_logicalTrackIdByResolverIndex.push_back(trackTemplate->getTrackId());
    return trackTemplate->getTrackId();
}

// ----------------------------------------------------------------------------------------------------------------------
// the controller
// ----------------------------------------------------------------------------------------------------------------------

TrackAnimationController::TrackAnimationController(AnimationEnvironment &animationEnvironment, const TransformNameMap *transformNameMap, int channel)
    : TransformAnimationController(animationEnvironment, transformNameMap),
      m_tracks(new std::vector<Track *>(static_cast<size_t>(s_physicalTrackCount), nullptr)),
      m_trackIndexResolvers(new std::vector<TrackIndexResolver>(static_cast<size_t>(s_logicalTrackCount))),
      m_physicalTrackMap(new std::vector<int>(s_trackTemplates.size(), 0)),
      m_channel(channel)
{
    for (int i = 0; i < s_physicalTrackCount; ++i)
    {
        const PhysicalTrackTemplate *const trackTemplate =
            dynamic_cast<const PhysicalTrackTemplate *>(s_trackTemplates[static_cast<size_t>(s_physicalTrackTemplateByTrackIndex[static_cast<size_t>(i)])]);
        (*m_tracks)[static_cast<size_t>(i)] = new Track(*this, *trackTemplate);
    }
    initializePhysicalTrackMap();
    setLogicalTrackIdMapping(s_logicalPrimaryTrackId, s_loopTrackId);
    setLogicalTrackIdMapping(s_logicalRootTrackId, s_logicalPrimaryTrackId);
}

TrackAnimationController::~TrackAnimationController()
{
    for (size_t i = 0; i < m_tracks->size(); ++i)
        delete (*m_tracks)[i];       // the tracks first: they use the controller (animation state notification, channel)
    delete m_tracks;
    delete m_physicalTrackMap;
    delete m_trackIndexResolvers;
}

void TrackAnimationController::setLogicalTrackIdMapping(const AnimationTrackId &logicalTrackId, const AnimationTrackId &mapsToTrackId)
{
    const int resolverIndex = s_trackTemplates[static_cast<size_t>(logicalTrackId.getTrackIdValue())]->getTrackIndexResolverIndex();
    (*m_trackIndexResolvers)[static_cast<size_t>(resolverIndex)].setTargetTrackId(mapsToTrackId);
    updatePhysicalTrackMap();
}

int TrackAnimationController::playAnimation(const AnimationTrackId &trackId, SkeletalAnimation *skeletalAnimation, PlayMode playMode, bool loop, BlendMode transitionBlendMode,
                                            float blendInTime, AnimationNotification *notification)
{
    Track &track = getTrack(trackId);
    const int returnCode = track.playAnimation(skeletalAnimation, playMode, loop, transitionBlendMode, blendInTime, notification);
    if (notification)
        notification->setControllerInfo(m_channel, this, trackId);
    return returnCode;
}

void TrackAnimationController::stopAnimation(const AnimationTrackId &trackId) { getTrack(trackId).stopAnimation(); }

int TrackAnimationController::getMostRecentlyCompletedAnimationId(const AnimationTrackId &trackId) const { return getTrack(trackId).getMostRecentlyCompletedAnimationId(); }

bool TrackAnimationController::getCurrentlyPlayingAnimationId(const AnimationTrackId &trackId, int &animationId) const
{
    return getTrack(trackId).getCurrentlyPlayingAnimationId(animationId);
}

bool TrackAnimationController::isTrackIdle(const AnimationTrackId &trackId) { return getTrack(trackId).isIdle(); }

bool TrackAnimationController::doesTrackHaveLocomotionPriority(const AnimationTrackId &trackId) const
{
    const Track &logicalRootTrack = getTrack(s_logicalRootTrackId);
    const Track &locomotionPriorityTrack = logicalRootTrack.getLocomotionPriorityTrack();
    return &getTrack(trackId) == &locomotionPriorityTrack;
}

int TrackAnimationController::getTrackLocomotionPriority(const AnimationTrackId &trackId) const
{
    const Track &track = getTrack(trackId);
    SkeletalAnimation *const animation = track.fetchCurrentAnimation();
    if (animation)
    {
        const int priority = animation->getLocomotionPriority();
        animation->release();
        return priority;
    }
    return std::numeric_limits<int>::min();
}

// only the action track can be disabled; logical_primary then points back at the loop track
void TrackAnimationController::disableTrack(const AnimationTrackId &trackId)
{
    if (trackId == s_actionTrackId)
        setLogicalTrackIdMapping(s_logicalPrimaryTrackId, s_loopTrackId);
}

int TrackAnimationController::getChannel() const
{
    validateChannelIndex();
    return m_channel;
}

void TrackAnimationController::alter(float time) { getTrack(s_logicalRootTrackId).alter(time, true); }

void TrackAnimationController::evaluateTransformComponents(int localTransformIndex, Quaternion &rotation, Vector &translation)
{
    getTrack(s_logicalRootTrackId).evaluateTransformComponents(localTransformIndex, rotation, translation);
}

void TrackAnimationController::getObjectLocomotion(Quaternion &rotation, Vector &translation) const
{
    getTrack(s_logicalRootTrackId).getObjectLocomotion(rotation, translation);
}

TrackAnimationController *TrackAnimationController::asTrackAnimationController() { return this; }

const TrackAnimationController::Track *TrackAnimationController::getTrackConstPtr(const AnimationTrackId &trackId) const { return &getTrack(trackId); }

// no range checks in the release build
const TrackAnimationController::Track &TrackAnimationController::getTrack(const AnimationTrackId &trackId) const
{
    return *(*m_tracks)[static_cast<size_t>((*m_physicalTrackMap)[static_cast<size_t>(trackId.getTrackIdValue())])];
}

TrackAnimationController::Track &TrackAnimationController::getTrack(const AnimationTrackId &trackId)
{
    return *(*m_tracks)[static_cast<size_t>((*m_physicalTrackMap)[static_cast<size_t>(trackId.getTrackIdValue())])];
}

// physical tracks always map to their own track index
void TrackAnimationController::initializePhysicalTrackMap()
{
    for (size_t i = 0; i < s_trackTemplates.size(); ++i)
    {
        const TrackTemplate *const trackTemplate = s_trackTemplates[i];
        if (!trackTemplate->hasTrackIndexResolver())
            (*m_physicalTrackMap)[static_cast<size_t>(trackTemplate->getTrackId().getTrackIdValue())] = trackTemplate->getPhysicalTrackIndex();
    }
}

// re-resolve every logical track to a physical track index (-1 while a logical track has no target yet)
void TrackAnimationController::updatePhysicalTrackMap()
{
    for (size_t i = 0; i < m_trackIndexResolvers->size(); ++i)
    {
        const TrackIndexResolver &resolver = (*m_trackIndexResolvers)[i];
        const int trackIdValue = s_logicalTrackIdByResolverIndex[i].getTrackIdValue();
        int physicalTrackIndex;
        if (resolver.getTargetTrackId() == AnimationTrackId::cms_invalid)
            physicalTrackIndex = -1;
        else
            physicalTrackIndex = resolver.getPhysicalTrackIndex(*m_trackIndexResolvers);
        (*m_physicalTrackMap)[static_cast<size_t>(trackIdValue)] = physicalTrackIndex;
    }
}

// called with every message (callbacks outermost)
void TrackAnimationController::emitAnimationMessages(SkeletalAnimation &skeletalAnimation) const
{
    if (skeletalAnimation.getMessageCount() <= 0)
        return;
    s_emittedMessageIndices.clear();
    s_elapsedTimeSinceMessageTriggers.clear();
    skeletalAnimation.getSignaledMessages(s_emittedMessageIndices, s_elapsedTimeSinceMessageTriggers);
    if (s_emittedMessageIndices.empty())
        return;

    s_emittedMessageNames.resize(s_emittedMessageIndices.size(), nullptr);
    for (size_t i = 0; i < s_emittedMessageIndices.size(); ++i)
        s_emittedMessageNames[i] = &skeletalAnimation.getMessageName(s_emittedMessageIndices[i]);

    const size_t messageCount = s_emittedMessageNames.size();
    if (skeletalAnimation.hasNotification() && messageCount != 0)
    {
        for (size_t i = 0; i < messageCount; ++i)
            skeletalAnimation.handleAnimationMessage(m_channel, *s_emittedMessageNames[i], s_elapsedTimeSinceMessageTriggers[i]);
    }

    const int callbackCount = getAnimationMessageCallbackCount();
    for (int callbackIndex = 0; callbackIndex < callbackCount; ++callbackIndex)
    {
        AnimationMessageCallback callback = nullptr;
        void *context = nullptr;
        getAnimationMessageCallbackInfo(callbackIndex, callback, context);
        for (size_t i = 0; i < messageCount; ++i)
            (*callback)(context, *s_emittedMessageNames[i], this);
    }
}

void TrackAnimationController::validateChannelIndex() const
{
    if (m_channel >= 0 && m_channel < s_maxAnimationChannelCount)
        return;
    SkeletalAppearance2 *const appearance = const_cast<TrackAnimationController *>(this)->getAnimationEnvironment().getSkeletalAppearance();
    Object *const owner = appearance ? AnimationControllerHooks::getAppearanceOwner(*appearance) : nullptr;
    const char *const appearanceTemplateName = owner ? owner->getAppearanceTemplateName() : nullptr;
    const std::string ownerId = owner ? owner->getNetworkId().getValueString() : std::string("<null owner>");
    Fatal("TrackAnimationController at [%p] for object id [%s], appearance template [%s] has invalid animation channel index [%d], valid range is [0..%d].",
          static_cast<const void *>(this), ownerId.c_str(), appearanceTemplateName ? appearanceTemplateName : "<null name>", m_channel, s_maxAnimationChannelCount - 1);
}
