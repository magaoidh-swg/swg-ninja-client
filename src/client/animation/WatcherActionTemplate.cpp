// WatcherActionTemplate.cpp -- see WatcherActionTemplate.h.
#include "WatcherActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "WatcherAction.h"

namespace
{
    const Tag TAG_WATR = TAG_STR("WATR");
    const Tag TAG_0000 = TAG_STR("0000");
}

// PlaybackScriptTemplate::registerActionTemplate(0x57415452, create); ExitChain::add("WatcherActionTemplate")
void WatcherActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_WATR, create);
    ExitChain::add(remove, "WatcherActionTemplate", 0, false);
}

void WatcherActionTemplate::remove()
{
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_WATR);
}

PlaybackActionTemplate *WatcherActionTemplate::create(Iff &iff)
{
    return new WatcherActionTemplate(iff);
}

WatcherActionTemplate::WatcherActionTemplate(Iff &iff)
{
    iff.enterForm(TAG_WATR);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        iff.enterForm(TAG_0000);
        iff.exitForm();
    }
    iff.exitForm();
}

WatcherActionTemplate::~WatcherActionTemplate() {}

PlaybackAction *WatcherActionTemplate::createPlaybackAction() const
{
    return new WatcherAction(*this);
}
