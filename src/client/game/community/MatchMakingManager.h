// MatchMakingManager.h -- finds the players near the player whose match making profile matches the player's preference, announces a new match every 20 seconds
// and answers the "quick match" command (a search by category / type name).
//
//
// The PlayerObject queries are the six match making bit tests (anonymous 127, role play 2, helper 1, looking for group 0, away from keyboard 7, displaying faction rank 9); the preference id is a plain MatchMakingId.
// alter's random pick is the CRT rand -- replaceable (setRandomSource) so that tests are deterministic.
//
// Seams (the Host): Game::getPlayer / getConstPlayerObject, ClientWorld::getNumberOfObjects / getObject (the
// tangible list), NetworkIdManager::getObjectById, CreatureObject / PlayerObject (dynamic_cast + the personal match making id at PlayerObject+0x458)
// ClientObject::getLocalizedName, CuiStringVariablesManager::process, CuiUtils::GetSystemSeconds.  The data table
// is read through IffSource (sharedUtility), the options through CurrentUserOptionManager.
#ifndef SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGMANAGER_H
#define SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGMANAGER_H

#include "CuiStringVariablesData.h"
#include "MatchMakingId.h"
#include "MatchMakingResult.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>

class MatchMakingManager
{
public:
    typedef std::map<std::string, int> TypeNameToBitMap;       // lower case type name -> row of the data table (= the match making bit)
    typedef std::map<std::string, TypeNameToBitMap> Categories;   // lower case category name -> its types

    struct Messages
    {
        struct MatchFoundResult { typedef MatchMakingResult Result; };
        struct MatchFoundResultString { typedef Unicode::String MatchMakingResultString; };
        struct QuickMatchFoundResultString { typedef Unicode::String QuickMatchResultString; };
    };

    // a creature of the world that carries a PlayerObject: what the manager reads from it
    struct CreatureInfo
    {
        NetworkId id;                    // Object::getNetworkId
        Unicode::String localizedName;   // ClientObject::getLocalizedName
        MatchMakingId personalId;        // PlayerObject::getMatchMakingPersonalId
    };

    class Host
    {
    public:
        virtual ~Host() {}
        virtual void *getPlayer() = 0;                                          // Game::getPlayer, null when there is none
        // Game::getConstPlayerObject: the local PlayerObject's personal match making id; false when there is no player object
        virtual bool getConstPlayerMatchMakingId(MatchMakingId &id) = 0;
        virtual int getNumberOfTangibleObjects() = 0;                           // ClientWorld::getNumberOfObjects(WOL_Tangible)
        virtual void *getTangibleObject(int index) = 0;                         // ClientWorld::getObject(WOL_Tangible, index)
        // dynamic_cast<CreatureObject *>(object) with a non-null PlayerObject: fills info; false otherwise
        virtual bool getCreatureInfo(void *object, CreatureInfo &info) = 0;
        virtual bool objectExists(const NetworkId &id) = 0;                     // NetworkIdManager::getObjectById(id) != 0
        // dynamic_cast<ClientObject *>(NetworkIdManager::getObjectById(id)) and its localized name; false when there is no such client object
        virtual bool getClientObjectName(const NetworkId &id, Unicode::String &name) = 0;
        virtual Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) = 0;   // CuiStringVariablesManager::process
        virtual uint32_t getSystemSeconds() = 0;                                // CuiUtils::GetSystemSeconds
    };

    static void setHost(Host *host);
    static Host *getHost();
    typedef int (*RandomSource)();
    static void setRandomSource(RandomSource source);                           // nullptr restores the CRT rand()

    static void install();
    static void remove();
    static void alter(float deltaTime);
    static void findMatches(void *playerObject);

    static void setUpdateTime(float seconds);
    static float getUpdateTime();
    static void setSensitivity(float percent);
    static float getSensitivity();

    static bool isAnonymous();
    static bool isRolePlay();
    static bool isHelper();
    static bool isLookingForGroup();
    static bool isAwayFromKeyBoard();
    static bool isDisplayingFactionRank();

    static void setPreferenceId(const MatchMakingId &matchMakingId);
    static const MatchMakingId &getPreferenceId();
    static void findQuickMatch(const Unicode::String &quickMatchString);
    static void loadUserSettings();

    // test support
    static const Categories &getCategoriesForTest();
    static size_t getQueuedMatchCountForTest();
    static size_t getDisplayedMatchCountForTest();
    static std::string getPreferenceIdIntStringForTest();
    static std::string getTimersForTest();   // "disp=%08x clean=%08x upd=%08x timer=%08x sens=%08x": the float bits of the five timers / options
    static void resetForTest();

private:
    MatchMakingManager();
};

#endif
