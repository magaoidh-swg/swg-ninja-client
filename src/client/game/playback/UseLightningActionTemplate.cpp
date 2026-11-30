// UseLightningActionTemplate.cpp -- see UseLightningActionTemplate.h.
#include "UseLightningActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_ULAT = TAG_STR("ULAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    bool s_installed = false;
    MemoryBlockManager *s_memoryBlockManager = nullptr;   // pool created
}

void *UseLightningActionTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void UseLightningActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void UseLightningActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("UseLightningActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(UseLightningActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_ULAT, create);
    s_installed = true;
    ExitChain::add(remove, "UseLightningActionTemplate", 0, false);
}

void UseLightningActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_ULAT);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool UseLightningActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *UseLightningActionTemplate::create(Iff &iff)
{
    return new UseLightningActionTemplate(iff);
}

UseLightningActionTemplate::UseLightningActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_appearanceTemplateVariableTag(TAG_NONE), m_hardpointVariableTag0(TAG_NONE), m_hardpointVariableTag1(TAG_NONE), m_levelVariableTag(TAG_NONE), m_totalTimeVariableTag(TAG_NONE), m_growTimeFractionVariableTag(TAG_NONE), m_deathTimeFractionVariableTag(TAG_NONE), m_beginSoundVariableTag(TAG_NONE), m_loopSoundVariableTag(TAG_NONE), m_endSoundVariableTag(TAG_NONE), m_beamRotationRadiusVariableTag(TAG_NONE), m_beamRotationRateVariableTag(TAG_NONE)
{
    iff.enterForm(TAG_ULAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    else
        Fatal("Unsupported UseLightningActionTemplate version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

UseLightningActionTemplate::~UseLightningActionTemplate() {}

PlaybackAction *UseLightningActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_useLightning, *this, "UseLightningAction", 0x5f5880);   // original: new UseLightningAction
}

void UseLightningActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_hardpointVariableTag0 = iff.read_uint32();
    m_hardpointVariableTag1 = iff.read_uint32();
    m_levelVariableTag = iff.read_uint32();
    m_totalTimeVariableTag = iff.read_uint32();
    m_growTimeFractionVariableTag = iff.read_uint32();
    m_deathTimeFractionVariableTag = iff.read_uint32();
    m_beginSoundVariableTag = iff.read_uint32();
    m_loopSoundVariableTag = iff.read_uint32();
    m_endSoundVariableTag = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}

void UseLightningActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_appearanceTemplateVariableTag = iff.read_uint32();
    m_hardpointVariableTag0 = iff.read_uint32();
    m_hardpointVariableTag1 = iff.read_uint32();
    m_levelVariableTag = iff.read_uint32();
    m_totalTimeVariableTag = iff.read_uint32();
    m_growTimeFractionVariableTag = iff.read_uint32();
    m_deathTimeFractionVariableTag = iff.read_uint32();
    m_beginSoundVariableTag = iff.read_uint32();
    m_loopSoundVariableTag = iff.read_uint32();
    m_endSoundVariableTag = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}

void UseLightningActionTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_appearanceTemplateVariableTag = iff.read_uint32();
    m_hardpointVariableTag0 = iff.read_uint32();
    m_hardpointVariableTag1 = iff.read_uint32();
    m_levelVariableTag = iff.read_uint32();
    m_totalTimeVariableTag = iff.read_uint32();
    m_growTimeFractionVariableTag = iff.read_uint32();
    m_deathTimeFractionVariableTag = iff.read_uint32();
    m_beginSoundVariableTag = iff.read_uint32();
    m_loopSoundVariableTag = iff.read_uint32();
    m_endSoundVariableTag = iff.read_uint32();
    m_beamRotationRadiusVariableTag = iff.read_uint32();
    m_beamRotationRateVariableTag = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
