// GroupObject.h -- the universe object of a player group: the member list (id + name), the ship formation members, the group level, the formation name crc, the
// loot master and the loot rule.
//
#ifndef SWG_CLIENT_GAME_OBJECTSOCIAL_GROUPOBJECT_H
#define SWG_CLIENT_GAME_OBJECTSOCIAL_GROUPOBJECT_H

#include "AutoDeltaVariableCallback.h"
#include "AutoDeltaVector.h"
#include "NetworkId.h"
#include "UniverseObject.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class CreatureObject;

class GroupObject : public UniverseObject
{
public:
    typedef std::pair<NetworkId, std::string> GroupMember;
    typedef std::vector<GroupMember> GroupMemberVector;
    typedef std::pair<NetworkId /*ship*/, int /*formation slot*/> GroupShipFormationMember;

    enum LootRule
    {
        LR_freeForAll = 0,
        LR_masterLooter,
        LR_lottery,
        LR_random,
        LR_numberOfLootRules
    };

    // The Transceiver message identifiers (MessageDispatch::Transceiver<const Payload &, Message>), emitted by the handlers below.
    struct Messages
    {
        struct MembersChanged { typedef GroupObject Payload; };
        struct MemberAdded { typedef std::pair<GroupObject *, const GroupMember *> Payload; };
        struct MemberRemoved { typedef std::pair<GroupObject *, const GroupMember *> Payload; };
        struct MemberShipsChanged { typedef GroupObject Payload; };
        struct MemberShipAdded { typedef std::pair<GroupObject *, const GroupShipFormationMember *> Payload; };
        struct MemberShipRemoved { typedef std::pair<GroupObject *, const GroupShipFormationMember *> Payload; };
        struct FormationNameCrcChanged { typedef GroupObject Payload; };
        struct LootMasterChanged { typedef GroupObject Payload; };
        struct LootRuleChanged { typedef GroupObject Payload; };
    };

    // the AutoDeltaVariableCallback callback classes (vtables)
    struct Callbacks
    {
        struct FormationNameCrcChanged { void modified(GroupObject &target, const uint32_t &oldValue, const uint32_t &newValue, bool local); };
        struct LootMasterChanged { void modified(GroupObject &target, const NetworkId &oldValue, const NetworkId &newValue, bool local); };
        struct LootRuleChanged { void modified(GroupObject &target, const uint32_t &oldValue, const uint32_t &newValue, bool local); };
    };

    // The result of getMembersInShipsList
    struct ShipMemberData
    {
        NetworkId m_ship;
        int m_playerCount;
        bool m_leader;
    };

    explicit GroupObject(const SharedObjectTemplate *newTemplate);
    virtual ~GroupObject();

    const GroupMemberVector &getGroupMembers() const { return m_groupMembers.get(); }                   // +0x2ac
    const std::string &getGroupName() const { return m_groupName.get(); }                                // +0x288
    uint32_t getFormationNameCrc() const { return m_formationNameCrc.get(); }                            // +0x32c
    int16_t getGroupLevel() const { return m_groupLevel.get(); }                                         // +0x31c
    const NetworkId &getLootMaster() const { return m_lootMaster.get(); }                                // +0x348
    int getLootRule() const { return static_cast<int>(m_lootRule.get()); }                               // +0x370
    const std::vector<GroupShipFormationMember> &getGroupShipFormationMembers() const { return m_groupShipFormationMembers.get(); }   // +0x2e4

    const GroupMember *findMember(const NetworkId &id, bool &isLeader) const;
    const GroupMember *findMember(const std::string &name, bool &isLeader) const;
    const GroupMember *findMemberByIndex(int indexToFind, const NetworkId &ignoreId) const;
    NetworkId findShipByIndex(int index) const;
    int getIndexForMember(const NetworkId &id) const;
    const NetworkId &getLeader() const;
    const NetworkId &getShipFromMember(const NetworkId &id) const;
    int getShipFormationSlotFromMember(const NetworkId &id) const;
    const GroupMember *findMemberFromFormationSlot(int formationSlot) const;
    std::vector<ShipMemberData> getMembersInShipsList() const;
    bool isGroupMember(const NetworkId &networkId) const;

    // CreatureObject::targetGroupMember (the "targetGroup0" .. "targetGroup7" hot keys of the HUD), placed here because the object library cannot see
    // GroupObject.  In the creature's group, a creature on the ground (seat type 0) looks at the index-th group member that is not itself (none: the invalid
    // id), a creature in a ship seat at the ship with index (index + 1) in the group's ship list.  Nothing happens without a group.
    static void targetGroupMember(CreatureObject &creature, int index);

    void membersOnChanged();
    void membersOnErase(unsigned int n, const GroupMember &member);
    void membersOnInsert(unsigned int n, const GroupMember &member);
    void memberShipsOnChanged();
    void memberShipsOnErase(unsigned int n, const GroupShipFormationMember &member);
    void memberShipsOnInsert(unsigned int n, const GroupShipFormationMember &member);

private:
    GroupObject(const GroupObject &);
    GroupObject &operator=(const GroupObject &);

    Archive::AutoDeltaVariable<std::string> m_groupName;                                                                   // +0x288
    Archive::AutoDeltaVector<GroupMember, GroupObject> m_groupMembers;                                                      // +0x2ac
    Archive::AutoDeltaVector<GroupShipFormationMember, GroupObject> m_groupShipFormationMembers;                           // +0x2e4
    Archive::AutoDeltaVariable<int16_t> m_groupLevel;                                                                       // +0x31c
    Archive::AutoDeltaVariableCallback<uint32_t, Callbacks::FormationNameCrcChanged, GroupObject> m_formationNameCrc;       // +0x32c
    Archive::AutoDeltaVariableCallback<NetworkId, Callbacks::LootMasterChanged, GroupObject> m_lootMaster;                  // +0x348
    Archive::AutoDeltaVariableCallback<uint32_t, Callbacks::LootRuleChanged, GroupObject> m_lootRule;                       // +0x370
};

#endif
