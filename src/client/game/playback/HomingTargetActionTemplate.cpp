// HomingTargetActionTemplate.cpp -- see HomingTargetActionTemplate.h.
#include "HomingTargetActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_HTAT = TAG_STR("HTAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void HomingTargetActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_HTAT, create);
    s_installed = true;
    ExitChain::add(remove, "HomingTargetActionTemplate", 0, false);
}

void HomingTargetActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_HTAT);
}

bool HomingTargetActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *HomingTargetActionTemplate::create(Iff &iff)
{
    return new HomingTargetActionTemplate(iff);
}

HomingTargetActionTemplate::HomingTargetActionTemplate(Iff &iff) : m_travelTimeVariable(TAG_NONE), m_startDistanceFractionVariable(TAG_NONE), m_endDistanceFractionVariable(TAG_NONE), m_attackerActorIndex(0), m_defenderActorIndex(1)
{
    iff.enterForm(TAG_HTAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        WarningStrictFatal("unsupported HomingTargetActionTemplate version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

HomingTargetActionTemplate::~HomingTargetActionTemplate() {}

PlaybackAction *HomingTargetActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_homingTarget, *this, "HomingTargetAction", 0x6f9ba0);   // original: new HomingTargetAction; here the factory creates the runtime class
}

void HomingTargetActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_travelTimeVariable = iff.read_uint32();
    m_startDistanceFractionVariable = iff.read_uint32();
    m_endDistanceFractionVariable = iff.read_uint32();
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
