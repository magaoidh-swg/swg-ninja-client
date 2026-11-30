// StartTrailsActionTemplate.cpp -- see StartTrailsActionTemplate.h.
#include "StartTrailsActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_TSTR = TAG_STR("TSTR");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    bool s_installed = false;
}

void StartTrailsActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_TSTR, create);
    s_installed = true;
    ExitChain::add(remove, "StartTrailsActionTemplate", 0, false);
}

void StartTrailsActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_TSTR);
}

bool StartTrailsActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *StartTrailsActionTemplate::create(Iff &iff)
{
    return new StartTrailsActionTemplate(iff);
}

StartTrailsActionTemplate::StartTrailsActionTemplate(Iff &iff) : m_actorIndex(0), m_trailBitfieldVariable(TAG_STR("TRBF")), m_swooshFilenameVariable(TAG_STR("SWSH"))
{
    iff.enterForm(TAG_TSTR);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();
}

StartTrailsActionTemplate::~StartTrailsActionTemplate() {}

PlaybackAction *StartTrailsActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_startTrails, *this, "StartTrailsAction", 0x5a70e0);   // original: new StartTrailsAction; here the factory creates the runtime class
}

void StartTrailsActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_trailBitfieldVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}

void StartTrailsActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_trailBitfieldVariable = iff.read_uint32();
    m_swooshFilenameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
