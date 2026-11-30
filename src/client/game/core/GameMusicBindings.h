// GameMusicBindings.h -- the production world of GameMusicManager.
//
// GameMusicManager::update reads the terrain object, its GroundEnvironment blocks, the reference object's cell, the reference creature's posture / combat
// state and, in space, the player's ship; swg_client_music reaches them through the GameMusicWorld seam (MusicExternals.h).  This module is the game side of that seam:
//   hasTerrainObject  TerrainObject::getInstance != null (the copy calls; has the same body)
//   getCurrentEnvironmentBlock / getCurrentInteriorEnvironmentBlock
//                             on the ClientProceduralTerrainAppearance (+0x1d0 = the GroundEnvironment)
//   interior block names  InteriorEnvironmentBlock
//   isDay  TerrainObject::isDay
//   cell  Object::isInWorldCell / getParentCell (the AudioCell of ObjectAudioAdapter)
//   creature state  CreatureObject visual posture +0x3d4 and hasState(combat)
//   space  Game::isSpace, Game::getPlayerContainingShip, the ship condition byte +0x38f bit 0 (space combat music)
//                             ShipObject::getShipsTargetingPlayer, TangibleObject::isEnemyFlagSet
// SetupClientGame::install calls install.  The music side itself is installed by the scene: GroundScene::init calls GameMusicManager::install and the
// destructor GameMusicManager::remove.
#ifndef SWG_CLIENT_GAME_CORE_GAMEMUSICBINDINGS_H
#define SWG_CLIENT_GAME_CORE_GAMEMUSICBINDINGS_H

class GameMusicWorld;
class ConfigFile;

namespace GameMusicBindings
{
    void install(const ConfigFile *config);      // MusicExternals::setWorld(world()) and the [ClientGame] preloadPlayerMusicManager flag; idempotent
    void remove();                               // restores the "no terrain" world
    const GameMusicWorld &world();               // the game world (tests ask it directly)
}

#endif
