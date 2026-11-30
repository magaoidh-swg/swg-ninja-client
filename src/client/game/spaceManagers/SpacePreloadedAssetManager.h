// SpacePreloadedAssetManager.h -- the list of appearance / client effect / portal property / sound templates (misc/space_preload.iff) that is fetched
// ahead of time while the space scene loads, in slices of at most one second per call.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACEPRELOADEDASSETMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACEPRELOADEDASSETMANAGER_H

class SpacePreloadedAssetManager
{
public:
    static void install();
    static void load(const char *fileName);
    static void preloadSomeAssets();
    static int getLoadingPercent();
    static bool donePreloading();

    // test support
    static int getAssetCount();
    static int getNumberOfAssetsLoaded();
    static bool isLoaded();
    static int getFetchedAssetCount();             // assets that currently hold a template
    static void remove();
};

#endif
