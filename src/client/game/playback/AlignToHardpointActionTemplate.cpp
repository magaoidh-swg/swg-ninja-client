// AlignToHardpointActionTemplate.cpp -- see AlignToHardpointActionTemplate.h.
#include "AlignToHardpointActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_ALHP = TAG_STR("ALHP");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void AlignToHardpointActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_ALHP, create);
    s_installed = true;
    ExitChain::add(remove, "AlignToHardpointActionTemplate", 0, false);
}

void AlignToHardpointActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_ALHP);
}

bool AlignToHardpointActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *AlignToHardpointActionTemplate::create(Iff &iff)
{
    return new AlignToHardpointActionTemplate(iff);
}

AlignToHardpointActionTemplate::AlignToHardpointActionTemplate(Iff &iff) : m_moveActorIndex(-1), m_alignmentActorIndex(-1), m_alignmentHardpointNameVariable(TAG_NONE)
{
    iff.enterForm(TAG_ALHP);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

AlignToHardpointActionTemplate::~AlignToHardpointActionTemplate() {}

PlaybackAction *AlignToHardpointActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_alignToHardpoint, *this, "AlignToHardpointAction", 0x6fc240);   // original: new AlignToHardpointAction; here the factory creates the runtime class
}

void AlignToHardpointActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_moveActorIndex = iff.read_int16();
    m_alignmentActorIndex = iff.read_int16();
    m_alignmentHardpointNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
