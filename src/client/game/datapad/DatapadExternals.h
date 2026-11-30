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
        //   questPlayedTime  the truncated PlayerObject::m_timer plus the value of PlayerObject::m_playedTime (the seconds the quest timers
        //                          count against).  Default: PlayerObject::getPlayedSeconds (playedTimeOf below is the same truncated sum)
        //   questIsActive  active quest bit array test of the quest's table row
        //   questIsCompleted  completed quest bit array test
        //   questHasActiveTask  quest map entry for the quest crc: flags == 0 and the task's bit in the active mask
        bool (*questPlayerAvailable)();
        int (*questPlayedTime)();
        bool (*questIsActive)(uint32_t row);
        bool (*questIsCompleted)(uint32_t row);
        bool (*questHasActiveTask)(uint32_t questCrc, int taskId);
        // The PlayerObject quest queries the quest journal lists need (Game::getPlayerObject and its quest map).  Defaults read the real PlayerObject.
        //   questIsInProgress  the quest map has an entry for the quest crc whose flags byte is 0 (neither completed nor failed)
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
        // ProsePackageManagerClient::appendTranslation(ProsePackage{stringId = message, target.stringId = target}, result).  Default: that (it needs the
        // prose manager's Host).
        bool (*translateProse)(const StringId &message, const StringId &target, Unicode::String &result);
        // ConfigClientGame::getShowClientRegionChanges.  Default: false.
        bool (*getShowClientRegionChanges)();
        // Graphics::drawCylinder + TerrainObject::getHeight, the debug drawing of ClientRegionManager::drawRegions.  Default: UNIMPLEMENTED.
        void (*drawRegionCylinder)(const Vector &center, float radius);
        // ClientWaypointObject::getPoiWaypoints (the vector of ConstWatchers the planet map calls its "poi" waypoints; the active list
        // is the other vector).  Default: UNIMPLEMENTED, no waypoints.
        void (*getPoiWaypoints)(std::vector<const ClientWaypointObject *> &out);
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
    // PlayerObject, quest played time: the float timer truncated toward zero (low 32 bits of the 64 bit result) plus the played time
    int playedTimeOf(int playedTime, float timer);
    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
