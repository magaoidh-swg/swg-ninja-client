// WaitForBoltActionTemplate.cpp -- see WaitForBoltActionTemplate.h.
#include "WaitForBoltActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_WFBO = TAG_STR("WFBO");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0002 = TAG_STR("0002");
    bool s_installed = false;
}

void WaitForBoltActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_WFBO, create);
    s_installed = true;
    ExitChain::add(remove, "WaitForBoltActionTemplate", 0, false);
}

void WaitForBoltActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_WFBO);
}

bool WaitForBoltActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *WaitForBoltActionTemplate::create(Iff &iff)
{
    return new WaitForBoltActionTemplate(iff);
}

WaitForBoltActionTemplate::WaitForBoltActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_subtractInitialWait(true)
{
    iff.enterForm(TAG_WFBO);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0002)
        load_0002(iff);
    else
        Fatal("WaitForBoltActionTemplate: unsupported version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

WaitForBoltActionTemplate::~WaitForBoltActionTemplate() {}

WaitForBoltActionTemplate::WaitForBoltActionTemplate(int attackerActorIndex, int defenderActorIndex, bool subtractInitialWait)
    : m_attackerActorIndex(attackerActorIndex), m_defenderActorIndex(defenderActorIndex), m_subtractInitialWait(subtractInitialWait)
{
}

PlaybackAction *WaitForBoltActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_waitForBolt, *this, "WaitForBoltAction", 0x6fb1d0);   // original: new WaitForBoltAction; here the factory creates the runtime class
}

void WaitForBoltActionTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
