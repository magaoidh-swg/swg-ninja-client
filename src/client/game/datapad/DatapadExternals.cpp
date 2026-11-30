// DatapadExternals.cpp -- default implementations of the datapad seams (see DatapadExternals.h).  Every default that stands for behaviour logs
// "UNIMPLEMENTED: ..." once and takes the most conservative path.
#include "DatapadExternals.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "ObjectExternals.h"
#include "PlayerArchive.h"
#include "PlayerObject.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "Quest.h"
#include "QuestManager.h"

#include <map>
#include "StringId.h"
#include "Vector.h"

namespace
{
    const std::string s_noScene;

    const std::string &defaultGetSceneId() { return s_noScene; }          // the scene id is the empty string until a scene starts
    CreatureObject *defaultGetPlayerCreature() { return 0; }
    PlayerObject *defaultGetPlayerObject() { return 0; }
    ClientObject *defaultGetPlayerDatapad()
    {
        CreatureObject *const player = DatapadExternals::hooks().getPlayerCreature();
        return player ? player->getDatapad() : 0;
    }
    bool defaultQuestPlayerAvailable() { return DatapadExternals::hooks().getPlayerObject() != 0; }
    // the quest queries below are members of the PlayerObject; the defaults forward to them
    int defaultQuestPlayedTime()
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player ? player->getPlayedSeconds() : 0;
    }
    bool defaultQuestIsActive(uint32_t row)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player && player->isQuestActive(row);
    }
    bool defaultQuestIsCompleted(uint32_t row)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player && player->isQuestComplete(row);
    }
    bool defaultQuestHasActiveTask(uint32_t questCrc, int taskId)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player && player->questHasActiveQuestTask(questCrc, taskId);
    }
    bool defaultQuestIsInProgress(uint32_t questCrc)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player && player->questHasActiveQuest(questCrc);
    }
    bool defaultQuestTaskIsComplete(uint32_t questCrc, int taskId)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        return player && player->questHasCompletedQuestTask(questCrc, taskId);
    }
    void defaultGetPlayerQuests(bool inProgressOnly, std::vector<const Quest *> &out)
    {
        const PlayerObject *const player = DatapadExternals::hooks().getPlayerObject();
        if (!player)
            return;
        if (inProgressOnly)
            player->questGetActiveQuests(out);
        else
            player->questGetAllQuests(out);
    }
    bool defaultGetConMessage(const CreatureObject &, Unicode::String &)
    {
        DatapadExternals::unimplemented("CuiCombatManager::getConText: the examine list gets no consider line");
        return false;
    }
    std::string defaultGetGameObjectTypeCanonicalName(int)
    {
        DatapadExternals::unimplemented("GameObjectTypes::getCanonicalName: the debug info shows no game object type");
        return std::string();
    }
    int defaultGetFrameNumber() { return 0; }
    void defaultSendGameMessage(const GameNetworkMessage &, bool)
    {
        DatapadExternals::unimplemented("GameNetwork::send: the message is not sent");
    }
    void defaultSendFakeSystemMessage(const Unicode::String &)
    {
        DatapadExternals::unimplemented("CuiSystemMessageManager::sendFakeSystemMessage: no system message is shown");
    }
    // ClientRegionManager::checkCurrentRegion builds ProsePackage(false) with stringId = the message and target.stringId = the region name
    // then ProsePackageManagerClient::appendTranslation appends the text to the (empty) result.  The Host of the prose manager (the localizer's variable
    // substitution, bound by CuiCombatBindings::installTextHosts) is the one that is installed for every system message.
    bool defaultTranslateProse(const StringId &message, const StringId &target, Unicode::String &result)
    {
        ProsePackage pp(false);
        pp.stringId = message;
        pp.target.stringId = target;
        return ProsePackageManagerClient::appendTranslation(pp, result);
    }
    // ConfigClientGame's showClientRegionChanges is TRUE unless the config says otherwise; the client binds the real getter (CuiRuntime), a test that binds none
    // gets no "region_entered" message
    bool defaultGetShowClientRegionChanges() { return false; }
    void defaultDrawRegionCylinder(const Vector &, float)
    {
        DatapadExternals::unimplemented("Graphics::drawCylinder: client regions are not drawn");
    }
    void defaultGetActiveWaypoints(std::vector<const ClientWaypointObject *> &)
    {
        DatapadExternals::unimplemented("ClientWaypointObject::getActiveWaypoints: the planet map sees no poi waypoints");
    }
    void defaultScheduleSinglePlayerMapPopulation()
    {
        DatapadExternals::unimplemented("GameScheduler::addCallback(singlePlayerCallToPopulate): the single player planet map is not populated");
    }
    bool defaultIsCrafting() { return false; }
    void defaultStartAlarm() { DatapadExternals::unimplemented("Audio::playSound sound/amb_alarm_air_raid_lp.snd: the quest timer alarm is silent"); }
    void defaultStopAlarm() { DatapadExternals::unimplemented("Audio::stopSound quest timer alarm"); }

    DatapadExternals::Hooks makeDefaults()
    {
        DatapadExternals::Hooks h;
        h.getSceneId = &defaultGetSceneId;
        h.getPlayerCreature = &defaultGetPlayerCreature;
        h.getPlayerObject = &defaultGetPlayerObject;
        h.getPlayerDatapad = &defaultGetPlayerDatapad;
        h.questPlayerAvailable = &defaultQuestPlayerAvailable;
        h.questPlayedTime = &defaultQuestPlayedTime;
        h.questIsActive = &defaultQuestIsActive;
        h.questIsCompleted = &defaultQuestIsCompleted;
        h.questHasActiveTask = &defaultQuestHasActiveTask;
        h.questIsInProgress = &defaultQuestIsInProgress;
        h.questTaskIsComplete = &defaultQuestTaskIsComplete;
        h.getPlayerQuests = &defaultGetPlayerQuests;
        h.getConMessage = &defaultGetConMessage;
        h.getGameObjectTypeCanonicalName = &defaultGetGameObjectTypeCanonicalName;
        h.getFrameNumber = &defaultGetFrameNumber;
        h.sendGameMessage = &defaultSendGameMessage;
        h.sendFakeSystemMessage = &defaultSendFakeSystemMessage;
        h.translateProse = &defaultTranslateProse;
        h.getShowClientRegionChanges = &defaultGetShowClientRegionChanges;
        h.drawRegionCylinder = &defaultDrawRegionCylinder;
        h.getActiveWaypoints = &defaultGetActiveWaypoints;
        h.scheduleSinglePlayerMapPopulation = &defaultScheduleSinglePlayerMapPopulation;
        h.isCrafting = &defaultIsCrafting;
        h.startQuestAlarmSound = &defaultStartAlarm;
        h.stopQuestAlarmSound = &defaultStopAlarm;
        return h;
    }

    DatapadExternals::Hooks &storage()
    {
        static DatapadExternals::Hooks s_hooks = makeDefaults();
        return s_hooks;
    }
}

DatapadExternals::Hooks &DatapadExternals::hooks() { return storage(); }

void DatapadExternals::resetHooks() { storage() = makeDefaults(); }

int DatapadExternals::playedTimeOf(int playedTime, float timer) { return PlayerObject::playedSecondsOf(playedTime, timer); }   // the one implementation lives with the PlayerObject

void DatapadExternals::unimplemented(const char *what) { ObjectExternals::unimplemented(what); }

bool DatapadExternals::wasUnimplementedLogged(const char *what) { return ObjectExternals::wasUnimplementedLogged(what); }
