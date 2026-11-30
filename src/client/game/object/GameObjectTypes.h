// GameObjectTypes.h -- the part of sharedGame's GameObjectTypes that the clientGame object classes need.
//
#ifndef SWG_CLIENT_GAME_OBJECT_GAMEOBJECTTYPES_H
#define SWG_CLIENT_GAME_OBJECT_GAMEOBJECTTYPES_H

#include <algorithm>
#include <map>
#include <vector>

namespace GameObjectTypes
{
    inline bool isTypeOf(unsigned int type, unsigned int baseType)
    {
        if (type == baseType)
            return true;
        return (type & 0xffffff00u) == baseType;
    }

    // doesPowerupApply(powerup, target): a powerup of the armor range (0x100000) applies to an armor type (range 0x100) and a powerup of the weapon range
    // (0x80000) to a weapon type (range 0x20000); for the weapon powerups the static table (built on the first call) lists the weapon types the powerup applies to and a
    // powerup with no entry applies to every weapon.  Any other pair does not apply.
    inline bool doesPowerupApply(unsigned int powerup, unsigned int target)
    {
        static std::map<unsigned int, std::vector<unsigned int> > table;   // powerup type -> sorted target types
        static bool built = false;
        if (!built)
        {
            built = true;
            const unsigned int entries[][2] = { { 0x80001u, 0x20001u }, { 0x80001u, 0x20007u }, { 0x80001u, 0x20008u }, { 0x80001u, 0x20009u },
                                                { 0x80002u, 0x20002u }, { 0x80002u, 0x2000au }, { 0x80002u, 0x2000bu }, { 0x80002u, 0x2000cu },
                                                { 0x80003u, 0x20003u }, { 0x80004u, 0x20004u }, { 0x80006u, 0x20006u }, { 0x80005u, 0x20005u } };
            for (size_t i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i)
                table[entries[i][0]].push_back(entries[i][1]);
            for (std::map<unsigned int, std::vector<unsigned int> >::iterator it = table.begin(); it != table.end(); ++it)
                std::sort(it->second.begin(), it->second.end());
        }

        if (!(isTypeOf(powerup, 0x100000u) && isTypeOf(target, 0x100u)) && !(isTypeOf(powerup, 0x80000u) && isTypeOf(target, 0x20000u)))
            return false;
        const std::map<unsigned int, std::vector<unsigned int> >::const_iterator found = table.find(powerup);
        if (found == table.end())
            return true;
        return std::binary_search(found->second.begin(), found->second.end(), target);
    }
}

#endif
