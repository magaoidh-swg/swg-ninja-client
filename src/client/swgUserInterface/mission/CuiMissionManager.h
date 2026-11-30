// CuiMissionManager.h -- the client side of the mission terminal: the five request / response pairs with the server (mission list, mission details, accept, remove,
// abort), the wait and confirm message boxes around them, and the ten per type lists of mission objects the terminal browser shows.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUIMISSIONMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUIMISSIONMANAGER_H

#include "ClientMissionObject.h"
#include "Location.h"
#include "MissionMessages.h"
#include "NetworkId.h"
#include "Watcher.h"

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace MessageDispatch { class Receiver; class Emitter; class MessageBase; }

class CuiMissionManager
{
public:
    struct Messages
    {
        struct ReceiveList { typedef PopulateMissionBrowserMessage Payload; };               // Transceiver<const PopulateMissionBrowserMessage &, ReceiveList>
        struct ReceiveDetails { typedef MessageQueueMissionDetailsResponse Payload; };
        struct ResponseAccept { typedef MessageQueueMissionGenericResponse Payload; };
        struct ResponseRemove { typedef MessageQueueMissionGenericResponse Payload; };
        struct ResponseAbort { typedef MessageQueueNetworkId Payload; };
    };

    // the ten mission lists, in the order of the browser's table model types and of the original's list triples
    enum MissionList
    {
        L_destroy,      // add, remove, get
        L_deliver,
        L_bounty,
        L_dancer,
        L_musician,
        L_crafting,
        L_survey,
        L_hunting,
        L_assassin,
        L_recon,
        L_count
    };
    typedef std::vector<ConstWatcher<ClientMissionObject> > MissionVector;

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver *getListener();                                // the Listener, for the message boxes and tests

    // the Listener's receiveMessage, split: the CuiMessageBox COMPLETED / CLOSED notifications ...
    static void onBoxCompleted(void *box, int buttonType);
    static void onBoxClosed(void *box);

    static void receiveList(const Messages::ReceiveList::Payload &payload);
    static void receiveDetails(const Messages::ReceiveDetails::Payload &payload);
    static void receiveResponseAccept(const Messages::ResponseAccept::Payload &payload);
    static void receiveResponseRemove(const Messages::ResponseRemove::Payload &payload);
    static void receiveResponseAbort(const Messages::ResponseAbort::Payload &payload);

    // The cases 0xf8 / 0xfa / 0xfc / 0x142 of PlayerCreatureController::handleMessage:
    // hands the payload of a received controller message to the matching receive function.  False for any other
    // message id (the caller handles it); a payload of the wrong class (the original does not test the details cast) is dropped.
    static bool handleControllerMessage(int message, const MessageQueue::Data *data);

    static void requestList(bool mine);
    static void requestDetails(const NetworkId &mission);
    static void acceptMission(const NetworkId &mission, bool confirmed);
    static void removeMission(const NetworkId &mission, bool confirmed);

    // the per type lists (the original has one named triple per type; see MissionList)
    static void addCurrentMission(MissionList list, const ClientMissionObject *mission);
    static void removeCurrentMission(MissionList list, const ClientMissionObject *mission);
    static const MissionVector &getCurrentMissions(MissionList list);
    static void addCurrentDestroyMission(const ClientMissionObject *m) { addCurrentMission(L_destroy, m); }
    static void removeDestroyMission(const ClientMissionObject *m) { removeCurrentMission(L_destroy, m); }
    static const MissionVector &getCurrentDestroyMissions() { return getCurrentMissions(L_destroy); }
    static void addCurrentDeliverMission(const ClientMissionObject *m) { addCurrentMission(L_deliver, m); }
    static void removeDeliverMission(const ClientMissionObject *m) { removeCurrentMission(L_deliver, m); }
    static const MissionVector &getCurrentDeliverMissions() { return getCurrentMissions(L_deliver); }
    static void addCurrentBountyMission(const ClientMissionObject *m) { addCurrentMission(L_bounty, m); }
    static void removeBountyMission(const ClientMissionObject *m) { removeCurrentMission(L_bounty, m); }
    static const MissionVector &getCurrentBountyMissions() { return getCurrentMissions(L_bounty); }
    static void addCurrentDancerMission(const ClientMissionObject *m) { addCurrentMission(L_dancer, m); }
    static void removeDancerMission(const ClientMissionObject *m) { removeCurrentMission(L_dancer, m); }
    static const MissionVector &getCurrentDancerMissions() { return getCurrentMissions(L_dancer); }
    static void addCurrentMusicianMission(const ClientMissionObject *m) { addCurrentMission(L_musician, m); }
    static void removeMusicianMission(const ClientMissionObject *m) { removeCurrentMission(L_musician, m); }
    static const MissionVector &getCurrentMusicianMissions() { return getCurrentMissions(L_musician); }
    static void addCurrentCraftingMission(const ClientMissionObject *m) { addCurrentMission(L_crafting, m); }
    static void removeCraftingMission(const ClientMissionObject *m) { removeCurrentMission(L_crafting, m); }
    static const MissionVector &getCurrentCraftingMissions() { return getCurrentMissions(L_crafting); }
    static void addCurrentSurveyMission(const ClientMissionObject *m) { addCurrentMission(L_survey, m); }
    static void removeSurveyMission(const ClientMissionObject *m) { removeCurrentMission(L_survey, m); }
    static const MissionVector &getCurrentSurveyMissions() { return getCurrentMissions(L_survey); }
    static void addCurrentHuntingMission(const ClientMissionObject *m) { addCurrentMission(L_hunting, m); }
    static void removeHuntingMission(const ClientMissionObject *m) { removeCurrentMission(L_hunting, m); }
    static const MissionVector &getCurrentHuntingMissions() { return getCurrentMissions(L_hunting); }
    static void addCurrentAssassinMission(const ClientMissionObject *m) { addCurrentMission(L_assassin, m); }
    static void removeAssassinMission(const ClientMissionObject *m) { removeCurrentMission(L_assassin, m); }
    static const MissionVector &getCurrentAssassinMissions() { return getCurrentMissions(L_assassin); }
    static void addCurrentReconMission(const ClientMissionObject *m) { addCurrentMission(L_recon, m); }
    static void removeReconMission(const ClientMissionObject *m) { removeCurrentMission(L_recon, m); }
    static const MissionVector &getCurrentReconMissions() { return getCurrentMissions(L_recon); }

    static void setTerminalId(const NetworkId &terminal);
    static const NetworkId &getTerminalId();
    static void setDetails(const ClientMissionObject *mission);
    static bool getDetailsType();                                                   // the details are a mission object (always, after setDetails)
    static const ClientMissionObject *getMission();
    static void update(float deltaTimeSeconds);

    // formatting (the 2005 binary keeps these next to SwgCuiMissionDetails; CuiMissionFormat.cpp) -
    // The location text the screens show: "unknown planet" for an empty scene, "<region>, <planet>" on another planet, "<n>m to the <compass point>" on the player's planet
    // (nothing is written when the player is missing: the original dereferences Game::getPlayer() unchecked there).
    static void formatLocationString(Unicode::String &locationStr, const Location &location);
    static void formatTime(Unicode::String &str, const struct tm &localTime);                    // "Mon D, H AM" appended
    static void formatTimeSpan(Unicode::String &str, int hours);                                 // "D days, H hours" appended
    static void formatMoney(Unicode::String &str, int amount);                                   // "<amount> <currency token>" (replaces str)
    static void formatProfessionRank(Unicode::String &str, int rank, const std::string &professionName);
    static void formatSuccessRate(Unicode::String &str, int rate);                               // "<rate>% <success_rate>" (replaces str)
    static void formatDifficulty(Unicode::String &str, int difficulty);

    // ---- test support -----------------------------------------------------------------------------------------------------------------------------------
    enum WaitingType { W_requestList, W_requestDetails, W_acceptMission, W_removeMission, W_none };
    static uint8_t getSequenceRequestList();
    static uint8_t getSequenceRequestDetails();
    static uint8_t getSequenceWaitingAccept();
    static uint8_t getSequenceWaitingRemove();
    static void *getBox(int index);                                                 // 0 list, 1 details, 2 accept, 3 remove, 4 confirm accept, 5 confirm remove
    static WaitingType getWaitingType();
    static float getTimeOut();
    static const NetworkId &getAcceptMissionId();
    static const NetworkId &getRemoveMissionId();
    static void resetForTest();
};

#endif
