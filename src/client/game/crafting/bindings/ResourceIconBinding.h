// ResourceIconBinding.h -- the engine binding of ResourceIconManager: the IconAssetProvider that forwards to TreeFile, AppearanceTemplateList, AsynchronousLoader,
// Appearance / SpriteAppearance / StaticShader / Texture and Object + Watcher.
//
#ifndef SWG_CLIENT_GAME_CRAFTING_BINDINGS_RESOURCEICONBINDING_H
#define SWG_CLIENT_GAME_CRAFTING_BINDINGS_RESOURCEICONBINDING_H

#include "ResourceIconManager.h"

namespace ResourceIconBinding
{
    // the production provider (a function static; installed by install())
    IconAssetProvider &provider();

    // called by Game::install: gives ResourceIconManager its provider, runs its install and registers the removal with the exit chain
    // (idempotent)
    void install();
    void remove();
    bool isInstalled();
}

#endif
