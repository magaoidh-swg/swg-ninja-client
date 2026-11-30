// HardpointTargetActionTemplate.cpp -- see HardpointTargetActionTemplate.h.
#include "HardpointTargetActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_HPTA = TAG_STR("HPTA");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
    MemoryBlockManager *s_memoryBlockManager = nullptr;   // pool created
}

void *HardpointTargetActionTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void HardpointTargetActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void HardpointTargetActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("HardpointTargetActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(HardpointTargetActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_HPTA, create);
    s_installed = true;
    ExitChain::add(remove, "HardpointTargetActionTemplate", 0, false);
}

void HardpointTargetActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_HPTA);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool HardpointTargetActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *HardpointTargetActionTemplate::create(Iff &iff)
{
    return new HardpointTargetActionTemplate(iff);
}

HardpointTargetActionTemplate::HardpointTargetActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_hardpointNameVariable(TAG_NONE)
{
    iff.enterForm(TAG_HPTA);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

HardpointTargetActionTemplate::~HardpointTargetActionTemplate() {}

PlaybackAction *HardpointTargetActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_hardpointTarget, *this, "HardpointTargetAction", 0x5fbbf0);   // original: new HardpointTargetAction
}

void HardpointTargetActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_hardpointNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
