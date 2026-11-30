// FireTurretBinding.h -- the body of FireTurretActionTemplate::update that the playback library reaches through GamePlaybackServices::fireTurret
// the attacker actor must be an InstallationObject with a TurretObject child; that turret fires (TurretObject::fire) at the defender actor and the
// object it returns goes to the template's WatcherAction.
//
#ifndef SWG_CLIENT_GAME_COMBATPLAYBACK_TURRET_FIRETURRETBINDING_H
#define SWG_CLIENT_GAME_COMBATPLAYBACK_TURRET_FIRETURRETBINDING_H

#include "GamePlaybackServices.h"

class Object;

namespace FireTurretBinding
{
    // the GamePlaybackServices::Hooks::fireTurret function
    GamePlaybackServices::TurretFireResult fireTurret(Object &attacker, Object *defender, bool isHit, Object *&firedObject, bool &needsDefender);
    // installs fireTurret into the GamePlaybackServices hook table (the other hooks are kept)
    void install();
    bool isInstalled();
}

#endif
