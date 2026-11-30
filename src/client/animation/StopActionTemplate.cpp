// StopActionTemplate.cpp -- see StopActionTemplate.h.
#include "StopActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    const Tag TAG_STOP = TAG_STR("STOP");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    bool                s_installed = false;
}

// The original manager has element size 0x10 == sizeof(StopActionTemplate) on x86; sizeof is used so a 64 bit test build stays safe.
void *StopActionTemplate::operator new(size_t size)
{
    (void)size;
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void StopActionTemplate::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

// create the manager, register "STOP", ExitChain callback
void StopActionTemplate::install()
{
    s_memoryBlockManager = new MemoryBlockManager("StopActionTemplate memoryBlockManager", true, static_cast<int>(sizeof(StopActionTemplate)), 0, 0, 0);
    PlaybackScriptTemplate::registerActionTemplate(TAG_STOP, create);
    s_installed = true;
    ExitChain::add(remove, "StopActionTemplate", 0, false);
}

// clear the flag, deregister the tag, then (destroy the manager)
void StopActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_STOP);
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

PlaybackActionTemplate *StopActionTemplate::create(Iff &iff)
{
    return new StopActionTemplate(iff);
}

StopActionTemplate::StopActionTemplate(Iff &iff) : m_threadIndex(-1), m_actionIndex(-1)
{
    iff.enterForm(TAG_STOP);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        Fatal("Unsupported StopActionTemplate version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

StopActionTemplate::~StopActionTemplate() {}

PlaybackAction *StopActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

// stop the specified action and report "finished" (`and eax, 0xffffff00`)
bool StopActionTemplate::update(float, PlaybackScript &script) const
{
    script.stopAction(m_threadIndex, m_actionIndex);
    return false;
}

void StopActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_threadIndex = iff.read_int16();
    m_actionIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
