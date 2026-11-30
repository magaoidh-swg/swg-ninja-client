// SetupClientAnimation.cpp -- see SetupClientAnimation.h.
#include "SetupClientAnimation.h"

#include "ConfigClientAnimation.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "StopActionTemplate.h"
#include "TimerPlaybackActionTemplate.h"
#include "WatcherActionTemplate.h"

void SetupClientAnimation::install(const ConfigFile *config, const TreeFile *fileSystem)
{
    ConfigClientAnimation::install(config);
    PlaybackScript::install();
    PlaybackScriptTemplate::install();
    PlaybackScriptTemplateList::setFileSystem(fileSystem);
    PlaybackScriptTemplateList::install();
    StopActionTemplate::install();
    TimerPlaybackActionTemplate::install();
    WatcherActionTemplate::install();
    PlaybackScriptManager::install();
}
