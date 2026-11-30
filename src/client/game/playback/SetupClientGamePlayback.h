// SetupClientGamePlayback.h -- installs the clientGame playback pieces in the order SetupClientGame::install does.
#ifndef SWG_CLIENT_GAME_PLAYBACK_SETUPCLIENTGAMEPLAYBACK_H
#define SWG_CLIENT_GAME_PLAYBACK_SETUPCLIENTGAMEPLAYBACK_H

class SetupClientGamePlayback
{
public:
    // installs the 20 action templates; GamePlaybackScript::install is only called when `installGamePlaybackScript` is true (it fetches two .pst files
    // from the PlaybackScriptTemplateList's file system)
    static void install(bool installGamePlaybackScript);
};

#endif
