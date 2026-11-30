// StopTrailsActionTemplate.cpp -- see StopTrailsActionTemplate.h.
#include "StopTrailsActionTemplate.h"

#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    const Tag TAG_TSTP = TAG_STR("TSTP");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void StopTrailsActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_TSTP, create);
    s_installed = true;
    ExitChain::add(remove, "StopTrailsActionTemplate", 0, false);
}

void StopTrailsActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_TSTP);
}

bool StopTrailsActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *StopTrailsActionTemplate::create(Iff &iff)
{
    return new StopTrailsActionTemplate(iff);
}

StopTrailsActionTemplate::StopTrailsActionTemplate(Iff &iff) : m_startTrailsThreadIndex(-1), m_startTrailsActionIndex(-1)
{
    iff.enterForm(TAG_TSTP);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

StopTrailsActionTemplate::~StopTrailsActionTemplate() {}

PlaybackAction *StopTrailsActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool StopTrailsActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // the StartTrails action at (startTrailsThreadIndex, startTrailsActionIndex) is told to stop its trails; always "finished"
    PlaybackAction *startTrailsAction = script.getAction(m_startTrailsThreadIndex, m_startTrailsActionIndex);
    if (startTrailsAction)
        GamePlaybackServices::stopTrails(*startTrailsAction);
    return false;
}

void StopTrailsActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_startTrailsThreadIndex = iff.read_int16();
    m_startTrailsActionIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
