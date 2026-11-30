// GameColorBinding.h -- the colour category of a game object for its name and radar blip: CuiGameColorManager::findTypeForObject and findColorForObject,
// which walk the live object state (the player's look-at target and defenders, the pvp flags, the group, the object type, the faction).  The
// table of colours and the name blink bookkeeping are CuiGameColorManager's (src/client/cuiGame/text).
#ifndef SWG_CLIENT_CUIGAME_HOSTS_GAMECOLORBINDING_H
#define SWG_CLIENT_CUIGAME_HOSTS_GAMECOLORBINDING_H

#include "CuiGameColorManager.h"
#include "UITypes.h"

class Object;

namespace GameColorBinding
{
    // T_default without a player creature or for the player itself.  With `ignoreTarget` the look-at / combat target tests are skipped.
    CuiGameColorManager::Type findTypeForObject(const Object &object, bool ignoreTarget);
    // the colour of that type (the table is installed on first use)
    UIColor findColorForObject(const Object &object, bool ignoreTarget);
}

#endif
