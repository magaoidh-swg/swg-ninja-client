// GameObjectTypeNames.h -- the game object type name tables of sharedGame's GameObjectTypes as the 0.0.119.798 client builds them (the first-use initialiser).
#ifndef SWG_CLIENT_CUIGAME_HOSTS_GAMEOBJECTTYPENAMES_H
#define SWG_CLIENT_CUIGAME_HOSTS_GAMEOBJECTTYPENAMES_H

#include "Unicode.h"

#include <string>
#include <vector>

namespace GameObjectTypeNames
{
    const std::string &getName(int type);
    const Unicode::String &getLocalizedName(int type);
    std::vector<int> getKeys();
    void resetLocalizedCache();                                 // test support
}

#endif
