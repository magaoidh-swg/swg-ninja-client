// PlaybackScript.cpp -- the class layout is described in PlaybackScript.h.  The warning texts are the original program's own strings.
#include "PlaybackScript.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PlaybackAction.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    MemoryBlockManager *s_scriptPool          = nullptr;
    bool                s_ready               = false;
    bool                s_reportTimeouts      = false;     // ClientAnimation/logPlaybackScriptTimeouts (not read by retail code)
    bool                s_reportUnknownLookup = false;     // ClientAnimation/logUndefinedVariableAccess

    // the posture-change variables tested by isActorActive: 'AEPS' for actor 0, 'AEPS' + 0x03000000 = 'DEPS' for any other actor
    constexpr Tag kAttackerPosture = TAG_STR("AEPS");
    constexpr Tag kDefenderPosture = TAG_STR("DEPS");

    // the program's miss reports of the variable accessors
    const char *const kSetUnknownString = "caller tried to set unknown string variable [%s] on PlaybackScript from [%s]\n";
    const char *const kGetUnknownString = "caller tried to get unknown string variable [%s] on PlaybackScript from [%s]\n";
    const char *const kSetUnknownFloat  = "caller tried to set unknown float variable [%s] on PlaybackScript from [%s]\n";
    const char *const kGetUnknownFloat  = "caller tried to get unknown float variable [%s] on PlaybackScript from [%s]\n";
    const char *const kGetUnknownInt    = "caller tried to get unknown int variable [%s] on PlaybackScript from [%s]\n";
    const char *const kSetUnknownInt    = "caller tried to set unknown int variable [%s] on PlaybackScript from [%s]\n";

    // Every variable accessor has one shape: a map lookup, the value on a hit; on a miss the release code formats the tag (isprint, '?' otherwise)
    // and warns only while ClientAnimation/logUndefinedVariableAccess is on.
    bool reportMiss(const char *text, const Tag &key, const char *scriptName)
    {
        if (s_reportUnknownLookup)
            Warning(text, tagToString(key).c_str(), scriptName);
        return false;
    }

    template <typename Table, typename Value>
    bool overwrite(Table &table, const Tag &key, const Value &incoming)
    {
        const auto hit = table.find(key);
        if (hit == table.end())
            return false;
        hit->second = incoming;
        return true;
    }

    template <typename Table, typename Value>
    bool copyOut(const Table &table, const Tag &key, Value &out)
    {
        const auto hit = table.find(key);
        if (hit == table.end())
            return false;
        out = hit->second;
        return true;
    }

    // thread-major, then action order -- the order of every "tell all actions" loop of the original
    template <typename Threads, typename Visit>
    void visitActions(const Threads &threads, Visit visit)
    {
        for (const auto *list : threads)
        {
            for (PlaybackAction *step : *list)
                visit(*step);
        }
    }

    std::size_t threadSlots(const PlaybackScriptTemplate *source)
    {
        return static_cast<std::size_t>(source->getThreadCount());
    }

    bool inside(int position, std::size_t limit)
    {
        return position >= 0 && static_cast<std::size_t>(position) < limit;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// pool and installation

// Allocates from the shared pool once install has made it.
void *PlaybackScript::operator new(size_t requested)
{
    return (s_scriptPool != nullptr) ? s_scriptPool->allocate(false) : ::operator new(requested);
}

void PlaybackScript::operator delete(void *block)
{
    if (block == nullptr)
        return;
    if (s_scriptPool != nullptr)
        s_scriptPool->free(block);
    else
        ::operator delete(block);
}

// Sets up the pool (shared, one element per script), the ready flag and the ExitChain entry.  The two DebugFlags are
// reachable through the setters below.
void PlaybackScript::install()
{
    const int elementBytes = static_cast<int>(sizeof(PlaybackScript));
    s_scriptPool = new MemoryBlockManager("PlaybackScript memoryBlockManager", true, elementBytes, 0, 0, 0);
    s_ready      = true;
    ExitChain::add(&PlaybackScript::remove, "PlaybackScript", 0, false);
}

// clears the flag, then tears the pool down
void PlaybackScript::remove()
{
    s_ready = false;
    MemoryBlockManager *const doomed = s_scriptPool;
    s_scriptPool = nullptr;
    delete doomed;
}

bool PlaybackScript::isInstalled()
{
    return s_ready;
}

void PlaybackScript::setLogPlaybackScriptTimeouts(bool on)
{
    s_reportTimeouts = on;
}

void PlaybackScript::setLogUndefinedVariableAccess(bool on)
{
    s_reportUnknownLookup = on;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// life cycle

// every per-thread vector is sized from the template, the variable maps start as the template's initial values; then the
// template reference, the actor watchers, the thread action lists and finally one notifyActorAdded per present actor and action
PlaybackScript::PlaybackScript(const PlaybackScriptTemplate *source, int rank, const std::vector<Object *> &cast)
    : m_playbackScriptTemplate(source),
      m_actors(cast.size()),
      m_threads(threadSlots(source), nullptr),
      m_threadActionIndices(threadSlots(source), 0),
      m_threadUpdateTimes(threadSlots(source), 0.0f),
      m_localStringVariables(source->getInitialStringVariables()),
      m_localFloatVariables(source->getInitialFloatVariables()),
      m_localIntVariables(source->getInitialIntVariables()),
      m_objectVariables(),
      m_abortRequested(false),
      m_priority(rank)
{
    source->fetch();

    for (std::size_t slot = 0; slot < cast.size(); ++slot)
        m_actors[slot] = cast[slot];

    for (std::size_t lane = 0; lane < m_threads.size(); ++lane)
        m_threads[lane] = source->createThreadActions(static_cast<int>(lane));

    sendInitialNotifications();
}

// cleanup on every action, every present actor removed (so the actions hear about it), the actions and their lists deleted
// the template released
PlaybackScript::~PlaybackScript()
{
    callCleanupOnAllActions();

    for (std::size_t slot = 0; slot < m_actors.size(); ++slot)
    {
        if (m_actors[slot].getPointer() != nullptr)
            removeActor(static_cast<int>(slot));
    }

    for (auto *list : m_threads)
    {
        for (PlaybackAction *step : *list)
            delete step;
        delete list;
    }

    const PlaybackScriptTemplate *const source = m_playbackScriptTemplate;
    m_playbackScriptTemplate = nullptr;
    source->release();
}

// runs every thread from its current action until one action keeps running.  The thread table, the index table and the time
// table are re-read on every step because an action may add threads or actions (or stop actions) while it runs.  A running action accumulates
// time; once its accumulated time exceeds getMaxReasonableUpdateTime ("fcomp acc / test ah,5 / jp": only an ordered max < acc) the thread
// moves past it.
bool PlaybackScript::update(float deltaSeconds)
{
    if (m_abortRequested)
        return false;

    bool anyBusy = false;
    for (std::size_t lane = 0; lane < m_threads.size(); ++lane)
    {
        for (;;)
        {
            const PlaybackActionVector &steps = *m_threads[lane];
            const int at = m_threadActionIndices[lane];
            if (at >= static_cast<int>(steps.size()))
                break;

            PlaybackAction &step = *steps[static_cast<std::size_t>(at)];
            const bool continuing = step.update(deltaSeconds, *this);
            if (m_abortRequested)
                return false;

            if (continuing)
            {
                const float spent = deltaSeconds + m_threadUpdateTimes[lane];
                m_threadUpdateTimes[lane] = spent;
                if (!(step.getMaxReasonableUpdateTime() < spent))
                {
                    anyBusy = true;
                    break;
                }
                // over its time budget: the thread gives up on the action (retail has no timeout report here)
            }

            m_threadUpdateTimes[lane] = 0.0f;
            ++m_threadActionIndices[lane];
        }
    }
    return anyBusy;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// actors

// the size of the actor table (not the template's actor count)
int PlaybackScript::getSupportedActorCount() const
{
    return static_cast<int>(m_actors.size());
}

// null for an index outside the table
const Object *PlaybackScript::getActor(int slot) const
{
    if (!inside(slot, m_actors.size()))
        return nullptr;
    return m_actors[static_cast<std::size_t>(slot)].getPointer();
}

Object *PlaybackScript::getActor(int slot)
{
    if (!inside(slot, m_actors.size()))
        return nullptr;
    return m_actors[static_cast<std::size_t>(slot)].getPointer();
}

// the template's activity table
PlaybackScript::ActorActivity PlaybackScript::getActorActivity(int slot) const
{
    return static_cast<ActorActivity>(m_playbackScriptTemplate->getActorActivity(slot));
}

// "always": the actor exists; "if posture change": the actor exists and its posture-change int variable is set and >= 0
bool PlaybackScript::isActorActive(int slot) const
{
    const ActorActivity activity = getActorActivity(slot);
    if (activity == AA_activeAlways)
        return getActor(slot) != nullptr;
    if (activity != AA_activeIfPostureChange || getActor(slot) == nullptr)
        return false;

    int posture = -1;
    const bool known = getIntVariable((slot == 0) ? kAttackerPosture : kDefenderPosture, posture);
    return known && posture >= 0;
}

// the "from [%s]" part of the warnings: the template's name (getString)
const char *PlaybackScript::getPlaybackScriptTemplateName() const
{
    return (m_playbackScriptTemplate != nullptr) ? m_playbackScriptTemplate->getName().getString() : "<no playback script template>";
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// variables

bool PlaybackScript::setStringVariable(const Tag &key, const std::string &incoming)
{
    return overwrite(m_localStringVariables, key, incoming) || reportMiss(kSetUnknownString, key, getPlaybackScriptTemplateName());
}

bool PlaybackScript::getStringVariable(const Tag &key, std::string &out) const
{
    return copyOut(m_localStringVariables, key, out) || reportMiss(kGetUnknownString, key, getPlaybackScriptTemplateName());
}

bool PlaybackScript::setFloatVariable(const Tag &key, float incoming)
{
    return overwrite(m_localFloatVariables, key, incoming) || reportMiss(kSetUnknownFloat, key, getPlaybackScriptTemplateName());
}

bool PlaybackScript::getFloatVariable(const Tag &key, float &out) const
{
    return copyOut(m_localFloatVariables, key, out) || reportMiss(kGetUnknownFloat, key, getPlaybackScriptTemplateName());
}

bool PlaybackScript::getIntVariable(const Tag &key, int &out) const
{
    return copyOut(m_localIntVariables, key, out) || reportMiss(kGetUnknownInt, key, getPlaybackScriptTemplateName());
}

// the only setter that may create its variable
bool PlaybackScript::setIntVariable(const Tag &key, int incoming, bool mayCreate)
{
    if (overwrite(m_localIntVariables, key, incoming))
        return true;
    if (!mayCreate)
        return reportMiss(kSetUnknownInt, key, getPlaybackScriptTemplateName());
    m_localIntVariables.emplace(key, incoming);
    return true;
}

// a null object changes nothing; a new tag gets a watcher, an existing one is re-pointed only when the object differs
void PlaybackScript::setObjectVariable(const Tag &key, Object *target)
{
    if (target == nullptr)
        return;

    const auto hit = m_objectVariables.find(key);
    if (hit != m_objectVariables.end())
    {
        if (hit->second.getPointer() != target)
            hit->second = target;
        return;
    }
    m_objectVariables.insert(std::make_pair(key, Watcher<Object>(target)));
}

Object *PlaybackScript::getObjectVariable(const Tag &key) const
{
    const auto hit = m_objectVariables.find(key);
    return (hit != m_objectVariables.end()) ? hit->second.getPointer() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// threads and actions

int PlaybackScript::getThreadCount() const
{
    return static_cast<int>(m_threads.size());
}

// an empty action list, action index 0 and no accumulated time; returns the new thread's index
int PlaybackScript::addThread()
{
    const int created = static_cast<int>(m_threads.size());
    m_threads.push_back(new PlaybackActionVector());
    m_threadActionIndices.push_back(0);
    m_threadUpdateTimes.push_back(0.0f);
    return created;
}

// retail indexes without a check; the reconstruction refuses a thread index outside the table
int PlaybackScript::getActionCount(int lane) const
{
    const int lanes = static_cast<int>(m_threads.size());
    if (inside(lane, m_threads.size()))
        return static_cast<int>(m_threads[static_cast<std::size_t>(lane)]->size());
    WarningStrictFatal("PlaybackScript::getActionCount: no thread %d (%d threads).", lane, lanes);
    return 0;
}

// retail indexes without a check; out of range requests yield null here
PlaybackAction *PlaybackScript::getAction(int lane, int position)
{
    const int lanes = static_cast<int>(m_threads.size());
    if (!inside(lane, m_threads.size()))
    {
        WarningStrictFatal("PlaybackScript::getAction: no thread %d (%d threads).", lane, lanes);
        return nullptr;
    }
    const PlaybackActionVector &steps = *m_threads[static_cast<std::size_t>(lane)];
    if (!inside(position, steps.size()))
    {
        WarningStrictFatal("PlaybackScript::getAction: thread %d has no action %d.", lane, position);
        return nullptr;
    }
    return steps[static_cast<std::size_t>(position)];
}

// appended, then told about every present actor
void PlaybackScript::addAction(int lane, PlaybackAction *step)
{
    if (step != nullptr && inside(lane, m_threads.size()))
    {
        m_threads[static_cast<std::size_t>(lane)]->push_back(step);
        sendInitialNotificationsToAction(*step);
        return;
    }
    WarningStrictFatal("PlaybackScript::addAction: rejected (thread %d, action %p).", lane, static_cast<void *>(step));
}

// an action the thread has not passed yet is stopped (vtable slot 5) and the thread resumes after it
void PlaybackScript::stopAction(int lane, int position)
{
    PlaybackAction *const step = getAction(lane, position);
    if (step == nullptr)
        return;
    if (position < m_threadActionIndices[static_cast<std::size_t>(lane)])
        return;

    step->stop(*this);
    m_threadActionIndices[static_cast<std::size_t>(lane)] = position + 1;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// notifications

// actor-major: for each present actor every action of every thread hears notifyActorAdded
void PlaybackScript::sendInitialNotifications()
{
    for (std::size_t slot = 0; slot < m_actors.size(); ++slot)
    {
        if (m_actors[slot].getPointer() == nullptr)
            continue;
        const int actorSlot = static_cast<int>(slot);
        visitActions(m_threads, [this, actorSlot](PlaybackAction &step) { step.notifyActorAdded(*this, actorSlot); });
    }
}

void PlaybackScript::sendInitialNotificationsToAction(PlaybackAction &step)
{
    for (std::size_t slot = 0; slot < m_actors.size(); ++slot)
    {
        if (m_actors[slot].getPointer() != nullptr)
            step.notifyActorAdded(*this, static_cast<int>(slot));
    }
}

// every action hears notifyRemovingActor, then the watcher lets the actor go
void PlaybackScript::removeActor(int slot)
{
    if (m_actors[static_cast<std::size_t>(slot)].getPointer() == nullptr)
        return;

    visitActions(m_threads, [this, slot](PlaybackAction &step) { step.notifyRemovingActor(*this, slot); });
    m_actors[static_cast<std::size_t>(slot)] = static_cast<Object *>(nullptr);
}

void PlaybackScript::callCleanupOnAllActions()
{
    visitActions(m_threads, [this](PlaybackAction &step) { step.cleanup(*this); });
}
