// PlaybackScriptTemplate.cpp -- see PlaybackScriptTemplate.h.
#include "PlaybackScriptTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackAction.h"
#include "PlaybackActionTemplate.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplateList.h"

namespace
{
    const Tag TAG_PBSC = TAG_STR("PBSC");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_VAR = TAG_STR("VAR ");
    const Tag TAG_STRN = TAG_STR("STRN");
    const Tag TAG_FLOT = TAG_STR("FLOT");
    const Tag TAG_INT = TAG_STR("INT ");
    const Tag TAG_THDS = TAG_STR("THDS");
    const Tag TAG_THRD = TAG_STR("THRD");

    typedef std::map<Tag, PlaybackScriptTemplate::ActionTemplateCreateFunction> ActionTemplateCreationMap;

    ActionTemplateCreationMap &creationMap()
    {
        static ActionTemplateCreationMap s_map;
        return s_map;
    }

    MemoryBlockManager *s_memoryBlockManager = nullptr;
    bool                s_installed = false;

    // the empty maps returned when a script template has no variables of a type
    const PlaybackScriptTemplate::TagStringMap s_emptyStringMap;
    const PlaybackScriptTemplate::TagFloatMap  s_emptyFloatMap;
    const PlaybackScriptTemplate::TagIntMap    s_emptyIntMap;
}

void *PlaybackScriptTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void PlaybackScriptTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void PlaybackScriptTemplate::install()
{
    creationMap().clear();
    s_memoryBlockManager = new MemoryBlockManager("PlaybackScriptTemplate memoryBlockManager", true, static_cast<int>(sizeof(PlaybackScriptTemplate)), 0, 0, 0);
    s_installed = true;
    ExitChain::add(remove, "PlaybackScriptTemplate", 0, false);
}

// destroy the manager, clear the creation map, clear the flag
void PlaybackScriptTemplate::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
    creationMap().clear();
    s_installed = false;
}

bool PlaybackScriptTemplate::isInstalled() { return s_installed; }

// lower_bound; an existing tag is left untouched (no Fatal in retail)
void PlaybackScriptTemplate::registerActionTemplate(const Tag &tag, ActionTemplateCreateFunction createFunction)
{
    creationMap().insert(std::make_pair(tag, createFunction));
}

void PlaybackScriptTemplate::deregisterActionTemplate(const Tag &tag)
{
    creationMap().erase(tag);
}

bool PlaybackScriptTemplate::isActionTemplateRegistered(const Tag &tag)
{
    return creationMap().find(tag) != creationMap().end();
}

int PlaybackScriptTemplate::getRegisteredActionTemplateCount()
{
    return static_cast<int>(creationMap().size());
}

PlaybackScriptTemplate::PlaybackScriptTemplate(Iff &iff, const CrcString &name)
    : m_name(name), m_referenceCount(0), m_supportedActorCount(0), m_threads(new ThreadVector()), m_stringVariables(nullptr),
      m_floatVariables(nullptr), m_intVariables(nullptr)
{
    iff.enterForm(TAG_PBSC);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    // any other version: the retail constructor formats the version name into a local buffer and does nothing with it
    iff.exitForm();
}

PlaybackScriptTemplate::~PlaybackScriptTemplate()
{
    for (ThreadVector::iterator thread = m_threads->begin(); thread != m_threads->end(); ++thread)
        for (PlaybackActionTemplateVector::iterator it = (*thread)->begin(); it != (*thread)->end(); ++it)
            (*it)->release();
    for (ThreadVector::iterator thread = m_threads->begin(); thread != m_threads->end(); ++thread)
        delete *thread;
    delete m_threads;
    delete m_intVariables;
    delete m_floatVariables;
    delete m_stringVariables;
}

// release
void PlaybackScriptTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
    {
        PlaybackScriptTemplateList::stopTracking(this);
        delete const_cast<PlaybackScriptTemplate *>(this);
    }
}

// `PlaybackScript` is allocated from its own MemoryBlockManager.
PlaybackScript *PlaybackScriptTemplate::createPlaybackScript(int priority, const ObjectVector &actors) const
{
    return new PlaybackScript(this, priority, actors);
}

// no range check in retail; out of range indices are rejected here instead of reading beyond the vector
PlaybackScriptTemplate::ActorActivity PlaybackScriptTemplate::getActorActivity(int actorIndex) const
{
    if (actorIndex < 0 || actorIndex >= static_cast<int>(m_actorActivityVector.size()))
    {
        WarningStrictFatal("PlaybackScriptTemplate::getActorActivity: actorIndex arg [%d] out of valid range.", actorIndex);
        return AA_notActive;
    }
    return static_cast<ActorActivity>(m_actorActivityVector[static_cast<size_t>(actorIndex)]);
}

int PlaybackScriptTemplate::getThreadCount() const
{
    return static_cast<int>(m_threads->size());
}

// a new vector with one PlaybackAction per action template of the thread (vtable slot 0 of each template)
PlaybackScriptTemplate::PlaybackActionVector *PlaybackScriptTemplate::createThreadActions(int threadIndex) const
{
    const PlaybackActionTemplateVector *actionTemplates = (*m_threads)[static_cast<size_t>(threadIndex)];
    PlaybackActionVector *actions = new PlaybackActionVector(actionTemplates->size(), nullptr);
    PlaybackActionVector::iterator out = actions->begin();
    for (PlaybackActionTemplateVector::const_iterator it = actionTemplates->begin(); it != actionTemplates->end(); ++it, ++out)
        *out = (*it)->createPlaybackAction();
    return actions;
}

const PlaybackScriptTemplate::TagStringMap &PlaybackScriptTemplate::getInitialStringVariables() const
{
    return m_stringVariables ? *m_stringVariables : s_emptyStringMap;
}

const PlaybackScriptTemplate::TagFloatMap &PlaybackScriptTemplate::getInitialFloatVariables() const
{
    return m_floatVariables ? *m_floatVariables : s_emptyFloatMap;
}

const PlaybackScriptTemplate::TagIntMap &PlaybackScriptTemplate::getInitialIntVariables() const
{
    return m_intVariables ? *m_intVariables : s_emptyIntMap;
}

int PlaybackScriptTemplate::getActionTemplateCount(int threadIndex) const
{
    return static_cast<int>((*m_threads)[static_cast<size_t>(threadIndex)]->size());
}

const PlaybackActionTemplate *PlaybackScriptTemplate::getActionTemplate(int threadIndex, int actionIndex) const
{
    return (*(*m_threads)[static_cast<size_t>(threadIndex)])[static_cast<size_t>(actionIndex)];
}

// The VAR form of both versions (contain the same sequence): STRN, FLOT and INT chunks are each optional; every record is a
// uint32 tag followed by the default value; inserting an already present tag keeps the first value (std::map::insert semantics, etc.).
void PlaybackScriptTemplate::loadVariables(Iff &iff)
{
    iff.enterForm(TAG_VAR);
    if (iff.enterChunk(TAG_STRN))
    {
        m_stringVariables = new TagStringMap();
        while (iff.getChunkLengthLeft() != 0)
        {
            const Tag name = iff.read_uint32();
            std::string value = iff.read_string();        // reads into a 1024 byte stack buffer
            if (value.size() > 1023)
                value.resize(1023);
            m_stringVariables->insert(std::make_pair(name, value));
        }
        iff.exitChunk();
    }
    if (iff.enterChunk(TAG_FLOT))
    {
        m_floatVariables = new TagFloatMap();
        while (iff.getChunkLengthLeft() != 0)
        {
            const Tag name = iff.read_uint32();
            const float value = iff.read_float();
            m_floatVariables->insert(std::make_pair(name, value));
        }
        iff.exitChunk();
    }
    if (iff.enterChunk(TAG_INT))
    {
        m_intVariables = new TagIntMap();
        while (iff.getChunkLengthLeft() != 0)
        {
            const Tag name = iff.read_uint32();
            const int value = iff.read_int32();
            m_intVariables->insert(std::make_pair(name, value));
        }
        iff.exitChunk();
    }
    iff.exitForm();
}

// The THDS form of both versions: one THRD per thread, each holding action template FORMs resolved through the creation map.
void PlaybackScriptTemplate::loadThreads(Iff &iff)
{
    iff.enterForm(TAG_THDS);
    PlaybackActionTemplateVector scratch;
    while (!iff.atEndOfForm())
    {
        iff.enterForm(TAG_THRD);
        scratch.clear();
        while (!iff.atEndOfForm())
        {
            const Tag typeTag = iff.getCurrentName();
            ActionTemplateCreationMap::const_iterator creator = creationMap().find(typeTag);
            if (creator == creationMap().end())
            {
                Fatal("unknown action template type [%s]", tagToString(typeTag).c_str());
                return;   // Fatal normally does not return (the retail code would dereference the end iterator)
            }
            PlaybackActionTemplate *actionTemplate = (*creator->second)(iff);
            actionTemplate->fetch();                 // `++template->refCount` (offset +4)
            scratch.push_back(actionTemplate);
        }
        m_threads->push_back(new PlaybackActionTemplateVector(scratch));
        iff.exitForm();
    }
    iff.exitForm();
}

// every actor is AA_activeAlways (the INFO chunk holds only the int16 count)
void PlaybackScriptTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_supportedActorCount = iff.read_int16();
    m_actorActivityVector.assign(static_cast<size_t>(m_supportedActorCount < 0 ? 0 : m_supportedActorCount), 0);
    for (size_t i = 0; i < m_actorActivityVector.size(); ++i)
        m_actorActivityVector[i] = AA_activeAlways;
    iff.exitChunk();
    loadVariables(iff);
    loadThreads(iff);
    iff.exitForm();
}

// INFO holds the int16 count and one uint8 activity per actor
void PlaybackScriptTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    m_supportedActorCount = iff.read_int16();
    m_actorActivityVector.assign(static_cast<size_t>(m_supportedActorCount < 0 ? 0 : m_supportedActorCount), 0);
    for (size_t i = 0; i < m_actorActivityVector.size(); ++i)
        m_actorActivityVector[i] = iff.read_uint8();
    iff.exitChunk();
    loadVariables(iff);
    loadThreads(iff);
    iff.exitForm();
}
