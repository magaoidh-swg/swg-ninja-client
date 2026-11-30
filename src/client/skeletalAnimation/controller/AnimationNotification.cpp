// AnimationNotification.cpp -- see AnimationNotification.h.
#include "AnimationNotification.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "Object.h"
#include "SkeletalAnimation.h"
#include "TrackAnimationController.h"

namespace
{
    const char *const cs_stateNames[] = {
        "NS_noAnimationAttached", "NS_attached", "NS_inQueue", "NS_playInProgress", "NS_MARKER_noMorePlay", "NS_stoppedNormal",
        "NS_stoppedExplicitlyStopped", "NS_stoppedInterrupted", "NS_stoppedEjectedFromQueue", "NS_stoppedSameTrackTrumped", "NS_stoppedMisbehaving"
    };
    const int cs_stateNameCount = static_cast<int>(sizeof(cs_stateNames) / sizeof(cs_stateNames[0]));
    bool s_installed = false;

    // the Fatal of the validation helper (and the getChannel / attachAnimation range checks): "%s [%d] out of valid range [%d..%d)"
    void reportOutOfRange(const char *what, int value, int low, int high)
    {
        Fatal("%s [%d] out of valid range [%d..%d)", what, value, low, high);
    }
}

// ----------------------------------------------------------------------------------------------------------------------
// ChannelData
// ----------------------------------------------------------------------------------------------------------------------

// the animation's reference count is incremented directly
AnimationNotification::ChannelData::ChannelData(SkeletalAnimation *animation)
    : m_animation(animation), m_state(animation != nullptr ? NS_attached : NS_noAnimationAttached), m_controller(nullptr), m_trackId(AnimationTrackId::cms_invalid)
{
    if (animation)
        animation->fetch();
}

AnimationNotification::ChannelData::~ChannelData()
{
    m_controller = nullptr;
    if (m_animation)
    {
        m_animation->setNotification(nullptr, 0);
        m_animation->release();
        m_animation = nullptr;
    }
}

void AnimationNotification::ChannelData::setControllerInfo(TrackAnimationController *controller, const AnimationTrackId &trackId)
{
    if (m_controller)
        Fatal("AnimationNotification::ChannelData::setControllerInfo(): controller info already set, illegal.");
    if (!controller)
        Fatal("setControllerInfo(): controller arg is NULL");
    if (trackId == AnimationTrackId::cms_invalid)
        Fatal("AnimationNotification::ChannelData::setControllerInfo(): invalid track id.");
    m_controller = controller;
    m_trackId = trackId;
}

void AnimationNotification::ChannelData::stopAnimation()
{
    if (!m_controller)
    {
        Fatal("AnimationNotification::ChannelData::stopAnimation(): controller info never set.");
        return;
    }
    m_controller->stopAnimation(m_trackId);
}

SkeletalAnimation *AnimationNotification::ChannelData::fetchAnimation()
{
    if (m_animation)
        m_animation->fetch();
    return m_animation;
}

// ----------------------------------------------------------------------------------------------------------------------
// AnimationNotification
// ----------------------------------------------------------------------------------------------------------------------

void AnimationNotification::install()
{
    // ExitChain "AnimationNotification::ChannelData::remove": only tears the ChannelData pool down (plain new / delete here)
    s_installed = true;
}

void AnimationNotification::remove() { s_installed = false; }

const char *AnimationNotification::getStateName(NotificationState state)
{
    const int index = static_cast<int>(state);
    if (index < 0 || index >= cs_stateNameCount)
    {
        reportOutOfRange("getStateName(): state", index, 0, cs_stateNameCount);
        return "";
    }
    return cs_stateNames[index];
}

AnimationNotification::AnimationNotification() : m_referenceCount(0), m_channelDataVector(), m_ownerObject() {}

AnimationNotification::~AnimationNotification()
{
    for (size_t i = 0; i < m_channelDataVector.size(); ++i)
        delete m_channelDataVector[i];
    std::vector<ChannelData *>().swap(m_channelDataVector);
    m_ownerObject = nullptr;
}

void AnimationNotification::associateObject(Object *object)
{
    if (object == m_ownerObject.getPointer())
        return;
    if (object != nullptr && m_ownerObject.getPointer() != nullptr)
    {
        const std::string newId = object->getNetworkId().getValueString();
        const std::string oldId = m_ownerObject.getPointer()->getNetworkId().getValueString();
        Fatal("AnimationNotification::associateObject(): associating new owner id=[%s],template=[%s]; old owner id=[%s],template=[%s].", newId.c_str(),
              object->getObjectTemplateName(), oldId.c_str(), m_ownerObject.getPointer()->getObjectTemplateName());
    }
    m_ownerObject = object;
}

void AnimationNotification::fetch() const
{
    ++m_referenceCount;
    if (m_referenceCount < 1)
        Fatal("AnimationNotification::fetch(): bad reference count handling.");
}

void AnimationNotification::release() const
{
    if (m_referenceCount < 1)
        Fatal("AnimationNotification::release(): bad reference count handling, already deleted.");
    --m_referenceCount;
    if (m_referenceCount == 0)
        delete const_cast<AnimationNotification *>(this);      // vtable slot 1 (scalar deleting destructor, flag 1)
}

int AnimationNotification::getChannelCount() const
{
    return static_cast<int>(m_channelDataVector.size());
}

// reads the slot without a range check; the reconstruction reports an out of range index as "no animation attached"
AnimationNotification::NotificationState AnimationNotification::getState(int channel) const
{
    if (channel < 0 || channel >= getChannelCount())
        return NS_noAnimationAttached;
    const ChannelData *channelData = m_channelDataVector[static_cast<size_t>(channel)];
    return channelData ? channelData->getState() : NS_noAnimationAttached;
}

bool AnimationNotification::isAnimationDone(int channel) const
{
    return static_cast<int>(getState(channel)) > 3;
}

void AnimationNotification::stopAnimation(int channel)
{
    if (m_ownerObject.getPointer() == nullptr)
        return;
    ChannelData *const channelData = getChannel(channel);
    if (channelData)
        channelData->stopAnimation();
}

SkeletalAnimation *AnimationNotification::fetchAnimation(int channel)
{
    ChannelData *const channelData = getChannel(channel);
    if (channelData)
        return channelData->fetchAnimation();
    return nullptr;
}

// vtable slot 0: empty in the base class
void AnimationNotification::handleAnimationMessage(int, const CrcString &, float) {}

void AnimationNotification::setChannelCount(int channelCount)
{
    if (!m_channelDataVector.empty())
        Fatal("AnimationNotification::setChannelCount() called multiple times, illegal.");
    if (channelCount < 0)
    {
        Fatal("AnimationNotification::setChannelCount(): called with invalid channelCount [%d].", channelCount);
        return;
    }
    m_channelDataVector.resize(static_cast<size_t>(channelCount), nullptr);
}

void AnimationNotification::attachAnimation(int channel, SkeletalAnimation *animation)
{
    const int channelCount = getChannelCount();
    if (channel < 0 || channel >= channelCount)
    {
        reportOutOfRange("attachAnimation(): channel", channel, 0, channelCount);
        return;
    }
    if (m_channelDataVector[static_cast<size_t>(channel)] != nullptr)
        Fatal("AnimationNotification::attachAnimation(): called multiple times for same channel, illegal.");
    m_channelDataVector[static_cast<size_t>(channel)] = new ChannelData(animation);
}

void AnimationNotification::setControllerInfo(int channel, TrackAnimationController *controller, const AnimationTrackId &trackId)
{
    ChannelData *const channelData = getChannel(channel);
    if (channelData)
        channelData->setControllerInfo(controller, trackId);
    else
        Fatal("AnimationNotification::setControllerInfo(%d): NULL channelData.", channel);
}

void AnimationNotification::setState(int channel, NotificationState state)
{
    ChannelData *const channelData = getChannel(channel);
    if (channelData)
        channelData->setState(state);
    else
        Fatal("AnimationNotification::setState(%d): NULL channelData.", channel);
}

AnimationNotification::ChannelData *AnimationNotification::getChannel(int index)
{
    const int channelCount = getChannelCount();
    if (index < 0 || index >= channelCount)
    {
        Object *const owner = m_ownerObject.getPointer();
        const std::string ownerId = owner ? owner->getNetworkId().getValueString() : std::string("<null owner object>");
        // the original passes only three arguments for the four conversions of this format (the trailing [0..%d] reads a stale stack slot)
        Fatal("AnimationNotification::getChannel(%d) called on object [%s], template [%s], valid range is [0..%d]", index, ownerId.c_str(),
              owner ? owner->getObjectTemplateName() : "<null owner object>", channelCount - 1);
        return nullptr;
    }
    return m_channelDataVector[static_cast<size_t>(index)];
}
