// ArcTargetActionTemplate.cpp -- see ArcTargetActionTemplate.h.
#include "ArcTargetActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_ATAT = TAG_STR("ATAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    bool s_installed = false;
}

void ArcTargetActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_ATAT, create);
    s_installed = true;
    ExitChain::add(remove, "ArcTargetActionTemplate", 0, false);
}

void ArcTargetActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_ATAT);
}

bool ArcTargetActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *ArcTargetActionTemplate::create(Iff &iff)
{
    return new ArcTargetActionTemplate(iff);
}

ArcTargetActionTemplate::ArcTargetActionTemplate(Iff &iff) : m_arcTimeVariable(TAG_STR("ATTL")), m_distanceMultipleVariable(TAG_STR("ADML")), m_heightMultipleVariable(TAG_STR("AHML")), m_attackerActorIndex(-1), m_defenderActorIndex(-1)
{
    iff.enterForm(TAG_ATAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();
}

ArcTargetActionTemplate::~ArcTargetActionTemplate() {}

PlaybackAction *ArcTargetActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_arcTarget, *this, "ArcTargetAction", 0x6fbbd0);   // original: new ArcTargetAction; here the factory creates the runtime class
}

void ArcTargetActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_arcTimeVariable = iff.read_uint32();
    m_distanceMultipleVariable = iff.read_uint32();
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}

void ArcTargetActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_arcTimeVariable = iff.read_uint32();
    m_distanceMultipleVariable = iff.read_uint32();
    m_heightMultipleVariable = iff.read_uint32();
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
