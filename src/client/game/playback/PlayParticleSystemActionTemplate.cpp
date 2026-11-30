// PlayParticleSystemActionTemplate.cpp -- see PlayParticleSystemActionTemplate.h.
#include "PlayParticleSystemActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_PPRT = TAG_STR("PPRT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
    MemoryBlockManager *s_memoryBlockManager = nullptr;   // pool created
}

void *PlayParticleSystemActionTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void PlayParticleSystemActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void PlayParticleSystemActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("PlayParticleSystemActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(PlayParticleSystemActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_PPRT, create);
    s_installed = true;
    ExitChain::add(remove, "PlayParticleSystemActionTemplate", 0, false);
}

void PlayParticleSystemActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_PPRT);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool PlayParticleSystemActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *PlayParticleSystemActionTemplate::create(Iff &iff)
{
    return new PlayParticleSystemActionTemplate(iff);
}

PlayParticleSystemActionTemplate::PlayParticleSystemActionTemplate(Iff &iff) : m_emittingActorIndex(-1), m_hardpointNameTag(TAG_NONE), m_appearanceNameTag(TAG_NONE), m_timeDurationTag(TAG_NONE), m_loopSoundNameTag(TAG_NONE), m_startSoundNameTag(TAG_NONE), m_stopSoundNameTag(TAG_NONE)
{
    iff.enterForm(TAG_PPRT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        Fatal("PlayParticleSystemActionTemplate: unsupported version format [%s].", tagToString(version).c_str());
    iff.exitForm();
}

PlayParticleSystemActionTemplate::~PlayParticleSystemActionTemplate() {}

PlaybackAction *PlayParticleSystemActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_playParticleSystem, *this, "PlayParticleSystemAction", 0x5fac20);   // original: new PlayParticleSystemAction
}

void PlayParticleSystemActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_emittingActorIndex = iff.read_int16();
    m_hardpointNameTag = iff.read_uint32();
    m_appearanceNameTag = iff.read_uint32();
    m_timeDurationTag = iff.read_uint32();
    m_loopSoundNameTag = iff.read_uint32();
    m_startSoundNameTag = iff.read_uint32();
    m_stopSoundNameTag = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
