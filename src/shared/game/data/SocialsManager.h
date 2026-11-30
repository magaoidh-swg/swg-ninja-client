// SocialsManager.h -- social (emote) type table, datatables/chat/social_types.iff.
//
#ifndef SWG_SHARED_GAME_DATA_SOCIALSMANAGER_H
#define SWG_SHARED_GAME_DATA_SOCIALSMANAGER_H

#include <cstdint>
#include <map>
#include <string>

class SocialsManager
{
public:
    typedef std::map<std::string, uint32_t> StringIntMap;

    static void install();
    static void remove();
    static bool isInstalled();
    static uint32_t getSocialTypeByName(const std::string &name);
    static bool getSocialNameByType(uint32_t type, std::string &name);
    static bool getSocialNameByCrc(uint32_t crc, std::string &name);
    static void getCanonicalSocials(StringIntMap &out);
    static void load(const std::string &filename);
};

#endif
