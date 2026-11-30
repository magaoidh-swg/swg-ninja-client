// DatapadExternals.h -- the seams between the datapad managers (this library) and the neighbouring libraries that are NOT part of it.
//
#ifndef SWG_CLIENT_GAME_DATAPAD_DATAPADEXTERNALS_H
#define SWG_CLIENT_GAME_DATAPAD_DATAPADEXTERNALS_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class ClientWaypointObject;
class CreatureObject;
class GameNetworkMessage;
class PlayerObject;
class Quest;
class StringId;
class Vector;

namespace DatapadExternals
{
    struct Hooks
    {
        // Game::getSceneId (a std::string).  Default: the empty scene id.
        const std::string &(*getSceneId)();
        // Game::getPlayerCreature / Game::getPlayerObject.  Default: NULL.
        CreatureObject *(*getPlayerCreature)();
        PlayerObject *(*getPlayerObject)();
        // Game::getPlayerCreature->getDatapad: the datapad object of the player (ClientObject, "datapad" slot).  Default: exactly that expression.
        ClientObject *(*getPlayerDatapad)();
        // The quest queries of the player object (Game::getPlayerObject and its members).  Defaults read the real PlayerObject of getPlayerObject.
        //   questPlayerAvailable   Game::getPlayerObject() != NULL
        //   questPlayedTime = ftol(float at +0x56c) + int at +0x560 (the seconds the quest timers count against): +0x560 is the value of
        //                          PlayerObject::m_playedTime (+0x554), +0x56c its m_timer.  Default: PlayerObject::getPlayedSeconds (playedTimeOf below is the same sum)
        //   questIsActive  active quest bit array (+0x638) test of the quest's table row
        //   questIsCompleted  completed quest bit array (+0x604) test
        //   questHasActiveTask  quest map entry (+0x66c) for the quest crc: flags == 0 and the task's bit in the active mask
        bool (*questPlayerAvailable)();
        int (*questPlayedTime)();
        bool (*questIsActive)(uint32_t row);
        bool (*questIsCompleted)(uint32_t row);
        bool (*questHasActiveTask)(uint32_t questCrc, int taskId);
        // the PlayerObject quest queries the quest journal lists need (Game::getPlayerObject and its quest map at +0x678).  Defaults read the real PlayerObject.
        //   questIsInProgress  the quest map has an entry for the quest crc whose flags byte (entry +8) is 0 (neither completed nor failed)
        //   questTaskIsComplete  the entry exists and (flags != 0 or the task's bit in the completed mask is set)
        //   getPlayerQuests      all quests of the map, or only the entries with flags == 0: QuestManager::getQuest(crc) of every key, a quest
        //                        the QuestManager does not know is skipped; in map (crc) order
        bool (*questIsInProgress)(uint32_t questCrc);
        bool (*questTaskIsComplete)(uint32_t questCrc, int taskId);
        void (*getPlayerQuests)(bool inProgressOnly, std::vector<const Quest *> &out);
        // ObjectAttributeManager::populateMergedAttributes asks CuiCombatManager::getConText(creature, message) for the "consider" line and
        // formatDebugInfo GameObjectTypes::getCanonicalName(type).  Defaults: UNIMPLEMENTED, nothing is added / "unknown".
        bool (*getConMessage)(const CreatureObject &creature, Unicode::String &out);
        std::string (*getGameObjectTypeCanonicalName)(int gameObjectType);
        // Game::getFrameNumber (the loop count the attribute cache stamps its entries with).  Default: 0.
        int (*getFrameNumber)();
        // GameNetwork::send(message, reliable).  Default: UNIMPLEMENTED, nothing is sent.
        void (*sendGameMessage)(const GameNetworkMessage &message, bool reliable);
        // CuiSystemMessageManager::sendFakeSystemMessage(Unicode::String const &).  Default: UNIMPLEMENTED.
        void (*sendFakeSystemMessage)(const Unicode::String &message);
        // ProsePackageManagerClient::appendTranslation(ProsePackage{stringId = message, target.stringId = target}, result).  Default: that call (it needs the
        // prose manager's Host).
        bool (*translateProse)(const StringId &message, const StringId &target, Unicode::String &result);
        // ConfigClientGame::getShowClientRegionChanges.  Default: false.
        bool (*getShowClientRegionChanges)();
        // Graphics::drawCylinder + TerrainObject::getHeight, the debug drawing of ClientRegionManager::drawRegions.  Default: UNIMPLEMENTED.
        void (*drawRegionCylinder)(const Vector &center, float radius);
        // ClientWaypointObject::getActiveWaypoints (the vector of ConstWatchers the planet map calls its "poi" waypoints).  Default
        // UNIMPLEMENTED, no waypoints.
        void (*getActiveWaypoints)(std::vector<const ClientWaypointObject *> &out);
        // GameScheduler::addCallback(PlanetMapManagerClientNamespace::singlePlayerCallToPopulate, 0) of requestEntries in single player mode.
        // Default: UNIMPLEMENTED.
        void (*scheduleSinglePlayerMapPopulation)();
        // CuiCraftManager::isCrafting() / isCrafting(id) (the attribute manager forces refresh requests while the player crafts).  Default: false.
        bool (*isCrafting)();
        // Audio::playSound / stop for the quest timer alarm.  Default: UNIMPLEMENTED (the alarm flag is still kept).
        void (*startQuestAlarmSound)();
        void (*stopQuestAlarmSound)();
    };

    Hooks &hooks();
    void resetHooks();
    // PlayerObject, quest played time: the float timer at +0x56c, truncated to an integer (the low 32 bits), plus the int at +0x560
    int playedTimeOf(int playedTime, float timer);
    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
