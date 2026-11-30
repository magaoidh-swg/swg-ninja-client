// GrenadeLobActionTemplate.cpp -- see GrenadeLobActionTemplate.h.
#include "GrenadeLobActionTemplate.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

#include <string>

namespace
{
    const Tag TAG_GRLB = TAG_STR("GRLB");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    bool s_installed = false;
}

void GrenadeLobActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_GRLB, create);
    s_installed = true;
    ExitChain::add(remove, "GrenadeLobActionTemplate", 0, false);
}

void GrenadeLobActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_GRLB);
}

bool GrenadeLobActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *GrenadeLobActionTemplate::create(Iff &iff)
{
    return new GrenadeLobActionTemplate(iff);
}

GrenadeLobActionTemplate::GrenadeLobActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_hardpointNameVariable(TAG_NONE), m_gravitationalForceVariable(TAG_NONE), m_airTimeVariable(TAG_NONE), m_sitTimeVariable(TAG_NONE), m_isHitVariable(TAG_NONE), m_throwAnimationThreadIndex(-1), m_throwAnimationActionIndex(-1), m_throwAnimationMessageNameVariable(TAG_STR("AMSG"))
{
    iff.enterForm(TAG_GRLB);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();
}

GrenadeLobActionTemplate::~GrenadeLobActionTemplate() {}

PlaybackAction *GrenadeLobActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_grenadeLob, *this, "GrenadeLobAction", 0x6fa160);   // original: new GrenadeLobAction; here the factory creates the runtime class
}

// the script's string variable m_hardpointNameVariable (+0x10) read into an empty
// std::string; when the script has it, `hardpointName` is set to it (CrcLowerString::set -> set(text, true), normalised).  A missing variable leaves
// `hardpointName` untouched and answers false.
bool GrenadeLobActionTemplate::getHardpointName(const PlaybackScript &script, CrcLowerString &hardpointName) const
{
    std::string name;
    if (!script.getStringVariable(m_hardpointNameVariable, name))
        return false;
    hardpointName.set(name.c_str(), true);
    return true;
}

void GrenadeLobActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_hardpointNameVariable = iff.read_uint32();
    m_gravitationalForceVariable = iff.read_uint32();
    m_airTimeVariable = iff.read_uint32();
    m_sitTimeVariable = iff.read_uint32();
    m_isHitVariable = iff.read_uint32();
    m_throwAnimationThreadIndex = 0;
    m_throwAnimationActionIndex = 2;
    m_throwAnimationMessageNameVariable = TAG_STR("AMSG");
    iff.exitChunk();
    iff.exitForm();
}

void GrenadeLobActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_hardpointNameVariable = iff.read_uint32();
    m_gravitationalForceVariable = iff.read_uint32();
    m_airTimeVariable = iff.read_uint32();
    m_sitTimeVariable = iff.read_uint32();
    m_isHitVariable = iff.read_uint32();
    m_throwAnimationThreadIndex = iff.read_int16();
    m_throwAnimationActionIndex = iff.read_int16();
    m_throwAnimationMessageNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
