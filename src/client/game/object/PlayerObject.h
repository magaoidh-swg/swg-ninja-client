// PlayerObject.h -- the "ghost" object of a player character (slot "ghost" of the CreatureObject): commands, experience, waypoints, quests, crafting state,
// friend / ignore lists and the other per-character data the server keeps with the player.
//
#ifndef SWG_CLIENT_GAME_OBJECT_PLAYEROBJECT_H
#define SWG_CLIENT_GAME_OBJECT_PLAYEROBJECT_H

#include "AutoDeltaMap.h"
#include "AutoDeltaVariableCallback.h"
#include "AutoDeltaVector.h"
#include "IntangibleObject.h"
#include "NetworkId.h"
#include "PlayerArchive.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class Quest;

class PlayerObject : public IntangibleObject
{
public:
    typedef std::pair<uint32_t, uint32_t> DraftSchematic;

    // the change callbacks of the variables: the transceiver emits of the original, behind seams (every pointer is optional)
    struct Hooks
    {
        bool (*isLocalPlayerObject)(const PlayerObject &);                        // Game::getPlayerObject() == this
        void (*experienceChanged)(const PlayerObject &);                          // the experience map callbacks and the +0x344 callback: Messages::ExperienceChanged
        void (*commandsChanged)(const PlayerObject &);                            // CommandsChanged
        void (*commandAdded)(const PlayerObject &, const std::string &);          // insert, and set with the new value: CommandAdded
        void (*commandRemoved)(const PlayerObject &, const std::string &);        // erase, and set with the old value: CommandRemoved
        void (*friendsChanged)(const PlayerObject &);
        void (*ignoredChanged)(const PlayerObject &);
        void (*whoStatusChanged)(const PlayerObject &);                           // the callback of the variable +0x44c: WhoStatusChanged(new id)
        // the same callback's status text of every changed bit (looking for group, role play, helper, anonymous, away from keyboard, faction rank), already localized:
        // PlayerObject::Messages::WhoStatusMessage, received by the chat windows.  Default: UNIMPLEMENTED once per use, the text is not shown.
        void (*whoStatusMessage)(const Unicode::String &text);
        // the callback of the variable +0x51c: the "game_language:language_current" system message, then SpokenLangaugeChanged(1)
        void (*spokenLanguageChanged)(const PlayerObject &);
        void (*jediStateChanged)(const PlayerObject &);                           // the callback of the variable +0x6a4: JediStateChanged
        // the waypoint maps (they emit Messages::WaypointsChanged) and the quest callbacks (CompletedQuestsChanged,
        // ActiveQuestsChanged, QuestsChanged); their listeners are the datapad screens
        void (*waypointsChanged)(const PlayerObject &);
        void (*completedQuestsChanged)(const PlayerObject &);
        void (*activeQuestsChanged)(const PlayerObject &);
        void (*questsChanged)(const PlayerObject &);
        // CuiSkillManager::localizeSkillTitle: StringId("skl_n"-like table, title).localize into the string; false (and the string cleared) for an empty title.
        // Default: UNIMPLEMENTED, the localized title stays empty.
        bool (*localizeSkillTitle)(const std::string &title, Unicode::String &localized);
        // Game's install argument (Game::getInstallArgument), which toggleAwayFromKeyBoard tests against 0.  Default (unbound): 0.
        int (*getGameInstallArgument)();
        Hooks()
            : isLocalPlayerObject(0), experienceChanged(0), commandsChanged(0), commandAdded(0), commandRemoved(0), friendsChanged(0), ignoredChanged(0), whoStatusChanged(0), whoStatusMessage(0),
              spokenLanguageChanged(0), jediStateChanged(0), waypointsChanged(0), completedQuestsChanged(0), activeQuestsChanged(0), questsChanged(0), localizeSkillTitle(0),
              getGameInstallArgument(0) {}
    };
    static Hooks &hooks();
    static void resetHooks();

    // true while the local player's command list holds the command "admin"; it lifts the inventory
    // overload movement block (PlayerCreatureController::realAlter)
    static bool getHasAdminCommand();

    // the callback classes of the AutoDeltaVariableCallback members (Callbacks::MatchMakingCharacterIdChanged,
    // SpokenLanguageChanged, JediStateChanged, DefaultCallback<Messages::ExperienceChanged, int>)
    // the draft schematic vector callbacks (erase / insert) emit these MessageDispatch messages with
    // the player and the crc pair; DraftSchematicManager listens for the local player.  Connect with Callback::connect(object, method, (tag *)0).
    struct Messages
    {
        struct DraftSchematicChange
        {
            DraftSchematicChange(const PlayerObject *p, const DraftSchematic &s) : player(p), schematic(s) {}
            const PlayerObject *player;
            DraftSchematic schematic;
        };
        struct DraftSchematicAdded {};
        struct DraftSchematicRemoved {};
        // Transceiver<const PlayerObject &, DraftSchematicsChanged>, emitted by the onChanged callback of the +0x2d8 vector (installed by the constructor,
        // removed by endBaselines).  The original client connects nothing to it.
        struct DraftSchematicsChanged {};
    };

    struct Callbacks
    {
        struct TitleChanged { void modified(PlayerObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
        struct PrivilegeChanged { void modified(PlayerObject &target, const uint8_t &oldValue, const uint8_t &value, bool isLocal) const; };
        struct CompletedQuestsChanged { void modified(PlayerObject &target, const PlayerByteBitArray &oldValue, const PlayerByteBitArray &value, bool isLocal) const; };
        struct ActiveQuestsChanged { void modified(PlayerObject &target, const PlayerByteBitArray &oldValue, const PlayerByteBitArray &value, bool isLocal) const; };
        struct WhoStatusChanged { void modified(PlayerObject &target, const PlayerBitSet128 &oldValue, const PlayerBitSet128 &value, bool isLocal) const; };
        struct ExperienceModified { void modified(PlayerObject &target, const int &oldValue, const int &value, bool isLocal) const; };
        struct SpokenLanguageChanged { void modified(PlayerObject &target, const int &oldValue, const int &value, bool isLocal) const; };
        struct JediStateChanged { void modified(PlayerObject &target, const int &oldValue, const int &value, bool isLocal) const; };
    };

    explicit PlayerObject(const SharedObjectTemplate *newTemplate);
    virtual ~PlayerObject();

    virtual void endBaselines();

    // not virtual, called by CreatureObject::alter; named alterPlayer because ClientObject::alter is the virtual of the same name: the update timer restarts
    // when the quest bit array counter at +0x560 changed
    void alterPlayer(float time);

    // the waypoint objects of the player's waypoint maps that the datapad does not hold yet are made (GroundScene::processEvent at the end of loading, for
    // the local player).  The per-frame alterPlayer does the same as soon as the datapad exists (replayBaselineWaypoints); this is the original's own call
    void createMissingWaypointObjects();

    // ---- commands (the "abilities" of the player)
    void addCommand(const std::string &name);
    void removeCommand(const std::string &name);
    bool hasCommand(const std::string &name) const;
    const std::vector<std::string> &getCommands() const { return m_commands.get(); }

    // draft schematics and experience (CreatureObject forwards to these)
    void addDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc);       // push_back (vtable +0x2c) of the pair
    void removeDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc);    // erase (vtable +0x24) of the first equal pair
    void setExperience(const std::string &name, int amount);              // m_experience.set(name, amount)
    bool getExperience(const std::string &name, int &amount) const;       // false and `amount` untouched without an entry

    // ---- accessors of the other members (Core3 names)
    const PlayerBitSet128 &getMatchmakingBits() const { return m_matchmakingBits.get(); }               // +0x44c
    const PlayerBitSet128 &getProfileBits() const { return m_profileBits.get(); }                       // +0x420
    const std::string &getTitle() const { return m_title.get(); }                                       // +0x4f0
    const Unicode::String &getLocalizedTitle() const { return m_localizedTitle; }                       // +0x414
    int getBirthDate() const { return m_birthDate.get(); }                                              // +0x540
    int getPlayedTime() const { return m_playedTime.get(); }                                            // +0x554
    float getPlayedTimeTimer() const { return m_timer; }                                                // +0x56c: seconds since +0x554 last changed
    uint8_t getPrivilegeFlag() const { return m_privilegeFlag.get(); }                                  // +0x5e8
    const Archive::AutoDeltaMap<std::string, int, PlayerObject> &getExperience() const { return m_experience; }   // +0x310
    const Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject> &getWaypoints() const { return m_waypoints; }   // +0x538
    int getForcePower() const { return m_forcePower.get(); }                                            // +0x374
    int getMaxForcePower() const { return m_maxForcePower.get(); }                                      // +0x360
    const PlayerByteBitArray &getCompletedQuests() const { return m_completedQuests.get(); }            // +0x604
    const PlayerByteBitArray &getActiveQuests() const { return m_activeQuests.get(); }                  // +0x638
    const Archive::AutoDeltaMap<uint32_t, PlayerQuestData, PlayerObject> &getQuests() const { return m_quests; }   // +0x66c
    int getExperimentFlag() const { return m_experimentFlag.get(); }                                    // +0x388
    int getCraftingStage() const { return m_craftingStage.get(); }                                      // +0x3b0
    const NetworkId &getNearestCraftingStation() const { return m_nearestCraftingStation.get(); }      // +0x3c8
    const std::vector<DraftSchematic> &getDraftSchematics() const { return m_draftSchematics.get(); }   // +0x2d8
    int getExperimentationPoints() const { return m_experimentationPoints.get(); }                      // +0x39c (initially 8)
    int getAccomplishmentCounter() const { return m_accomplishmentCounter.get(); }                      // +0x344
    const std::vector<std::string> &getFriends() const { return m_friends.get(); }                      // +0x480
    const std::vector<std::string> &getIgnored() const { return m_ignored.get(); }                      // +0x4b8
    int getLanguage() const { return m_language.get(); }                                                // +0x51c
    int getFoodFilling() const { return m_foodFilling.get(); }                                          // +0x570
    int getFoodMax() const { return m_foodMax.get(); }                                                  // +0x584
    int getDrinkFilling() const { return m_drinkFilling.get(); }                                        // +0x598
    int getDrinkMax() const { return m_drinkMax.get(); }                                                // +0x5ac
    int getMedsFilling() const { return m_medsFilling.get(); }                                          // +0x5c0
    int getMedsMax() const { return m_medsMax.get(); }                                                  // +0x5d4
    const Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject> &getGroupWaypoints() const { return m_groupWaypoints; }   // +0x53c
    int getJediState() const { return m_jediState.get(); }                                              // +0x6a4

    void setPlayerSpecificCallbacks();

    // ---- biography (client side members, not AutoDelta variables)
    // stores the biography text (+0x3f8).  With sendToServer (the local player) a text that differs from the stored one is sent first as the command
    // "setBiography" (Crc::normalizeAndCalculate) with the text as its parameter and no target (ClientCommandQueue::enqueueCommand)
    void setBiography(const Unicode::String &text, bool sendToServer);
    const Unicode::String &getBiography() const { return m_biography; }

    // the byte at +0x411, set once the server answered the biography request (CuiCharacterSheet reads it)
    void setBiographyRetrieved(bool retrieved) { m_biographyRetrieved = retrieved; }
    bool isBiographyRetrieved() const { return m_biographyRetrieved; }
    // the "requestBiography" command, addressed to the creature that holds this PlayerObject (ContainerInterface::getContainedByObject), no
    // parameters.  The local player's own object asks ONCE (the byte at +0x410 is set before the command is sent, even when there is no creature to ask for); any other
    // player's object asks every time.  CuiCharacterSheet / SwgCuiInventoryInfo (examine) / the community character page call it when they open.
    void requestBiography() const;
    // the "requestBadges" command to the holding creature, every time, for any player (the answer is the BadgesResponseMessage the character sheet and the community
    // character page receive)
    void requestBadges() const;

    // role play / match making flags.  The bits are the ones of the +0x44c variable (the value is at +0x458); the toggles are commands to the server that act only
    // on the local player's own object (Game::getPlayerObject() == this) and carry no target (NetworkId::cms_invalid) and no parameters.
    const PlayerBitSet128 &getMatchMakingPersonalId() const { return m_profileBits.get(); }   // the address of the value of the +0x420 variable (+0x42c); getProfileBits is the same
    void toggleAnonymous() const;                                      // command "anon"
    bool isAnonymous() const;                                          // bit 0x7f
    void toggleRolePlay() const;                                       // command "rolePlay"
    bool isRolePlay() const;                                           // bit 2
    void toggleHelper() const;                                         // command "newbiehelper"
    bool isHelper() const;                                             // bit 1
    void toggleLookingForGroup() const;                                // command "lfg"
    bool isLookingForGroup() const;                                    // bit 0
    void toggleAwayFromKeyBoard() const;                               // command "toggleAwayFromKeyBoard"; also needs Game's install argument == 0
    bool isAwayFromKeyBoard() const;                                   // bit 7
    void toggleDisplayingFactionRank() const;                          // command "toggleDisplayingFactionRank"; also needs the install argument == 0
    bool isDisplayingFactionRank() const;                              // bit 9
    bool isLinkDead() const;                                           // bit 8

    // title and languages
    // nothing when the title is the current one, else the "setCurrentSkillTitle" command (no target, the title as the parameter)
    void setTitle(const std::string &title);
    // a valid language (GameLanguageManager::isLanguageValid) that differs from the current one sends "setSpokenLanguage" with the id as text.  "Differs" is the
    // original's own test: the machine code (neg / sbb / inc / cmp) compares (current language == 0 ? 1 : 0) with the id, not the language with the id
    void setSpokenLanguage(int languageId);
    int getSpokenLanguage() const { return m_language.get(); }         // +0x528, the value of the +0x51c variable
    // only for the local player's object; the skill mod "<language>_speak" / "<language>_comprehend" (GameLanguageManager) of the player
    // creature (Game::getPlayerCreature) must be above zero (base + bonus); comprehension falls back to "language_all_comprehend"
    bool speaksLanguage(int languageId) const;
    bool comprehendsLanguage(int languageId) const;

    // the other accessors
    void setLastSitOnAttemptUniqueId(uint32_t id) { m_lastSitOnAttemptUniqueId = id; }         // +0x600; the chair the player tried to sit on, CommandCppFuncs::sitClient
    uint32_t getLastSitOnAttemptUniqueId() const { return m_lastSitOnAttemptUniqueId; }
    // __ftol (truncation, the low dword) of the float timer + the played time variable: the seconds the character has played, counted up between the server's updates
    int getPlayedSeconds() const { return playedSecondsOf(m_playedTime.get(), m_timer); }
    static int playedSecondsOf(int playedTime, float timer);
    void clientSetMaxForcePower(int value);                            // sets the variable when it differs
    void clientSetForcePower(int value);
    int getFood() const { return m_foodFilling.get(); }
    int getMaxFood() const { return m_foodMax.get(); }
    int getDrink() const { return m_drinkFilling.get(); }
    int getMaxDrink() const { return m_drinkMax.get(); }
    int getMeds() const { return m_medsFilling.get(); }                // +0x5cc; no caller in the original client
    int getMaxMeds() const { return m_medsMax.get(); }                 // +0x5e0; no caller in the original client
    // the virtual PlayerObject adds to the IntangibleObject vtable: the jedi state value (+0x6b0) is exactly 2, 4 or 8 (a compare chain, not a mask)
    virtual bool isJedi() const;
    bool isNormalPlayer() const { return m_privilegeFlag.get() == 0; }                     // +0x5f4 == 0; no caller in the original client
    bool isCustomerServiceRepresentative() const { return m_privilegeFlag.get() == 1; }
    bool isDeveloper() const { return m_privilegeFlag.get() == 2; }

    // quests: the bit arrays are indexed by the row of the quest table, the quest map by the quest's crc
    bool isQuestActive(uint32_t row) const { return m_activeQuests.get().test(row); }
    bool isQuestComplete(uint32_t row) const { return m_completedQuests.get().test(row); }
    // The active quests (the entries whose flags byte is 0: not completed, not failed) / all entries: QuestManager::getQuest(crc) of every key in key order, a
    // quest that the manager does not know is skipped; the quests are appended to `result`
    void questGetActiveQuests(std::vector<const Quest *> &result) const;
    void questGetAllQuests(std::vector<const Quest *> &result) const;
    bool questHasActiveQuest(uint32_t questCrc) const;                  // an entry exists and its flags byte is 0
    bool questHasActiveQuestTask(uint32_t questCrc, int taskId) const;  // the entry exists, flags == 0 and the task's bit is set in the active task mask
    bool questHasCompletedQuestTask(uint32_t questCrc, int taskId) const;   // the entry exists and (flags != 0 or the task's bit is set in the completed mask)
    int questCount() const;                                             // the number of bits set in the +0x644 array + the size of the quest map

private:
    PlayerObject(const PlayerObject &);
    PlayerObject &operator=(const PlayerObject &);

    // ---- AutoDelta members in memory order
    Archive::AutoDeltaVector<std::string, PlayerObject> m_commands;                                   // +0x2a0
    Archive::AutoDeltaVector<DraftSchematic, PlayerObject> m_draftSchematics;           // +0x2d8
    Archive::AutoDeltaMap<std::string, int, PlayerObject> m_experience;                 // +0x310
    // before the local player test).  The accessor keeps the Core3 role name.
    Archive::AutoDeltaVariableCallback<int, Callbacks::ExperienceModified, PlayerObject> m_accomplishmentCounter;
    Archive::AutoDeltaVariable<int> m_maxForcePower;                                    // +0x360
    Archive::AutoDeltaVariable<int> m_forcePower;                                       // +0x374
    Archive::AutoDeltaVariable<int> m_experimentFlag;                                   // +0x388
    Archive::AutoDeltaVariable<int> m_experimentationPoints;                            // +0x39c (initially 8, last value 8)
    Archive::AutoDeltaVariable<int> m_craftingStage;                                    // +0x3b0
    Archive::AutoDeltaVariable<NetworkId> m_nearestCraftingStation;                     // +0x3c8
    Unicode::String m_biography;                                                        // +0x3f8 (client side, not an AutoDelta variable)
    mutable bool m_biographyRequested;                                                  // +0x410: the local player's biography was asked for (requestBiography sets it)
    bool m_biographyRetrieved;                                                          // +0x411
    Archive::AutoDeltaVariable<PlayerBitSet128> m_profileBits;                          // +0x420
    Archive::AutoDeltaVariableCallback<PlayerBitSet128, Callbacks::WhoStatusChanged, PlayerObject> m_matchmakingBits;   // +0x44c (owner at +0x47c)
    Archive::AutoDeltaVector<std::string, PlayerObject> m_friends;                                    // +0x480
    Archive::AutoDeltaVector<std::string, PlayerObject> m_ignored;                                    // +0x4b8
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::TitleChanged, PlayerObject> m_title;   // +0x4f0 (owner at +0x518, set by the constructor)
    Archive::AutoDeltaVariableCallback<int, Callbacks::SpokenLanguageChanged, PlayerObject> m_language;   // +0x51c (owner at +0x534)
    Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject> m_waypoints;         // +0x538 (heap object in the original)
    Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject> m_groupWaypoints;    // +0x53c (heap object in the original)
    Archive::AutoDeltaVariable<int> m_birthDate;                                        // +0x540
    Archive::AutoDeltaVariable<int> m_playedTime;                                       // +0x554
    bool m_baselineWaypointsReplayed;                                                   // not in the original (see replayBaselineWaypoints)
    bool m_waypointCallbacksInstalled;                                                  // not in the original
    uint32_t m_timerKey;                                                                // +0x568: copy of the counter at +0x560
    float m_timer;                                                                      // +0x56c
    Archive::AutoDeltaVariable<int> m_foodFilling;                                      // +0x570
    Archive::AutoDeltaVariable<int> m_foodMax;                                          // +0x584
    Archive::AutoDeltaVariable<int> m_drinkFilling;                                     // +0x598
    Archive::AutoDeltaVariable<int> m_drinkMax;                                         // +0x5ac
    Archive::AutoDeltaVariable<int> m_medsFilling;                                      // +0x5c0
    Archive::AutoDeltaVariable<int> m_medsMax;                                          // +0x5d4
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::PrivilegeChanged, PlayerObject> m_privilegeFlag;   // +0x5e8 (owner at +0x5fc, set by the constructor)
    uint32_t m_lastSitOnAttemptUniqueId;                                                // +0x600
    Unicode::String m_localizedTitle;                                                   // +0x414: the title as the skill title table localizes it
    Archive::AutoDeltaVariableCallback<PlayerByteBitArray, Callbacks::CompletedQuestsChanged, PlayerObject> m_completedQuests;   // +0x604 (owner at +0x634)
    Archive::AutoDeltaVariableCallback<PlayerByteBitArray, Callbacks::ActiveQuestsChanged, PlayerObject> m_activeQuests;         // +0x638 (owner at +0x668)
    Archive::AutoDeltaMap<uint32_t, PlayerQuestData, PlayerObject> m_quests;            // +0x66c
    Archive::AutoDeltaVariableCallback<int, Callbacks::JediStateChanged, PlayerObject> m_jediState;     // +0x6a4 (owner at +0x6bc)

    // the change callbacks that setPlayerSpecificCallbacks installs
    void experienceEntryChanged(const std::string &, const int &);
    void experienceEntrySet(const std::string &, const int &, const int &);
    void commandsModified();
    void commandErased(const unsigned int, const std::string &);
    void commandInserted(const unsigned int, const std::string &);
    void commandSet(const unsigned int, const std::string &, const std::string &);
    void friendsModified();
    void ignoredModified();
    // the waypoint maps (the personal ones and the group ones), the draft schematic vector and the quest map
    void waypointSet(const NetworkId &, const PlayerWaypoint &, const PlayerWaypoint &);
    void waypointInserted(const NetworkId &, const PlayerWaypoint &);
    void waypointErased(const NetworkId &, const PlayerWaypoint &);
    void groupWaypointSet(const NetworkId &, const PlayerWaypoint &, const PlayerWaypoint &);
    void groupWaypointInserted(const NetworkId &, const PlayerWaypoint &);
    void groupWaypointErased(const NetworkId &, const PlayerWaypoint &);
    void draftSchematicErased(const unsigned int, const DraftSchematic &);
    void draftSchematicInserted(const unsigned int, const DraftSchematic &);
    void draftSchematicsModified();                                                               // Messages::DraftSchematicsChanged(player)
    void questEntryChanged(const uint32_t &, const PlayerQuestData &);
    void questEntrySet(const uint32_t &, const PlayerQuestData &, const PlayerQuestData &);
    bool replayBaselineWaypoints();                                                               // not in the original: the baseline entries get their waypoint objects
    void recomputeAdminFlag();                                                          // scans the command list for "admin"
    friend struct Callbacks::TitleChanged;
    friend struct Callbacks::PrivilegeChanged;
    friend struct Callbacks::CompletedQuestsChanged;
    friend struct Callbacks::ActiveQuestsChanged;
    friend struct Callbacks::WhoStatusChanged;
    friend struct Callbacks::ExperienceModified;
    friend struct Callbacks::SpokenLanguageChanged;
    friend struct Callbacks::JediStateChanged;
};

#endif
