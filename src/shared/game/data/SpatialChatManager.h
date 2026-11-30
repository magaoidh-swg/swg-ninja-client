// SpatialChatManager.h -- spatial chat types (say, shout, whisper ...) loaded from chat/spatial_chat_types.iff.
//
#ifndef SWG_SHARED_GAME_DATA_SPATIALCHATMANAGER_H
#define SWG_SHARED_GAME_DATA_SPATIALCHATMANAGER_H

#include <cstdint>
#include <string>
#include <vector>

class SpatialChatManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static uint32_t getChatTypeByName(const std::string &name);                     // name must be lower case
    static bool getChatNameByType(uint32_t type, std::string &name);
    static bool isPrivate(uint32_t type);
    static uint16_t getVolume(uint32_t type);
    static const std::vector<std::string> &getSkillsProviding(uint32_t type);
    static uint32_t getDefaultChatType();
    static void load(const std::string &filename);
    static uint16_t getDefaultVolume();
};

#endif
