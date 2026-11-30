// CombatFireHooks.h -- the update bodies the playback action templates of ranged attacks delegate to GamePlaybackServices: FireProjectileActionTemplate::update
// (creates and launches the projectile), FireSetupActionTemplate::update (turns the "fire<N>[_<M>]" animation messages of the attack animation into one script thread per
// shot) and CloneWeaponActionTemplate::update (a copy of the weapon attached to a hand).
//
#ifndef SWG_CLIENT_GAME_COMBAT_COMBATFIREHOOKS_H
#define SWG_CLIENT_GAME_COMBAT_COMBATFIREHOOKS_H

#include "Tag.h"
#include "Vector.h"

#include <string>
#include <vector>

class CellProperty;
class CloneWeaponActionTemplate;
class FireProjectileActionTemplate;
class FireSetupActionTemplate;
class Object;
class PlaybackScript;
class Projectile;

namespace CombatFireHooks
{
    // ConfigClientGame [ClientGame] allowShootingDeadTarget, default true
    void setAllowShootingDeadTarget(bool allow);
    bool getAllowShootingDeadTarget();

    // the script variable tags of the combat manager's fillers (script variables of the original: AWPN weapon object, PTRL projectile trail, DAMG / DAMT damage, DDFS defender
    // defense, DMAP damage map, PNAM projectile name, PVEL projectile velocity)
    Tag tagWeapon();
    Tag tagProjectileTrail();

    // the GamePlaybackServices hooks
    bool fireProjectileUpdate(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
    bool fireSetupUpdate(const FireSetupActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
    bool cloneWeaponUpdate(const CloneWeaponActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);

    // pieces exposed for the tests
    Object *getTargetObject(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script);
    bool getProjectileStartPosition(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script, const CellProperty *&startCell, Vector &startPosition_w);
    const char *getMuzzleHardpointName(int muzzleIndex);
    // the damage goes to one random shot (target mode 0) or to the last shot (target mode 1)
    void calculateDamagePerFire(int targetMode, int damage, std::vector<int> &damagePerFire);
    // the fire<N>[_<M>] animation messages of the leaf animation: shot count (the highest N), muzzle index of every shot (M - 1, 0 without an underscore)
    void parseFireMessages(const std::vector<std::string> &messageNames, int &shotCount, std::vector<int> &muzzleIndices, bool &hasUnderscore);
}

#endif
