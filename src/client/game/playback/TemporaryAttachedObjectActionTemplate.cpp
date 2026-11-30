// TemporaryAttachedObjectActionTemplate.cpp -- see TemporaryAttachedObjectActionTemplate.h.
#include "TemporaryAttachedObjectActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_TOAT = TAG_STR("TOAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
    MemoryBlockManager *s_memoryBlockManager = nullptr;   // pool created
}

void *TemporaryAttachedObjectActionTemplate::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void TemporaryAttachedObjectActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void TemporaryAttachedObjectActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("TemporaryAttachedObjectActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(TemporaryAttachedObjectActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_TOAT, create);
    s_installed = true;
    ExitChain::add(remove, "TemporaryAttachedObjectActionTemplate", 0, false);
}

void TemporaryAttachedObjectActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_TOAT);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool TemporaryAttachedObjectActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *TemporaryAttachedObjectActionTemplate::create(Iff &iff)
{
    return new TemporaryAttachedObjectActionTemplate(iff);
}

TemporaryAttachedObjectActionTemplate::TemporaryAttachedObjectActionTemplate(Iff &iff) : m_isCreateCommand(false), m_objectTemplateNameVariable(TAG_NONE), m_hardpointNameVariable(TAG_NONE), m_actorIndex(-1), m_createCommandThreadIndex(255), m_createCommandActionIndex(255)
{
    iff.enterForm(TAG_TOAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

TemporaryAttachedObjectActionTemplate::~TemporaryAttachedObjectActionTemplate() {}

PlaybackAction *TemporaryAttachedObjectActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_temporaryAttachedObject, *this, "TemporaryAttachedObjectAction", 0x5f87c0);   // original: new TemporaryAttachedObjectAction
}

void TemporaryAttachedObjectActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_isCreateCommand = iff.read_uint8() != 0;
    m_objectTemplateNameVariable = iff.read_uint32();
    m_hardpointNameVariable = iff.read_uint32();
    m_actorIndex = iff.read_uint8();
    m_createCommandThreadIndex = iff.read_uint8();
    m_createCommandActionIndex = iff.read_uint8();
    iff.exitChunk();
    iff.exitForm();
}
