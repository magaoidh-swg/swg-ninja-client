// TransformAnimationResolver.cpp -- see TransformAnimationResolver.h for the class description.
// The two warnings are the original program's own strings.
#include "TransformAnimationResolver.h"

#include "AnimationControllerHooks.h"
#include "AnimationEnvironment.h"
#include "AnimationNotification.h"
#include "AnimationStateNameIdManager.h"
#include "Fatal.h"
#include "Object.h"
#include "SkeletonTemplate.h"
#include "StateHierarchyAnimationController.h"

#include <climits>
#include <cstring>

namespace
{
    constexpr int   kNoLocomotionPriority = INT_MIN;     // 0x80000000 without a state hierarchy controller
    constexpr float kRebuildSettleSeconds = 0.05f;       // 0x3d4ccccd, the appearance alter after recreateAnimationControllers

    void identityPose(Quaternion &rotationOut, Vector &translationOut)
    {
        rotationOut    = Quaternion::identity;
        translationOut = Vector(0.0f, 0.0f, 0.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// SkeletonTemplateData (0x14 bytes in the original): one skeleton template of the appearance, its controller and its slice of the global transform list
//   +0x00 LOD 0 BasicSkeletonTemplate (own reference)   +0x04 the SkeletonTemplate (own reference)   +0x08 controller (owned)
//   +0x0c first global transform index   +0x10 channel

class TransformAnimationResolver::SkeletonTemplateData
{
public:
    SkeletonTemplateData(Host &host, const SkeletonTemplate &skeleton, int channelSlot, const AnimationStatePath &startPath,
                         const std::vector<CallbackInfo> &listeners);
    ~SkeletonTemplateData();

    bool isSkeletonTemplate(const SkeletonTemplate &skeleton) const;
    int  setFirstGlobalTransformIndex(int firstGlobal);
    bool hasGlobalTransformIndex(int globalIndex) const;
    bool findTransformIndex(const CrcString &jointLabel, int &globalIndex) const;

    void alter(float elapsed);
    void evaluateTransformComponents(int globalIndex, Quaternion &rotationOut, Vector &translationOut);
    void getObjectLocomotion(Quaternion &rotationOut, Vector &translationOut) const;

    void setDestinationState(const AnimationStatePath &destination, bool jumpThere, bool jumpLater);
    void playAction(const CrcLowerString &actionLabel, const AnimationEnvironment &environment, int &playId, bool &isAddTrack,
                    AnimationNotification *listener);
    void stopAction(int playId, bool isAddTrack);
    bool hasActionCompleted(int playId, bool isAddTrack) const;
    void addAnimationCallback(AnimationMessageCallback onMessage, void *context);
    bool isPlayOnceTrackActive() const;
    int  getLoopTrackLocomotionPriority() const;
    int  getPlayOnceTrackLocomotionPriority() const;

    void recreateAnimationController(Host &host, bool destroyFirst, const AnimationStatePath &startPath);

    bool hasAnimationController() const { return m_controller != nullptr; }
    TransformAnimationController *getAnimationController() const { return m_controller; }
    const BasicSkeletonTemplate  *getSkeletonTemplate() const { return m_lod0; }

private:
    SkeletonTemplateData(const SkeletonTemplateData &);
    SkeletonTemplateData &operator=(const SkeletonTemplateData &);

    // the state hierarchy face of the controller, null when there is no controller or it is of another kind
    StateHierarchyAnimationController *stateController() const
    {
        return (m_controller != nullptr) ? m_controller->asStateHierarchyAnimationController() : nullptr;
    }

    int jointCount() const { return (m_lod0 != nullptr) ? m_lod0->getJointCount() : 0; }

    const BasicSkeletonTemplate  *m_lod0;
    const SkeletonTemplate       &m_skeleton;
    TransformAnimationController *m_controller;
    int                           m_firstGlobalIndex;
    int                           m_channel;
};

// the LOD 0 template and the skeleton gain references; a controller is made when the host wants one, and every registered listener is
// attached to it
TransformAnimationResolver::SkeletonTemplateData::SkeletonTemplateData(Host &host, const SkeletonTemplate &skeleton, int channelSlot,
                                                                       const AnimationStatePath &startPath, const std::vector<CallbackInfo> &listeners)
    : m_lod0(skeleton.fetchBasicSkeletonTemplate(0)),
      m_skeleton(skeleton),
      m_controller(nullptr),
      m_firstGlobalIndex(-1),
      m_channel(channelSlot)
{
    m_skeleton.fetch();
    if (!host.shouldCreateAnimationController())
        return;

    m_controller = host.createAnimationController(skeleton.getName(), m_lod0->getTransformNameMap(), host.getAnimationEnvironment(), host.getSkeletalAppearance(),
                                                  channelSlot, startPath);
    for (const CallbackInfo &listener : listeners)
        addAnimationCallback(listener.m_callback, listener.m_context);
}

TransformAnimationResolver::SkeletonTemplateData::~SkeletonTemplateData()
{
    delete m_controller;
    if (m_lod0 != nullptr)
    {
        const BasicSkeletonTemplate *const lod0 = m_lod0;
        m_lod0 = nullptr;
        lod0->release();
    }
    m_skeleton.release();
}

// two skeleton templates are the same entry when their LOD 0 templates are the same object
bool TransformAnimationResolver::SkeletonTemplateData::isSkeletonTemplate(const SkeletonTemplate &skeleton) const
{
    const BasicSkeletonTemplate *const candidate = skeleton.fetchBasicSkeletonTemplate(0);
    const bool same = (candidate == m_lod0);
    candidate->release();
    return same;
}

// returns the first index of the next entry
int TransformAnimationResolver::SkeletonTemplateData::setFirstGlobalTransformIndex(int firstGlobal)
{
    m_firstGlobalIndex = firstGlobal;
    return firstGlobal + jointCount();
}

bool TransformAnimationResolver::SkeletonTemplateData::hasGlobalTransformIndex(int globalIndex) const
{
    const int local = globalIndex - m_firstGlobalIndex;
    return (local >= 0) && (local < jointCount());
}

bool TransformAnimationResolver::SkeletonTemplateData::findTransformIndex(const CrcString &jointLabel, int &globalIndex) const
{
    if (m_lod0 == nullptr)
        return false;
    bool found = false;
    int  local = -1;
    m_lod0->findJointIndex(jointLabel, &local, &found);
    if (found)
        globalIndex = m_firstGlobalIndex + local;
    return found;
}

void TransformAnimationResolver::SkeletonTemplateData::alter(float elapsed)
{
    if (m_controller != nullptr)
        m_controller->alter(elapsed);
}

// the controller works with indices local to this skeleton
void TransformAnimationResolver::SkeletonTemplateData::evaluateTransformComponents(int globalIndex, Quaternion &rotationOut, Vector &translationOut)
{
    if (m_controller == nullptr)
    {
        identityPose(rotationOut, translationOut);
        return;
    }
    m_controller->evaluateTransformComponents(globalIndex - m_firstGlobalIndex, rotationOut, translationOut);
}

void TransformAnimationResolver::SkeletonTemplateData::getObjectLocomotion(Quaternion &rotationOut, Vector &translationOut) const
{
    if (m_controller == nullptr)
    {
        identityPose(rotationOut, translationOut);
        return;
    }
    m_controller->getObjectLocomotion(rotationOut, translationOut);
}

// only a state hierarchy controller can take a destination; any other controller is reported (with the owner's appearance template name
// when the controller's environment knows an appearance with an owner)
void TransformAnimationResolver::SkeletonTemplateData::setDestinationState(const AnimationStatePath &destination, bool jumpThere, bool jumpLater)
{
    if (m_controller == nullptr)
        return;

    if (StateHierarchyAnimationController *const states = stateController())
    {
        states->setDestinationState(destination, jumpThere, jumpLater);
        return;
    }

    SkeletalAppearance2 *const appearance = m_controller->getAnimationEnvironment().getSkeletalAppearance();
    Object *const owner = (appearance != nullptr) ? AnimationControllerHooks::getAppearanceOwner(*appearance) : nullptr;
    if (owner != nullptr)
    {
        const char *const templateName = owner->getAppearanceTemplateName();
        Warning("Invalid animation controller on '%s'", (templateName != nullptr) ? templateName : "");
        return;
    }
    Warning("Invalid animation controller");
}

void TransformAnimationResolver::SkeletonTemplateData::playAction(const CrcLowerString &actionLabel, const AnimationEnvironment &environment, int &playId,
                                                                  bool &isAddTrack, AnimationNotification *listener)
{
    if (StateHierarchyAnimationController *const states = stateController())
        states->playAction(actionLabel, environment, playId, isAddTrack, listener);
}

void TransformAnimationResolver::SkeletonTemplateData::stopAction(int playId, bool isAddTrack)
{
    if (StateHierarchyAnimationController *const states = stateController())
        states->stopAction(playId, isAddTrack);
}

// without a state hierarchy controller every action counts as completed
bool TransformAnimationResolver::SkeletonTemplateData::hasActionCompleted(int playId, bool isAddTrack) const
{
    const StateHierarchyAnimationController *const states = stateController();
    return (states == nullptr) || states->hasActionCompleted(playId, isAddTrack);
}

// a null callback is not passed on
void TransformAnimationResolver::SkeletonTemplateData::addAnimationCallback(AnimationMessageCallback onMessage, void *context)
{
    if (m_controller != nullptr && onMessage != nullptr)
        m_controller->addAnimationMessageListener(onMessage, context);
}

bool TransformAnimationResolver::SkeletonTemplateData::isPlayOnceTrackActive() const
{
    const StateHierarchyAnimationController *const states = stateController();
    return (states != nullptr) && states->isPlayOnceTrackActive();
}

int TransformAnimationResolver::SkeletonTemplateData::getLoopTrackLocomotionPriority() const
{
    const StateHierarchyAnimationController *const states = stateController();
    return (states != nullptr) ? states->getLoopTrackLocomotionPriority() : kNoLocomotionPriority;
}

int TransformAnimationResolver::SkeletonTemplateData::getPlayOnceTrackLocomotionPriority() const
{
    const StateHierarchyAnimationController *const states = stateController();
    return (states != nullptr) ? states->getPlayOnceTrackLocomotionPriority() : kNoLocomotionPriority;
}

// the old controller goes either before the new one is made or after it.  When no new controller is made the original keeps the pointer
// to the controller it then deletes; this code clears it instead of leaving it dangling.
void TransformAnimationResolver::SkeletonTemplateData::recreateAnimationController(Host &host, bool destroyFirst, const AnimationStatePath &startPath)
{
    TransformAnimationController *retired = nullptr;
    if (destroyFirst)
    {
        delete m_controller;
        m_controller = nullptr;
    }
    else
    {
        retired = m_controller;
    }

    if (host.shouldCreateAnimationController() && m_lod0 != nullptr)
    {
        m_controller = host.createAnimationController(m_skeleton.getName(), m_lod0->getTransformNameMap(), host.getAnimationEnvironment(),
                                                      host.getSkeletalAppearance(), m_channel, startPath);
    }
    else if (retired != nullptr)
    {
        m_controller = nullptr;
    }

    if (!destroyFirst)
        delete retired;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// TransformAnimationResolver

// the most recent path starts as the root state; the appearance template gains a reference through the host
TransformAnimationResolver::TransformAnimationResolver(Host &host)
    : m_host(&host),
      m_transformCount(0),
      m_skeletonTemplateDataVector(nullptr),
      m_rotations(nullptr),
      m_translations(nullptr),
      m_transformEvaluatedFlags(nullptr),
      m_mostRecentAlterElapsedTime(0.0f),
      m_mostRecentAnimationStatePath(),
      m_callbackInfoVector()
{
    m_mostRecentAnimationStatePath.clearPath();
    m_mostRecentAnimationStatePath.appendState(AnimationStateNameIdManager::getRootId());
    m_host->fetchAppearanceTemplate();
}

TransformAnimationResolver::~TransformAnimationResolver()
{
    delete[] m_transformEvaluatedFlags;
    delete m_translations;
    delete m_rotations;

    if (m_skeletonTemplateDataVector != nullptr)
    {
        for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
            delete entry;
        delete m_skeletonTemplateDataVector;
    }

    m_host->releaseAppearanceTemplate();
}

// entries whose skeleton is still wanted stay (and are not added again); the others are taken out of the list.  New skeletons are appended
// with the list size as their channel.  The global index ranges are then reassigned in list order, and the pose buffers follow a change of the total.
// The original only removes a dropped entry's pointer (it never destroys it: the entry, its controller and its references leak); that is reproduced,
// since destroying it would report "explicitly stopped" to the notifications of animations still playing on that channel.
void TransformAnimationResolver::specifySkeletonTemplates(const SkeletonTemplateVector &incomingTemplates)
{
    const std::size_t wanted = incomingTemplates.size();
    std::vector<bool> stillToAdd(wanted, true);

    if (m_skeletonTemplateDataVector == nullptr)
    {
        m_skeletonTemplateDataVector = new std::vector<SkeletonTemplateData *>();
    }
    else
    {
        std::vector<SkeletonTemplateData *> &entries = *m_skeletonTemplateDataVector;
        auto cursor = entries.begin();
        while (cursor != entries.end())
        {
            bool keep = false;
            for (std::size_t candidate = 0; candidate < wanted; ++candidate)
            {
                if ((*cursor)->isSkeletonTemplate(*incomingTemplates[candidate]))
                {
                    stillToAdd[candidate] = false;
                    keep = true;
                    break;
                }
            }
            cursor = keep ? cursor + 1 : entries.erase(cursor);
        }
    }

    std::vector<SkeletonTemplateData *> &entries = *m_skeletonTemplateDataVector;
    entries.reserve(wanted);
    for (std::size_t candidate = 0; candidate < wanted; ++candidate)
    {
        if (!stillToAdd[candidate])
            continue;
        const int channel = static_cast<int>(entries.size());
        entries.push_back(new SkeletonTemplateData(*m_host, *incomingTemplates[candidate], channel, m_mostRecentAnimationStatePath, m_callbackInfoVector));
    }

    int nextFirst = 0;
    for (SkeletonTemplateData *entry : entries)
        nextFirst = entry->setFirstGlobalTransformIndex(nextFirst);

    const int previousCount = m_transformCount;
    m_transformCount = nextFirst;
    if (m_transformCount == previousCount)
        return;

    const std::size_t total = static_cast<std::size_t>(m_transformCount);
    if (m_rotations == nullptr)
        m_rotations = new std::vector<Quaternion>(total, Quaternion::identity);
    else
        m_rotations->resize(total, Quaternion());
    if (m_translations == nullptr)
        m_translations = new std::vector<Vector>(total, Vector(0.0f, 0.0f, 0.0f));
    else
        m_translations->resize(total, Vector(0.0f, 0.0f, 0.0f));

    delete[] m_transformEvaluatedFlags;
    m_transformEvaluatedFlags = new signed char[total + 1u];
    std::memset(m_transformEvaluatedFlags, 0, total);
}

// the first skeleton that knows the joint answers
bool TransformAnimationResolver::findTransformIndex(const CrcString &jointLabel, int &jointSlot) const
{
    if (m_skeletonTemplateDataVector == nullptr)
        return false;
    for (const SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
    {
        if (entry->findTransformIndex(jointLabel, jointSlot))
            return true;
    }
    return false;
}

// each transform is evaluated at most once per alter (the evaluated flag); the original dereferences the owner of an index that no skeleton
// covers; this code answers identity for it
void TransformAnimationResolver::getTransformComponents(int jointSlot, Quaternion &rotationOut, Vector &translationOut) const
{
    if (m_rotations == nullptr || m_translations == nullptr)
    {
        identityPose(rotationOut, translationOut);
        return;
    }

    const std::size_t slot = static_cast<std::size_t>(jointSlot);
    if (m_transformEvaluatedFlags[jointSlot] == 0)
    {
        SkeletonTemplateData *const owner = getSkeletonTemplateData(jointSlot);
        if (owner == nullptr)
        {
            identityPose(rotationOut, translationOut);
            return;
        }
        owner->evaluateTransformComponents(jointSlot, (*m_rotations)[slot], (*m_translations)[slot]);
        m_transformEvaluatedFlags[jointSlot] = 1;
    }

    rotationOut    = (*m_rotations)[slot];
    translationOut = (*m_translations)[slot];
}

// the given pose counts as evaluated until the next alter
void TransformAnimationResolver::overrideTransformUntilNextAlter(int jointSlot, const Quaternion &rotation, const Vector &translation)
{
    if (m_rotations == nullptr || m_translations == nullptr)
        return;
    const std::size_t slot = static_cast<std::size_t>(jointSlot);
    (*m_rotations)[slot]    = rotation;
    (*m_translations)[slot] = translation;
    m_transformEvaluatedFlags[jointSlot] = 1;
}

// every joint of every skeleton (in global order) takes the pose of the source's joint of the same name; such a joint is left marked as not
// evaluated
void TransformAnimationResolver::copyTransformsFrom(const TransformAnimationResolver &donor)
{
    if (m_skeletonTemplateDataVector == nullptr || m_rotations == nullptr || m_translations == nullptr || m_transformEvaluatedFlags == nullptr)
        return;

    int destination = 0;
    int sourceIndex = -1;
    for (const SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
    {
        const TransformNameMap &joints = entry->getSkeletonTemplate()->getTransformNameMap();
        const int jointTotal = joints.getTransformCount();
        for (int joint = 0; joint < jointTotal; ++joint, ++destination)
        {
            if (!donor.findTransformIndex(joints.getTransformName(joint), sourceIndex))
                continue;
            const std::size_t slot = static_cast<std::size_t>(destination);
            donor.getTransformComponents(sourceIndex, (*m_rotations)[slot], (*m_translations)[slot]);
            m_transformEvaluatedFlags[destination] = 0;
        }
    }
}

// every transform becomes stale, every skeleton's controller advances
void TransformAnimationResolver::alter(float elapsed)
{
    if (m_transformEvaluatedFlags != nullptr)
        std::memset(m_transformEvaluatedFlags, 0, static_cast<std::size_t>(m_transformCount));
    if (m_skeletonTemplateDataVector != nullptr)
    {
        for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
            entry->alter(elapsed);
    }
    m_mostRecentAlterElapsedTime = elapsed;
}

// the first skeleton's controller decides; without any skeleton the appearance's desired velocity times the elapsed time is used
void TransformAnimationResolver::getObjectLocomotion(Quaternion &rotationOut, Vector &translationOut, float elapsed) const
{
    if (m_skeletonTemplateDataVector != nullptr && !m_skeletonTemplateDataVector->empty())
    {
        m_skeletonTemplateDataVector->front()->getObjectLocomotion(rotationOut, translationOut);
        return;
    }

    rotationOut = Quaternion::identity;
    SkeletalAppearance2 *const appearance = m_host->getSkeletalAppearance();
    const Vector *const velocity = (appearance != nullptr) ? AnimationControllerHooks::getAppearanceDesiredVelocity(*appearance) : nullptr;
    if (velocity == nullptr)
    {
        translationOut = Vector(0.0f, 0.0f, 0.0f);
        return;
    }
    translationOut = Vector(elapsed * velocity->x, elapsed * velocity->y, elapsed * velocity->z);
}

// remembered for skeletons added later, then passed to every skeleton
void TransformAnimationResolver::setDestinationState(const AnimationStatePath &destination, bool jumpThere, bool jumpLater)
{
    destination.copyTo(m_mostRecentAnimationStatePath);
    if (m_skeletonTemplateDataVector == nullptr)
        return;
    for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
        entry->setDestinationState(destination, jumpThere, jumpLater);
}

// the notification learns how many channels will report; only the first skeleton's id / add flag reach the caller
void TransformAnimationResolver::playAction(const CrcLowerString &actionLabel, int &playedId, bool &playedIsAdd,
                                            AnimationNotification *listener)
{
    if (listener != nullptr)
        listener->setChannelCount((m_skeletonTemplateDataVector != nullptr) ? static_cast<int>(m_skeletonTemplateDataVector->size()) : 0);
    if (m_skeletonTemplateDataVector == nullptr)
        return;

    const AnimationEnvironment &environment = m_host->getAnimationEnvironment();
    int  otherId    = 0;
    bool otherIsAdd = false;
    bool first      = true;
    for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
    {
        if (first)
            entry->playAction(actionLabel, environment, playedId, playedIsAdd, listener);
        else
            entry->playAction(actionLabel, environment, otherId, otherIsAdd, listener);
        first = false;
    }
}

void TransformAnimationResolver::stopPrimaryAction(int playId, bool isAddTrack)
{
    if (m_skeletonTemplateDataVector != nullptr && !m_skeletonTemplateDataVector->empty())
        m_skeletonTemplateDataVector->front()->stopAction(playId, isAddTrack);
}

bool TransformAnimationResolver::hasActionCompleted(int playedId, bool playedIsAdd) const
{
    if (m_skeletonTemplateDataVector == nullptr || m_skeletonTemplateDataVector->empty())
        return true;
    return m_skeletonTemplateDataVector->front()->hasActionCompleted(playedId, playedIsAdd);
}

// remembered (no duplicate test) for skeletons added later, then attached to every existing controller
void TransformAnimationResolver::addAnimationCallback(AnimationMessageCallback onMessage, void *context)
{
    m_callbackInfoVector.push_back(CallbackInfo(onMessage, context));
    if (m_skeletonTemplateDataVector == nullptr)
        return;
    for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
        entry->addAnimationCallback(onMessage, context);
}

bool TransformAnimationResolver::isPrimaryPlayOnceTrackActive() const
{
    if (m_skeletonTemplateDataVector == nullptr || m_skeletonTemplateDataVector->empty())
        return false;
    return m_skeletonTemplateDataVector->front()->isPlayOnceTrackActive();
}

int TransformAnimationResolver::getPrimaryLoopTrackLocomotionPriority() const
{
    if (m_skeletonTemplateDataVector == nullptr || m_skeletonTemplateDataVector->empty())
        return kNoLocomotionPriority;
    return m_skeletonTemplateDataVector->front()->getLoopTrackLocomotionPriority();
}

int TransformAnimationResolver::getPrimaryPlayOnceTrackLocomotionPriority() const
{
    if (m_skeletonTemplateDataVector == nullptr || m_skeletonTemplateDataVector->empty())
        return kNoLocomotionPriority;
    return m_skeletonTemplateDataVector->front()->getPlayOnceTrackLocomotionPriority();
}

bool TransformAnimationResolver::hasAnimationController() const
{
    if (m_skeletonTemplateDataVector == nullptr)
        return false;
    for (const SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
    {
        if (entry->hasAnimationController())
            return true;
    }
    return false;
}

int TransformAnimationResolver::getSkeletonTemplateCount() const
{
    return (m_skeletonTemplateDataVector != nullptr) ? static_cast<int>(m_skeletonTemplateDataVector->size()) : 0;
}

// checked
TransformAnimationController *TransformAnimationResolver::getAnimationController(int templateSlot)
{
    if (templateSlot < 0 || templateSlot >= getSkeletonTemplateCount())
        return nullptr;
    return (*m_skeletonTemplateDataVector)[static_cast<std::size_t>(templateSlot)]->getAnimationController();
}

// unchecked
const TransformAnimationController *TransformAnimationResolver::getAnimationController(int templateSlot) const
{
    return (*m_skeletonTemplateDataVector)[static_cast<std::size_t>(templateSlot)]->getAnimationController();
}

const TransformNameMap *TransformAnimationResolver::getPrimarySkeletonTransformNameMap() const
{
    if (m_skeletonTemplateDataVector == nullptr || m_skeletonTemplateDataVector->empty())
        return nullptr;
    return &m_skeletonTemplateDataVector->front()->getSkeletonTemplate()->getTransformNameMap();
}

// every skeleton rebuilds its controller from the most recent path, every transform becomes stale, and the appearance is altered by 0.05 s
// so the new controllers produce a pose
void TransformAnimationResolver::recreateAnimationControllers(bool discardOld)
{
    if (m_skeletonTemplateDataVector == nullptr)
        return;

    for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
        entry->recreateAnimationController(*m_host, discardOld, m_mostRecentAnimationStatePath);

    if (m_transformEvaluatedFlags != nullptr)
        std::memset(m_transformEvaluatedFlags, 0, static_cast<std::size_t>(m_transformCount));

    m_host->alterAppearance(kRebuildSettleSeconds);
}

// the skeleton whose range holds the global index (null when none does)
TransformAnimationResolver::SkeletonTemplateData *TransformAnimationResolver::getSkeletonTemplateData(int globalTransformIndex) const
{
    for (SkeletonTemplateData *entry : *m_skeletonTemplateDataVector)
    {
        if (entry->hasGlobalTransformIndex(globalTransformIndex))
            return entry;
    }
    return nullptr;
}

// the appearance that owns the resolver (field +4 of the original)
SkeletalAppearance2 *TransformAnimationResolver::getSkeletalAppearance() const
{
    return m_host->getSkeletalAppearance();
}
