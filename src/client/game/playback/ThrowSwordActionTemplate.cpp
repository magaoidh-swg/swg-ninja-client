// ThrowSwordActionTemplate.cpp -- see ThrowSwordActionTemplate.h.
#include "ThrowSwordActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_THSW = TAG_STR("THSW");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
    MemoryBlockManager *s_memoryBlockManager = nullptr;   // pool created
}

void *ThrowSwordActionTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void ThrowSwordActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void ThrowSwordActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("ThrowSwordActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(ThrowSwordActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_THSW, create);
    s_installed = true;
    ExitChain::add(remove, "ThrowSwordActionTemplate", 0, false);
}

void ThrowSwordActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_THSW);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool ThrowSwordActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *ThrowSwordActionTemplate::create(Iff &iff)
{
    return new ThrowSwordActionTemplate(iff);
}

ThrowSwordActionTemplate::ThrowSwordActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_hardpointNameVariable(TAG_NONE), m_yawRateVariable(TAG_NONE), m_throwSpeedVariable(TAG_NONE), m_damageVariable(TAG_NONE), m_missExtentMultiplierVariable(TAG_NONE), m_hitExtentMultiplierVariable(TAG_NONE), m_hitEventNameVariable(TAG_NONE), m_hitDefenderActionNameVariable(TAG_NONE), m_catchTimeDurationVariable(TAG_NONE), m_catchSwordActionNameVariable(TAG_NONE)
{
    iff.enterForm(TAG_THSW);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

ThrowSwordActionTemplate::~ThrowSwordActionTemplate() {}

PlaybackAction *ThrowSwordActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_throwSword, *this, "ThrowSwordAction", 0x5f7500);   // original: new ThrowSwordAction
}

void ThrowSwordActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_damageVariable = iff.read_uint32();
    m_hardpointNameVariable = iff.read_uint32();
    m_yawRateVariable = iff.read_uint32();
    m_throwSpeedVariable = iff.read_uint32();
    m_missExtentMultiplierVariable = iff.read_uint32();
    m_hitExtentMultiplierVariable = iff.read_uint32();
    m_hitEventNameVariable = iff.read_uint32();
    m_hitDefenderActionNameVariable = iff.read_uint32();
    m_catchTimeDurationVariable = iff.read_uint32();
    m_catchSwordActionNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
