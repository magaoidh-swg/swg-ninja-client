// PlayerObject.cpp -- see PlayerObject.h.
#include "PlayerObject.h"

#include "ClientObjectExternals.h"
#include "ClientWaypointObject.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "GameLanguageManager.h"
#include "Location.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "Quest.h"
#include "QuestManager.h"
#include "StringId.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"
#include "Waypoint.h"

#include <algorithm>
#include <cstdio>

PlayerObject::PlayerObject(const SharedObjectTemplate *newTemplate)
    : IntangibleObject(newTemplate),
      m_commands(),
      m_draftSchematics(),
      m_experience(),
      m_accomplishmentCounter(0),
      m_maxForcePower(0),
      m_forcePower(0),
      m_experimentFlag(0),
      m_experimentationPoints(8),   // 0x3a8 and 0x3ac (value and last value) are 8
      m_craftingStage(0),
      m_nearestCraftingStation(),
      m_biography(),
      m_biographyRequested(false),
      m_biographyRetrieved(false),
      m_profileBits(),
      m_matchmakingBits(),
      m_friends(),
      m_ignored(),
      m_title(),
      m_language(0),
      m_waypoints(),
      m_groupWaypoints(),
      m_birthDate(0),
      m_playedTime(0),
      m_baselineWaypointsReplayed(false),
      m_waypointCallbacksInstalled(false),
      m_timerKey(0),
      m_timer(0.0f),
      m_foodFilling(0),
      m_foodMax(0),
      m_drinkFilling(0),
      m_drinkMax(0),
      m_medsFilling(0),
      m_medsMax(0),
      m_privilegeFlag(0),
      m_lastSitOnAttemptUniqueId(0),
      m_completedQuests(),
      m_activeQuests(),
      m_quests(),
      m_jediState(0)
{
    // the registration order of the constructor
    addFirstParentClientServerVariable_np(m_commands);               // +0x2a0
    addFirstParentClientServerVariable_np(m_experimentFlag);         // +0x388
    addFirstParentClientServerVariable_np(m_craftingStage);          // +0x3b0
    addFirstParentClientServerVariable_np(m_nearestCraftingStation); // +0x3c8
    addFirstParentClientServerVariable_np(m_draftSchematics);        // +0x2d8
    addFirstParentClientServerVariable_np(m_experimentationPoints);  // +0x39c
    addFirstParentClientServerVariable_np(m_accomplishmentCounter);  // +0x344
    addFirstParentClientServerVariable_np(m_friends);                // +0x480
    addFirstParentClientServerVariable_np(m_ignored);                // +0x4b8
    addFirstParentClientServerVariable_np(m_language);               // +0x51c
    addFirstParentClientServerVariable_np(m_foodFilling);            // +0x570
    addFirstParentClientServerVariable_np(m_foodMax);                // +0x584
    addFirstParentClientServerVariable_np(m_drinkFilling);           // +0x598
    addFirstParentClientServerVariable_np(m_drinkMax);               // +0x5ac
    addFirstParentClientServerVariable_np(m_medsFilling);            // +0x5c0
    addFirstParentClientServerVariable_np(m_medsMax);                // +0x5d4
    addFirstParentClientServerVariable_np(m_groupWaypoints);         // +0x53c
    addFirstParentClientServerVariable_np(m_jediState);              // +0x6a4

    addFirstParentClientServerVariable(m_experience);                // +0x310
    addFirstParentClientServerVariable(m_waypoints);                 // +0x538
    addFirstParentClientServerVariable(m_forcePower);                // +0x374
    addFirstParentClientServerVariable(m_maxForcePower);             // +0x360
    addFirstParentClientServerVariable(m_completedQuests);           // +0x604
    addFirstParentClientServerVariable(m_activeQuests);              // +0x638
    addFirstParentClientServerVariable(m_quests);                    // +0x66c

    addSharedVariable(m_matchmakingBits);                            // +0x44c
    addSharedVariable(m_profileBits);                                // +0x420
    addSharedVariable(m_title);                                      // +0x4f0
    addSharedVariable(m_birthDate);                                  // +0x540
    addSharedVariable(m_playedTime);                                 // +0x554
    addSharedVariable_np(m_privilegeFlag);                           // +0x5e8
    m_title.setSourceObject(this);                                   // +0x518
    m_privilegeFlag.setSourceObject(this);                           // +0x5fc
    m_draftSchematics.setOnChanged(this, &PlayerObject::draftSchematicsModified);
}

// the original resets the vtable and destroys the members one by one in reverse order of the constructor (the AutoDelta
// variables, the two bit sets, the strings, the heap objects of the waypoint maps) and ends in the IntangibleObject destructor; the members of this class do the same
PlayerObject::~PlayerObject() {}

void PlayerObject::endBaselines()
{
    IntangibleObject::endBaselines();
    m_draftSchematics.setOnChanged(0, 0);   // the on-changed callback of the draft schematics lives through the baselines only
    setPlayerSpecificCallbacks();
}

// Transceiver<const PlayerObject &, Messages::DraftSchematicsChanged>::emitMessage(*this) (the transceiver singleton is created on first use like the others)
void PlayerObject::draftSchematicsModified()
{
    typedef MessageDispatch::Transceiver<const PlayerObject &, Messages::DraftSchematicsChanged> DraftSchematicsChangedTransceiver;   // type descriptor
    static DraftSchematicsChangedTransceiver *const transceiver = new DraftSchematicsChangedTransceiver;
    transceiver->emitMessage(*this);
}

namespace
{
    bool isLocalPlayerObject(const PlayerObject &player);
}

// the update timer restarts when the value of the variable at +0x554 (the counter at +0x560) changed
void PlayerObject::alterPlayer(float time)
{
    const uint32_t key = static_cast<uint32_t>(m_playedTime.get());
    if (m_timerKey != key)
    {
        m_timer = 0.0f;
        m_timerKey = key;
    }
    m_timer += time;
    if (!m_baselineWaypointsReplayed && isLocalPlayerObject(*this) && m_waypointCallbacksInstalled)
        m_baselineWaypointsReplayed = replayBaselineWaypoints();
}

void PlayerObject::createMissingWaypointObjects()
{
    if (replayBaselineWaypoints())
        m_baselineWaypointsReplayed = true;
}

// insert at the end of the vector
void PlayerObject::addCommand(const std::string &name) { m_commands.push_back(name); }

// remove the first command with this exact name
void PlayerObject::removeCommand(const std::string &name)
{
    const std::vector<std::string> &v = m_commands.get();
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i] == name)
        {
            m_commands.erase(static_cast<unsigned int>(i));
            return;
        }
}

bool PlayerObject::hasCommand(const std::string &name) const
{
    const std::vector<std::string> &v = m_commands.get();
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i] == name)
            return true;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the change callbacks

namespace
{
    PlayerObject::Hooks s_hooks;                                // the seams of the transceiver emits
    bool s_hasAdminCommand = false;
    const char *const k_adminCommand = "admin";                 // assigns the string
}

PlayerObject::Hooks &PlayerObject::hooks() { return s_hooks; }
void PlayerObject::resetHooks() { s_hooks = Hooks(); }
bool PlayerObject::getHasAdminCommand() { return s_hasAdminCommand; }

namespace
{
    bool isLocalPlayerObject(const PlayerObject &player) { return s_hooks.isLocalPlayerObject && s_hooks.isLocalPlayerObject(player); }   // player
}

// the variable callbacks: Transceiver emits of the original (PlayerObject::Messages::WhoStatusChanged / SpokenLangaugeChanged / JediStateChanged / ExperienceChanged)
// Callbacks::MatchMakingCharacterIdChanged: only the local player, nothing while its baselines are being set (ClientObject::isSettingBaselines).  Per
// changed bit, in the order 0 / 2 / 1 / 0x7f / 7 / 9, the original localizes the StringId of the new state ("on" when
// the new bit is set, "off" when it is clear) and emits it as
// PlayerObject::Messages::WhoStatusMessage; then WhoStatusChanged(new id).
// The emit goes through the hook (the chat library is above this one).
namespace
{
    struct WhoStatusText
    {
        int bit;
        const char *table;
        const char *onText;
        const char *offText;
    };
    const WhoStatusText s_whoStatusTexts[6] = {
        { 0x00, "ui_who", "looking_for_group_true", "looking_for_group_false" },
        { 0x02, "ui_who", "roleplay_true", "roleplay_false" },
        { 0x01, "ui_who", "helper_true", "helper_false" },
        { 0x7f, "ui_who", "anonymous_true", "anonymous_false" },
        { 0x07, "ui_afk", "away_from_keyboard_on", "away_from_keyboard_off" },
        { 0x09, "ui_who", "displaying_faction_rank_true", "displaying_faction_rank_false" }
    };
}

void PlayerObject::Callbacks::WhoStatusChanged::modified(PlayerObject &target, const PlayerBitSet128 &oldValue, const PlayerBitSet128 &value, bool) const
{
    if (!isLocalPlayerObject(target))
        return;
    if (target.isSettingBaselines())
        return;
    for (size_t i = 0; i < sizeof(s_whoStatusTexts) / sizeof(s_whoStatusTexts[0]); ++i)
    {
        const WhoStatusText &entry = s_whoStatusTexts[i];
        if (oldValue.test(entry.bit) == value.test(entry.bit))
            continue;
        if (!s_hooks.whoStatusMessage)
        {
            // nobody listens (a host without chat windows): the text is not even localized
            ObjectExternals::unimplemented("PlayerObject match making callback: PlayerObject::hooks.whoStatusMessage is not bound, the chat windows do not show the status text");
            break;
        }
        const StringId id(entry.table, value.test(entry.bit) ? entry.onText : entry.offText);
        s_hooks.whoStatusMessage(id.localize());                                     // PlayerObject::Messages::WhoStatusMessage
    }
    if (s_hooks.whoStatusChanged)
        s_hooks.whoStatusChanged(target);
}
// only the local player; the system message and the SpokenLangaugeChanged emit live in the hook
void PlayerObject::Callbacks::SpokenLanguageChanged::modified(PlayerObject &target, const int &, const int &, bool) const
{
    if (!isLocalPlayerObject(target))
        return;
    if (s_hooks.spokenLanguageChanged)
        s_hooks.spokenLanguageChanged(target);
}
// DefaultCallback<Messages::ExperienceChanged, int> of +0x344: ExperienceChanged(player), every player
void PlayerObject::Callbacks::ExperienceModified::modified(PlayerObject &target, const int &, const int &, bool) const
{
    if (s_hooks.experienceChanged)
        s_hooks.experienceChanged(target);
}
void PlayerObject::Callbacks::JediStateChanged::modified(PlayerObject &target, const int &, const int &, bool) const
{
    if (s_hooks.jediStateChanged)
        s_hooks.jediStateChanged(target);
}

// erase / insert of the experience map: ExperienceChanged(player)
void PlayerObject::experienceEntryChanged(const std::string &, const int &)
{
    if (s_hooks.experienceChanged)
        s_hooks.experienceChanged(*this);
}
void PlayerObject::experienceEntrySet(const std::string &, const int &, const int &)
{
    if (s_hooks.experienceChanged)
        s_hooks.experienceChanged(*this);
}

// the scan the callbacks run over the command list: the admin flag is set when the list holds "admin"
void PlayerObject::recomputeAdminFlag()
{
    const std::vector<std::string> &v = m_commands.get();
    s_hasAdminCommand = std::find(v.begin(), v.end(), std::string(k_adminCommand)) != v.end();
}

// the admin flag, then CommandsChanged(player)
void PlayerObject::commandsModified()
{
    recomputeAdminFlag();
    if (s_hooks.commandsChanged)
        s_hooks.commandsChanged(*this);
}
// CommandRemoved(player, name)
void PlayerObject::commandErased(const unsigned int, const std::string &name)
{
    if (s_hooks.commandRemoved)
        s_hooks.commandRemoved(*this, name);
}
// CommandAdded(player, name)
void PlayerObject::commandInserted(const unsigned int, const std::string &name)
{
    if (s_hooks.commandAdded)
        s_hooks.commandAdded(*this, name);
}
// the old command is removed, the new one added (the emits queue behind the pending lists of the transceivers; the order is Removed, Added)
void PlayerObject::commandSet(const unsigned int, const std::string &oldName, const std::string &newName)
{
    if (s_hooks.commandRemoved)
        s_hooks.commandRemoved(*this, oldName);
    if (s_hooks.commandAdded)
        s_hooks.commandAdded(*this, newName);
}
void PlayerObject::friendsModified()
{
    if (s_hooks.friendsChanged)
        s_hooks.friendsChanged(*this);
}
void PlayerObject::ignoredModified()
{
    if (s_hooks.ignoredChanged)
        s_hooks.ignoredChanged(*this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the waypoint maps, the draft schematic vector and the quest callbacks
namespace
{
    template <class T> T &onceOnly() { static T *const t = new T; return *t; }
    typedef MessageDispatch::Transceiver<const PlayerObject::Messages::DraftSchematicChange &, PlayerObject::Messages::DraftSchematicAdded> DraftAddedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject::Messages::DraftSchematicChange &, PlayerObject::Messages::DraftSchematicRemoved> DraftRemovedTransceiver;

    // the shared Waypoint of the original's map value (one per object id): the wire value copied into it
    Waypoint toWaypoint(const PlayerWaypoint &value)
    {
        Waypoint waypoint(value.objectId);
        WaypointDataBase data;
        data.m_appearanceNameCrc = value.field0;
        data.m_location = Location(Vector(value.x, value.y, value.z), value.cell, value.planetCrc);
        data.setName(value.name);
        data.m_color = value.color;
        data.m_active = value.active != 0;
        waypoint.set(data);
        return waypoint;
    }

    ClientWaypointObject *findWaypointObject(const NetworkId &id)
    {
        return dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(id));
    }

    // Game::getPlayerCreature->getDatapad
    ClientObject *localDatapad()
    {
        if (!ClientObjectExternals::hooks().getPlayer)
            return nullptr;
        CreatureObject *const player = dynamic_cast<CreatureObject *>(ClientObjectExternals::hooks().getPlayer());
        return player ? player->getDatapad() : nullptr;
    }

    void emitWaypointsChanged(const PlayerObject &player)
    {
        if (PlayerObject::hooks().waypointsChanged)
            PlayerObject::hooks().waypointsChanged(player);
    }

    // the waypoint object goes into the datapad volume container with the volume limit lifted while it is added;
    // false when the container refuses it
    bool addToDatapad(ClientObject &datapad, ClientWaypointObject &waypoint, bool allowOverloaded)
    {
        VolumeContainer *const container = ContainerInterface::getVolumeContainer(datapad);
        if (!container)
            return false;
        const int oldCapacity = container->debugDoNotUseSetCapacity(VolumeContainer::VL_NoVolumeLimit);
        Container::ContainerErrorCode error = Container::CEC_Success;
        const bool added = container->add(waypoint, error, allowOverloaded);
        container->debugDoNotUseSetCapacity(oldCapacity);
        container->recalculateVolume();
        return added;
    }

    // the waypoint object leaves the datapad and is destroyed
    bool removeFromDatapad(ClientWaypointObject &waypoint)
    {
        ClientObject *const datapad = localDatapad();
        if (!datapad)
            return false;
        VolumeContainer *const container = ContainerInterface::getVolumeContainer(*datapad);
        if (!container)
            return false;
        Container::ContainerErrorCode error = Container::CEC_Success;
        container->remove(waypoint, error);
        delete &waypoint;
        return true;
    }
}

// the waypoint object of the old value takes over the new value
void PlayerObject::waypointSet(const NetworkId &, const PlayerWaypoint &oldValue, const PlayerWaypoint &newValue)
{
    if (ClientWaypointObject *const waypoint = findWaypointObject(oldValue.objectId))
    {
        waypoint->assignWaypoint(toWaypoint(newValue));
        emitWaypointsChanged(*this);
    }
}

// a new waypoint of the player becomes an object in the datapad
void PlayerObject::waypointInserted(const NetworkId &, const PlayerWaypoint &value)
{
    ClientObject *const datapad = localDatapad();
    if (!datapad || !ContainerInterface::getVolumeContainer(*datapad))
        return;
    ClientWaypointObject *const waypoint = ClientWaypointObject::createClientWaypoint(toWaypoint(value), false);
    if (!waypoint)
        return;
    if (!addToDatapad(*datapad, *waypoint, true))
        delete waypoint;
    else
        emitWaypointsChanged(*this);
}

void PlayerObject::waypointErased(const NetworkId &, const PlayerWaypoint &value)
{
    if (ClientWaypointObject *const waypoint = findWaypointObject(value.objectId))
        if (removeFromDatapad(*waypoint))
            emitWaypointsChanged(*this);
}

// the group waypoints only change an object that no personal waypoint of the same id owns
void PlayerObject::groupWaypointSet(const NetworkId &key, const PlayerWaypoint &oldValue, const PlayerWaypoint &newValue)
{
    if (m_waypoints.find(key) != m_waypoints.end())
        return;
    if (ClientWaypointObject *const waypoint = findWaypointObject(oldValue.objectId))
        waypoint->assignWaypoint(toWaypoint(newValue));
}

// the volume limit is not lifted for the add of a group waypoint (the allowOverloaded argument is 0)
void PlayerObject::groupWaypointInserted(const NetworkId &key, const PlayerWaypoint &value)
{
    if (m_waypoints.find(key) != m_waypoints.end())
        return;
    ClientObject *const datapad = localDatapad();
    if (!datapad || !ContainerInterface::getVolumeContainer(*datapad))
        return;
    ClientWaypointObject *const waypoint = ClientWaypointObject::createClientWaypoint(toWaypoint(value), true);
    if (!waypoint)
        return;
    if (!addToDatapad(*datapad, *waypoint, false))
        delete waypoint;
    else
        emitWaypointsChanged(*this);
}

void PlayerObject::groupWaypointErased(const NetworkId &key, const PlayerWaypoint &value)
{
    if (m_waypoints.find(key) != m_waypoints.end())
        return;
    if (ClientWaypointObject *const waypoint = findWaypointObject(value.objectId))
        if (removeFromDatapad(*waypoint))
            emitWaypointsChanged(*this);
}

// Not in the original.  The unpack of a map calls the insert callback for every baseline entry (the AutoDeltaMap of this build does), but the callbacks
// of the waypoint maps are installed after the baselines of the local player arrived; the entries that have no waypoint object yet get theirs as soon as the datapad exists, which
// is what the baseline unpack would have done had the callbacks been there.  Returns true once the datapad was available.
bool PlayerObject::replayBaselineWaypoints()
{
    ClientObject *const datapad = localDatapad();
    if (!datapad || !ContainerInterface::getVolumeContainer(*datapad))
        return false;
    for (Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject>::const_iterator i = m_waypoints.begin(); i != m_waypoints.end(); ++i)
        if (i->second.objectId.isValid() && !findWaypointObject(i->second.objectId))
            waypointInserted(i->first, i->second);
    for (Archive::AutoDeltaMap<NetworkId, PlayerWaypoint, PlayerObject>::const_iterator i = m_groupWaypoints.begin(); i != m_groupWaypoints.end(); ++i)
        if (i->second.objectId.isValid() && !findWaypointObject(i->second.objectId))
            groupWaypointInserted(i->first, i->second);
    return true;
}

// erase of the draft schematic vector: DraftSchematicRemoved(player, crc pair)
void PlayerObject::draftSchematicErased(const unsigned int, const DraftSchematic &schematic)
{
    onceOnly<DraftRemovedTransceiver>().emitMessage(Messages::DraftSchematicChange(this, schematic));
}

// insert: DraftSchematicAdded(player, crc pair)
void PlayerObject::draftSchematicInserted(const unsigned int, const DraftSchematic &schematic)
{
    onceOnly<DraftAddedTransceiver>().emitMessage(Messages::DraftSchematicChange(this, schematic));
}

// QuestsChanged(player) for any change of the quest map
void PlayerObject::questEntryChanged(const uint32_t &, const PlayerQuestData &)
{
    if (s_hooks.questsChanged)
        s_hooks.questsChanged(*this);
}
void PlayerObject::questEntrySet(const uint32_t &, const PlayerQuestData &, const PlayerQuestData &)
{
    if (s_hooks.questsChanged)
        s_hooks.questsChanged(*this);
}

// the callback of the title: the title through the skill title table; an empty title clears the localized one
void PlayerObject::Callbacks::TitleChanged::modified(PlayerObject &target, const std::string &, const std::string &value, bool) const
{
    if (value.empty())
    {
        target.m_localizedTitle.clear();
        return;
    }
    if (s_hooks.localizeSkillTitle)
        s_hooks.localizeSkillTitle(value, target.m_localizedTitle);
    else
        ObjectExternals::unimplemented("PlayerObject title callback: CuiSkillManager::localizeSkillTitle is not bound, the localized title stays empty");
}
// the callback of the privilege byte: the localized title is made again from the current title
void PlayerObject::Callbacks::PrivilegeChanged::modified(PlayerObject &target, const uint8_t &, const uint8_t &, bool) const
{
    const std::string &title = target.m_title.get();
    if (title.empty())
        target.m_localizedTitle.clear();
    else if (s_hooks.localizeSkillTitle)
        s_hooks.localizeSkillTitle(title, target.m_localizedTitle);
}

void PlayerObject::Callbacks::CompletedQuestsChanged::modified(PlayerObject &target, const PlayerByteBitArray &, const PlayerByteBitArray &, bool) const
{
    if (s_hooks.completedQuestsChanged)
        s_hooks.completedQuestsChanged(target);
}
void PlayerObject::Callbacks::ActiveQuestsChanged::modified(PlayerObject &target, const PlayerByteBitArray &, const PlayerByteBitArray &, bool) const
{
    if (s_hooks.activeQuestsChanged)
        s_hooks.activeQuestsChanged(target);
}

void PlayerObject::setPlayerSpecificCallbacks()
{
    // every player: the experience map
    m_experience.setOnErase(this, &PlayerObject::experienceEntryChanged);
    m_experience.setOnInsert(this, &PlayerObject::experienceEntryChanged);
    m_experience.setOnSet(this, &PlayerObject::experienceEntrySet);
    m_accomplishmentCounter.setSourceObject(this);                        // +0x35c: the experience grant counter +0x344 (ExperienceChanged)

    // the rest only for the local player (Game::getPlayerObject)
    if (!isLocalPlayerObject(*this))
        return;

    m_commands.setOnChanged(this, &PlayerObject::commandsModified);
    m_commands.setOnErase(this, &PlayerObject::commandErased);
    m_commands.setOnInsert(this, &PlayerObject::commandInserted);
    m_commands.setOnSet(this, &PlayerObject::commandSet);
    m_friends.setOnChanged(this, &PlayerObject::friendsModified);
    m_ignored.setOnChanged(this, &PlayerObject::ignoredModified);
    m_language.setSourceObject(this);                                     // +0x534
    m_matchmakingBits.setSourceObject(this);                              // +0x47c
    m_jediState.setSourceObject(this);                                    // +0x6bc

    m_waypointCallbacksInstalled = true;
    m_draftSchematics.setOnErase(this, &PlayerObject::draftSchematicErased);
    m_draftSchematics.setOnInsert(this, &PlayerObject::draftSchematicInserted);
    m_waypoints.setOnSet(this, &PlayerObject::waypointSet);
    m_waypoints.setOnInsert(this, &PlayerObject::waypointInserted);
    m_waypoints.setOnErase(this, &PlayerObject::waypointErased);
    m_groupWaypoints.setOnSet(this, &PlayerObject::groupWaypointSet);
    m_groupWaypoints.setOnInsert(this, &PlayerObject::groupWaypointInserted);
    m_groupWaypoints.setOnErase(this, &PlayerObject::groupWaypointErased);
    m_completedQuests.setSourceObject(this);                                         // +0x634
    m_activeQuests.setSourceObject(this);                                            // +0x668
    m_quests.setOnErase(this, &PlayerObject::questEntryChanged);
    m_quests.setOnInsert(this, &PlayerObject::questEntryChanged);
    m_quests.setOnSet(this, &PlayerObject::questEntrySet);

    recomputeAdminFlag();   // the admin flag: the command list holds "admin"
}

void PlayerObject::setBiography(const Unicode::String &text, bool sendToServer)
{
    if (sendToServer && m_biography != text)
    {
        static uint32_t s_setBiographyCrc = 0;   // computed on first use (of "setBiography")
        static bool s_crcValid = false;
        if (!s_crcValid)
        {
            s_setBiographyCrc = Crc::normalizeAndCalculate("setBiography");
            s_crcValid = true;
        }
        ClientObjectExternals::hooks().enqueueCommand(s_setBiographyCrc, NetworkId(), text);   // crc, invalid id, text, false, 0
    }
    m_biography = text;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the profile functions

namespace
{
    // ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate(name), target, parameters, false, 0).  The original computes each hash once, on first use
    // (the DAT_ words next to the command name strings); the value never changes, so it is computed on every call here.
    void sendCommand(const char *name, const NetworkId &target, const Unicode::String &parameters)
    {
        ClientObjectExternals::hooks().enqueueCommand(Crc::normalizeAndCalculate(name), target, parameters);
    }

    // Game::getPlayerCreature: the scene's player object as a CreatureObject (NULL without a scene or when it is not a creature)
    const CreatureObject *localPlayerCreature()
    {
        Object *const player = ClientObjectExternals::hooks().getPlayer ? ClientObjectExternals::hooks().getPlayer() : nullptr;
        return dynamic_cast<const CreatureObject *>(player);
    }

    // the quest map entry of a crc (the std::map lookup: lower_bound, then the key must not be below the entry's)
    const PlayerQuestData *findQuest(const Archive::AutoDeltaMap<uint32_t, PlayerQuestData, PlayerObject> &quests, uint32_t questCrc)
    {
        const std::map<uint32_t, PlayerQuestData>::const_iterator i = quests.getMap().find(questCrc);
        return i == quests.getMap().end() ? nullptr : &i->second;
    }

    // 1 << (task & 31) (the x86 shift count is taken mod 32); the entry tests only the low 16 bits (test word ptr [esi + 0xa], ax)
    // the same value, with the "bit >= 16 gives 0" case explicit.  MSVC x64 turns (word & (uint16_t)(1u << n)) into a bit test on the word's MEMORY operand
    // with a register bit offset, which indexes past the word when n >= 16 (task 16 read bit 0 of the next field).  x86 keeps the original expression.
    uint16_t taskMask(int taskId)
    {
        const unsigned bit = static_cast<unsigned>(static_cast<uint8_t>(taskId)) & 0x1fu;
        return bit < 16u ? static_cast<uint16_t>(1u << bit) : static_cast<uint16_t>(0);
    }
}

// push_back of the (server crc, shared crc) pair on the draft schematic vector
void PlayerObject::addDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc) { m_draftSchematics.push_back(DraftSchematic(serverCrc, sharedCrc)); }

// the index of the first equal pair (the loop over the 8 byte elements), then erase
void PlayerObject::removeDraftSchematic(uint32_t serverCrc, uint32_t sharedCrc)
{
    const std::vector<DraftSchematic> &v = m_draftSchematics.get();
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i].first == serverCrc && v[i].second == sharedCrc)
        {
            m_draftSchematics.erase(static_cast<unsigned int>(i));
            return;
        }
}

// AutoDeltaMap<std::string, int>::set(name, amount)
void PlayerObject::setExperience(const std::string &name, int amount) { m_experience.set(name, amount); }

// find; the value (node +0x1c) is stored only when the entry exists
bool PlayerObject::getExperience(const std::string &name, int &amount) const
{
    const Archive::AutoDeltaMap<std::string, int, PlayerObject>::const_iterator i = m_experience.find(name);
    if (i == m_experience.end())
        return false;
    amount = i->second;
    return true;
}

// The binary asks Game::getPlayerObject first and branches on it; ContainerInterface::getContainedByObject is the creature that holds the ghost.
void PlayerObject::requestBiography() const
{
    if (isLocalPlayerObject(*this))
    {
        if (m_biographyRequested)
            return;
        m_biographyRequested = true;   // set before the creature is looked up: no creature, no command, and never another try
    }
    if (const Object *const creature = ContainerInterface::getContainedByObject(static_cast<const Object &>(*this)))
        sendCommand("requestBiography", creature->getNetworkId(), Unicode::String());
}

void PlayerObject::requestBadges() const
{
    if (const Object *const creature = ContainerInterface::getContainedByObject(static_cast<const Object &>(*this)))
        sendCommand("requestBadges", creature->getNetworkId(), Unicode::String());
}

// the toggles: only the local player's object, a command without target and parameters
void PlayerObject::toggleAnonymous() const { if (isLocalPlayerObject(*this)) sendCommand("anon", NetworkId::cms_invalid, Unicode::String()); }
void PlayerObject::toggleRolePlay() const { if (isLocalPlayerObject(*this)) sendCommand("rolePlay", NetworkId::cms_invalid, Unicode::String()); }
void PlayerObject::toggleHelper() const { if (isLocalPlayerObject(*this)) sendCommand("newbiehelper", NetworkId::cms_invalid, Unicode::String()); }
void PlayerObject::toggleLookingForGroup() const { if (isLocalPlayerObject(*this)) sendCommand("lfg", NetworkId::cms_invalid, Unicode::String()); }

// also only while Game's install argument is 0
void PlayerObject::toggleAwayFromKeyBoard() const
{
    if (!isLocalPlayerObject(*this) || (hooks().getGameInstallArgument && hooks().getGameInstallArgument() != 0))
        return;
    sendCommand("toggleAwayFromKeyBoard", NetworkId::cms_invalid, Unicode::String());
}
void PlayerObject::toggleDisplayingFactionRank() const
{
    if (!isLocalPlayerObject(*this) || (hooks().getGameInstallArgument && hooks().getGameInstallArgument() != 0))
        return;
    sendCommand("toggleDisplayingFactionRank", NetworkId::cms_invalid, Unicode::String());
}

// the flag tests: BitSet128::test of the bits at +0x458
bool PlayerObject::isAnonymous() const { return m_matchmakingBits.get().test(0x7f); }
bool PlayerObject::isRolePlay() const { return m_matchmakingBits.get().test(2); }
bool PlayerObject::isHelper() const { return m_matchmakingBits.get().test(1); }
bool PlayerObject::isLookingForGroup() const { return m_matchmakingBits.get().test(0); }
bool PlayerObject::isAwayFromKeyBoard() const { return m_matchmakingBits.get().test(7); }
bool PlayerObject::isDisplayingFactionRank() const { return m_matchmakingBits.get().test(9); }
bool PlayerObject::isLinkDead() const { return m_matchmakingBits.get().test(8); }

// the comparison is the length and a byte compare of the current title; the parameter goes through narrowToWide
void PlayerObject::setTitle(const std::string &title)
{
    if (m_title.get() == title)
        return;
    sendCommand("setCurrentSkillTitle", NetworkId::cms_invalid, Unicode::narrowToWide(title));
}

void PlayerObject::setSpokenLanguage(int languageId)
{
    if (!GameLanguageManager::isLanguageValid(languageId))
        return;
    if ((getSpokenLanguage() == 0 ? 1 : 0) == languageId)                                  // the original's own test, see the header
        return;
    char text[256];
    std::snprintf(text, sizeof(text), "%d", languageId);
    sendCommand("setSpokenLanguage", NetworkId::cms_invalid, Unicode::narrowToWide(std::string(text)));
}

bool PlayerObject::speaksLanguage(int languageId) const
{
    if (!isLocalPlayerObject(*this))
        return false;
    std::string skillModName;
    GameLanguageManager::getLanguageSpeakSkillModName(languageId, skillModName);
    const CreatureObject *const creature = localPlayerCreature();
    if (!creature)
        return false;
    const Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject> &mods = creature->getSkillMods();
    const Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject>::const_iterator i = mods.find(skillModName);
    return i != mods.end() && 0 < i->second.first + i->second.second;
}

bool PlayerObject::comprehendsLanguage(int languageId) const
{
    if (!isLocalPlayerObject(*this))
        return false;
    std::string skillModName;
    GameLanguageManager::getLanguageComprehendSkillModName(languageId, skillModName);
    const CreatureObject *const creature = localPlayerCreature();
    if (!creature)
        return false;
    const Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject> &mods = creature->getSkillMods();
    Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject>::const_iterator i = mods.find(skillModName);
    if (i == mods.end())
        i = mods.find(std::string("language_all_comprehend"));                             // the skill mod that grants every language
    return i != mods.end() && 0 < i->second.first + i->second.second;
}

// __ftol (fistp qword: the float truncated towards zero, the low dword of the 64 bit result) + the variable
int PlayerObject::playedSecondsOf(int playedTime, float timer)
{
    const uint32_t seconds = static_cast<uint32_t>(static_cast<int64_t>(timer));
    return static_cast<int>(seconds + static_cast<uint32_t>(playedTime));
}

// the jedi state value is exactly 2, 4 or 8 (a compare chain, not a mask)
bool PlayerObject::isJedi() const
{
    const int state = m_jediState.get();
    return state == 2 || state == 4 || state == 8;
}

// the variable's set only when the value differs
void PlayerObject::clientSetMaxForcePower(int value)
{
    if (value != m_maxForcePower.get())
        m_maxForcePower.set(value);
}
void PlayerObject::clientSetForcePower(int value)
{
    if (value != m_forcePower.get())
        m_forcePower.set(value);
}

void PlayerObject::questGetActiveQuests(std::vector<const Quest *> &result) const
{
    const std::map<uint32_t, PlayerQuestData> &quests = m_quests.getMap();
    for (std::map<uint32_t, PlayerQuestData>::const_iterator i = quests.begin(); i != quests.end(); ++i)
        if (i->second.flags == 0)                                                           // the flags byte at entry +8
            if (const Quest *const quest = QuestManager::getQuest(i->first))
                result.push_back(quest);
}
void PlayerObject::questGetAllQuests(std::vector<const Quest *> &result) const
{
    const std::map<uint32_t, PlayerQuestData> &quests = m_quests.getMap();
    for (std::map<uint32_t, PlayerQuestData>::const_iterator i = quests.begin(); i != quests.end(); ++i)
        if (const Quest *const quest = QuestManager::getQuest(i->first))
            result.push_back(quest);
}

bool PlayerObject::questHasActiveQuest(uint32_t questCrc) const
{
    const PlayerQuestData *const data = findQuest(m_quests, questCrc);
    return data && data->flags == 0;
}

bool PlayerObject::questHasActiveQuestTask(uint32_t questCrc, int taskId) const
{
    const PlayerQuestData *const data = findQuest(m_quests, questCrc);
    return data && data->flags == 0 && (data->stepsA & taskMask(taskId)) != 0;
}

// a flagged entry (completed / failed) counts every task as done
bool PlayerObject::questHasCompletedQuestTask(uint32_t questCrc, int taskId) const
{
    const PlayerQuestData *const data = findQuest(m_quests, questCrc);
    if (!data)
        return false;
    return data->flags != 0 || (data->stepsB & taskMask(taskId)) != 0;
}

// the set bits of the active quest bit array + the size of the quest map
int PlayerObject::questCount() const { return m_activeQuests.get().getSetBitCount() + static_cast<int>(m_quests.size()); }
