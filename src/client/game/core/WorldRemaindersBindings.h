// WorldRemaindersBindings.h -- binds the world classes that were reconstructed but never connected to the game, and the terrain modification layers of the objects
//   * banners and flags of the client data files: ClientDataFileExternals' createBannerController / createFlagController (BannerController, FlagController
//     WindControllers.cpp), the wind they read (ClientWind::getVelocity = WeatherManager::getScaledWindVelocity_w) and the non-collidable flora clearing notification
//   * the terrain modification layer of an object (ClientObject::setLayer): the .lay loader TerrainModificationHelper::importLayer behind
//     CreatureBuildingExternals::findTerrainLayer (BuildingObject, IntangibleObject::makeFlattenedTheater), the notification the layer's owner gets
//     (ClientObjectTerrainModificationNotification::getInstance) and the terrain side of that notification: ProceduralTerrainAppearance::addLayer / removeLayer
//     generateHeight_expensive / prepareGenerator / invalidateRegion, the layer's extent and the helper
// The original calls all of these directly; the libraries involved do not link each other, so the application layer (SetupClientGame) binds them.
#ifndef SWG_CLIENT_GAME_CORE_WORLDREMAINDERSBINDINGS_H
#define SWG_CLIENT_GAME_CORE_WORLDREMAINDERSBINDINGS_H

class TreeFile;

namespace WorldRemaindersBindings
{
    // SetupClientGame::installFileAccess: the files the .lay layers are read from (the original opens them through the global TreeFile)
    void setFiles(const TreeFile *files);
    // SetupClientGame::bindWiringSeams: all the bindings above (idempotent)
    void install();
    // true when every hook install() binds still points at the production function (the wiring tests ask)
    bool isInstalled();
}

#endif
