// PreloadedAssetHost.h -- the production PreloadedAssetManager::Host: the template lists, the TreeFile and the asynchronous loader that
// PreloadedAssetManager::install / remove call directly in the original (src/client/game/residual/PreloadedAssetManager.h has
// the call table).  Installed by Game::preloadAssets (the last step of Game::install).
#ifndef SWG_CLIENT_GAME_CORE_PRELOADEDASSETHOST_H
#define SWG_CLIENT_GAME_CORE_PRELOADEDASSETHOST_H

class ConfigFile;

namespace PreloadedAssetHost
{
    // binds PreloadedAssetManager::setHost to the production host that reads [PreloadedAssets] from `config` (kept by pointer)
    void install(const ConfigFile &config);
    // SoundTemplateList::fetch(name, 0, 0) without an existence test; a found template is kept in the sound template list until
    // PreloadedAssetManager::remove (GameMusicManager reaches it through MusicExternals)
    void addSoundTemplate(const char *fileName);
}

#endif
