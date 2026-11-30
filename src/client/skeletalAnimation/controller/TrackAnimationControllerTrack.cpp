// TrackAnimationControllerTrack.cpp -- TrackAnimationController::Track; the object layout is described in TrackAnimationController.h.
//
// Notable behaviour of the 2005 code:
//   * alter() repeats while time remains (strictly positive); a pass that consumes no time ends the animation as "misbehaving" (or, for a looping track with
//     nothing queued, restarts its cycle); a pass that leaves at least 0.005 s (the float constant) unused ends the cycle
//   * the idle hooks run their actions on every call (no "already idle" guard);
//   * advancing an empty queue sets the current id to the next id, so the last completed id is always current - 1;
//   * there is no test for "the same animation again" in startPlaying.
#include "TrackAnimationController.h"

#include "AnimationNotification.h"
#include "ConfigClientSkeletalAnimation.h"
#include "TimedBlendSkeletalAnimation.h"

namespace
{
    constexpr float kMinimumUnusedTime = 0.005f;

    // "fld a / fadd b / fstp dword": the two floats are added in double precision and the sum rounded once
    inline float addRounded(float a, float b)
    {
        return static_cast<float>(static_cast<double>(a) + static_cast<double>(b));
    }

    std::size_t slotOf(int transformIndex)
    {
        return static_cast<std::size_t>(transformIndex);
    }
}

// the queued animation gains a reference (count bumped directly, no null test)
TrackAnimationController::Track::Pending::Pending(SkeletalAnimation *queued, bool looping, BlendMode blend, float blendSeconds, int requestId)
    : animation(queued),
      loop(looping),
      blendMode(blend),
      blendTime(blendSeconds),
      id(requestId)
{
    queued->fetch();
}

// one remembered pose entry per transform of the controller's name map (default rotation, zero translation), then the initial animation
TrackAnimationController::Track::Track(TrackAnimationController &owner, const PhysicalTrackTemplate &trackTemplate)
    : m_owner(owner),
      m_template(trackTemplate),
      m_playing(nullptr),
      m_looping(false),
      m_waiting(),
      m_idle(true),
      m_stepTranslation(0.0f, 0.0f, 0.0f),
      m_stepRotation(),
      m_lastRotations(nullptr),
      m_lastTranslations(nullptr),
      m_playingId(-1),
      m_nextId(0)
{
    const std::size_t transforms = static_cast<std::size_t>(owner.getTransformNameMap().getTransformCount());
    m_lastRotations    = new std::vector<Quaternion>(transforms, Quaternion());
    m_lastTranslations = new std::vector<Vector>(transforms, Vector(0.0f, 0.0f, 0.0f));
    restartWithInitialAnimation();
}

// the pose buffers, then the playing animation (reported as explicitly stopped), then the queue
TrackAnimationController::Track::~Track()
{
    delete m_lastTranslations;
    delete m_lastRotations;

    if (m_playing != nullptr)
    {
        m_playing->setStateStoppedExplicitlyStopped(m_owner.getChannel());
        m_playing->release();
        m_playing = nullptr;
    }
    dropQueue();
}

void TrackAnimationController::Track::alter(float elapsed, bool emitMessages)
{
    m_stepRotation    = Quaternion::identity;
    m_stepTranslation = Vector(0.0f, 0.0f, 0.0f);

    const bool endsWithCycle = !m_looping || !m_waiting.empty();

    Quaternion passRotation;
    Vector     passTranslation(0.0f, 0.0f, 0.0f);
    float      leastRemaining = elapsed;

    // "fcomp 0.0 / test ah,0x41": only a strictly positive (ordered) remainder keeps the loop going
    while (elapsed > 0.0f)
    {
        if (m_playing == nullptr)
        {
            if (m_waiting.empty())
            {
                elapsed = 0.0f;
                enterIdle();
            }
            continue;
        }

        SkeletalAnimation *successor = nullptr;
        const bool keep = m_playing->alterSingleCycle(elapsed, successor, elapsed);

        // "fcomp least / test ah,1 / jne": below the smallest remainder so far, or unordered, counts as progress
        if (!(elapsed >= leastRemaining))
        {
            leastRemaining = elapsed;
        }
        else
        {
            // nothing was consumed in this pass
            if (endsWithCycle)
            {
                if (m_playing != nullptr)
                    m_playing->setStateStoppedMisbehaving(m_owner.getChannel());
                advanceQueue();
                return;
            }
            if (keep)
            {
                m_playing->startNewCycle();
                return;
            }
        }

        if (m_playing != nullptr)
        {
            m_playing->getScaledLocomotion(passRotation, passTranslation);
            m_stepTranslation.x = addRounded(passTranslation.x, m_stepTranslation.x);
            m_stepTranslation.y = addRounded(passTranslation.y, m_stepTranslation.y);
            m_stepTranslation.z = addRounded(passTranslation.z, m_stepTranslation.z);
            m_stepRotation      = passRotation * m_stepRotation;
            if (emitMessages)
                m_owner.emitAnimationMessages(*m_playing);
        }

        if (!keep)
        {
            // the successor (possibly none) takes over; the finished animation is reported as stopped normally
            if (successor != nullptr)
                successor->fetch();
            if (m_playing != nullptr)
            {
                m_playing->setStateStoppedNormal(m_owner.getChannel());
                m_playing->release();
            }
            m_playing = successor;
        }
        else if (elapsed >= kMinimumUnusedTime)
        {
            // the cycle ended with time to spare
            if (endsWithCycle)
            {
                if (m_playing != nullptr)
                    m_playing->setStateStoppedNormal(m_owner.getChannel());
                advanceQueue();
            }
            else if (m_playing != nullptr)
            {
                m_playing->startNewCycle();
            }
        }
    }
}

// a playing animation is sampled and remembered; without one the remembered pose is returned
void TrackAnimationController::Track::evaluateTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    Quaternion &lastRotation    = (*m_lastRotations)[slotOf(transformIndex)];
    Vector     &lastTranslation = (*m_lastTranslations)[slotOf(transformIndex)];

    if (m_playing == nullptr)
    {
        outRotation    = lastRotation;
        outTranslation = lastTranslation;
        return;
    }

    m_playing->evaluateTransformComponents(transformIndex, outRotation, outTranslation);
    lastRotation    = outRotation;
    lastTranslation = outTranslation;
}

void TrackAnimationController::Track::getMostRecentAnimationTransformComponents(int transformIndex, Quaternion &outRotation, Vector &outTranslation)
{
    outRotation    = (*m_lastRotations)[slotOf(transformIndex)];
    outTranslation = (*m_lastTranslations)[slotOf(transformIndex)];
}

void TrackAnimationController::Track::getObjectLocomotion(Quaternion &outRotation, Vector &outTranslation) const
{
    outRotation    = m_stepRotation;
    outTranslation = m_stepTranslation;
}

// returns the id given to the request (-1 when it was trumped or the mode is unknown)
int TrackAnimationController::Track::playAnimation(SkeletalAnimation *animation, PlayMode mode, bool looping, BlendMode blend, float blendSeconds,
                                                   AnimationNotification *listener)
{
    if (animation == m_playing)
        return m_playingId;

    const int channel = m_owner.getChannel();
    animation->setNotification(listener, channel);
    if (m_playing == nullptr)
        leaveIdle();

    if (mode == PM_queue)
    {
        const int requestId = m_nextId++;
        if (m_playing == nullptr && m_waiting.empty())
        {
            startPlaying(animation, looping, blend, blendSeconds, requestId);
            return requestId;
        }
        animation->setStateInQueue(channel);
        m_waiting.push_back(new Pending(animation, looping, blend, blendSeconds, requestId));
        return requestId;
    }

    if (mode != PM_immediate)
        return -1;

    // same-track trumping: when both the track template and the configuration allow it, a request of lower priority than the playing animation
    // (SkeletalAnimation::comparePriority) is refused
    const bool trumpingOn = m_template.getAllowSameTrackTrumping() && ConfigClientSkeletalAnimation::getAllowSameTrackTrumping();
    if (trumpingOn && m_playing != nullptr && SkeletalAnimation::comparePriority(*m_playing, *animation) < 0)
    {
        animation->setStateSameTrackTrumped(channel);
        return -1;
    }

    dropQueue();
    if (m_playing != nullptr)
    {
        m_playing->setStateStoppedInterrupted(channel);
        if (blend == BM_noBlend)
        {
            m_playing->release();
            m_playing = nullptr;
        }
    }

    const int requestId = m_nextId++;
    startPlaying(animation, looping, blend, blendSeconds, requestId);
    return requestId;
}

void TrackAnimationController::Track::stopAnimation()
{
    if (m_playing != nullptr)
    {
        m_playing->setStateStoppedExplicitlyStopped(m_owner.getChannel());
        m_playing->release();
        m_playing = nullptr;
    }
    dropQueue();
    enterIdle();
}

int TrackAnimationController::Track::getMostRecentlyCompletedAnimationId() const
{
    return m_playingId - 1;
}

// the id is written even when nothing plays
bool TrackAnimationController::Track::getCurrentlyPlayingAnimationId(int &playingId) const
{
    playingId = m_playingId;
    return m_playing != nullptr;
}

// an action combiner track defers to the track that holds its locomotion priority (RTTI cast of the playing animation)
const TrackAnimationController::Track &TrackAnimationController::Track::getLocomotionPriorityTrack() const
{
    const auto *const combiner = dynamic_cast<const PriorityBlendAnimation *>(m_playing);
    if (combiner == nullptr)
        return *this;
    return combiner->getLocomotionPriorityTrack();
}

const CrcString &TrackAnimationController::Track::getTrackName() const
{
    return m_template.getTrackName();
}

// every waiting animation is reported as ejected and released
void TrackAnimationController::Track::dropQueue()
{
    const int channel = m_owner.getChannel();
    for (Pending *entry : m_waiting)
    {
        entry->animation->setStateStoppedEjectedFromQueue(channel);
        entry->animation->release();
        entry->animation = nullptr;
        delete entry;
    }
    m_waiting.clear();
}

// the front request starts; with nothing waiting the playing animation ends normally and the track goes idle
void TrackAnimationController::Track::advanceQueue()
{
    if (m_waiting.empty())
    {
        if (m_playing != nullptr)
        {
            m_playing->setStateStoppedNormal(m_owner.getChannel());
            m_playing->release();
            m_playing   = nullptr;
            m_playingId = m_nextId;
        }
        enterIdle();
        return;
    }

    Pending *const next = m_waiting.front();
    m_waiting.erase(m_waiting.begin());

    startPlaying(next->animation, next->loop, next->blendMode, next->blendTime, next->id);
    next->animation->release();
    next->animation = nullptr;
    delete next;
}

// a linear blend from a playing animation wraps both in a TimedBlendSkeletalAnimation (stops when the blend completes); an unknown blend
// mode leaves no animation, which the original then dereferences
void TrackAnimationController::Track::startPlaying(SkeletalAnimation *animation, bool looping, BlendMode blend, float blendSeconds, int requestId)
{
    animation->setStatePlayInProgress(m_owner.getChannel());

    SkeletalAnimation *incoming = animation;
    if (blend == BM_linearBlend)
    {
        if (m_playing != nullptr)
            incoming = new TimedBlendSkeletalAnimation(m_playing, animation, blendSeconds, TimedBlendSkeletalAnimation::TP_stopWhenBlendCompletes);
    }
    else if (blend != BM_noBlend)
    {
        incoming = nullptr;
    }

    incoming->fetch();
    if (m_playing != nullptr)
        m_playing->release();

    m_playing   = incoming;
    m_playingId = requestId;
    m_looping   = looping;
}

// the template's pre-exit-idle actions, then the track is busy
void TrackAnimationController::Track::leaveIdle()
{
    for (StateChangeAction *action : m_template.getPreExitIdleActions())
        action->doAction(m_owner, *this);
    m_idle = false;
}

// the track is idle, then the template's post-enter-idle actions run
void TrackAnimationController::Track::enterIdle()
{
    m_idle = true;
    for (StateChangeAction *action : m_template.getPostEnterIdleActions())
        action->doAction(m_owner, *this);
}

// whatever plays is stopped explicitly; the template's initial animation (may be none) starts
void TrackAnimationController::Track::restartWithInitialAnimation()
{
    const int channel = m_owner.getChannel();
    if (m_playing != nullptr)
    {
        m_playing->setStateStoppedExplicitlyStopped(channel);
        m_playing->release();
        m_playing = nullptr;
    }

    m_playing = m_template.fetchInitialAnimation(m_owner.getTransformNameMap(), m_owner);
    if (m_playing != nullptr)
        m_playing->setStatePlayInProgress(channel);
}
