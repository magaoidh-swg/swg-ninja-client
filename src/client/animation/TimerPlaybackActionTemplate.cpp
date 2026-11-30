// TimerPlaybackActionTemplate.cpp -- see TimerPlaybackActionTemplate.h.
#include "TimerPlaybackActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "TimerPlaybackAction.h"

namespace
{
    const Tag TAG_TIME = TAG_STR("TIME");
    const Tag TAG_TIMR = TAG_STR("TIMR");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void TimerPlaybackActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_TIMR, create);
    s_installed = true;
    ExitChain::add(remove, "TimerPlaybackActionTemplate", 0, false);
}

void TimerPlaybackActionTemplate::remove()
{
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_TIMR);
    s_installed = false;
}

PlaybackActionTemplate *TimerPlaybackActionTemplate::create(Iff &iff)
{
    return new TimerPlaybackActionTemplate(iff);
}

TimerPlaybackActionTemplate::TimerPlaybackActionTemplate(Iff &iff) : m_timeDurationVariable(TAG_TIME)
{
    iff.enterForm(TAG_TIMR);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        Fatal("unsupported TimerPlaybackActionTemplate version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

TimerPlaybackActionTemplate::~TimerPlaybackActionTemplate() {}

PlaybackAction *TimerPlaybackActionTemplate::createPlaybackAction() const
{
    return new TimerPlaybackAction(*this);
}

void TimerPlaybackActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_timeDurationVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
