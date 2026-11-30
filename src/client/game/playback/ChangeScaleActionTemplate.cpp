// ChangeScaleActionTemplate.cpp -- see ChangeScaleActionTemplate.h.
#include "ChangeScaleActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_SCAL = TAG_STR("SCAL");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void ChangeScaleActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_SCAL, create);
    s_installed = true;
    ExitChain::add(remove, "ChangeScaleActionTemplate", 0, false);
}

void ChangeScaleActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_SCAL);
}

bool ChangeScaleActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *ChangeScaleActionTemplate::create(Iff &iff)
{
    return new ChangeScaleActionTemplate(iff);
}

ChangeScaleActionTemplate::ChangeScaleActionTemplate(Iff &iff) : m_actorIndex(-1), m_blendMode(BM_targetToObject), m_targetScaleVariable(TAG_NONE), m_timeDurationVariable(TAG_NONE)
{
    iff.enterForm(TAG_SCAL);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

ChangeScaleActionTemplate::~ChangeScaleActionTemplate() {}

PlaybackAction *ChangeScaleActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_changeScale, *this, "ChangeScaleAction", 0x6fb7f0);   // original: new ChangeScaleAction; here the factory creates the runtime class
}

void ChangeScaleActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_blendMode = static_cast<BlendMode>(iff.read_int8());
    m_targetScaleVariable = iff.read_uint32();
    m_timeDurationVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
