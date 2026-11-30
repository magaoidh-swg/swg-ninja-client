// GroupObject.cpp -- see GroupObject.h.
#include "GroupObject.h"

#include "CachedNetworkId.h"
#include "CreatureObject.h"
#include "NetworkIdArchive.h"
#include "ObjectSocialExternals.h"
#include "Transceiver.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <map>
#include <string>

namespace
{
    // The process wide Transceivers of the original (static objects with the Message type as the identifier); the emitMessage bodies are the inlined
    // Transceiver::emitMessage loops (locked flag set, local receivers, the global receiver list, pending adds / removes).
    namespace Transceivers
    {
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MembersChanged::Payload &, GroupObject::Messages::MembersChanged> MembersChanged;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MemberAdded::Payload &, GroupObject::Messages::MemberAdded> MemberAdded;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MemberRemoved::Payload &, GroupObject::Messages::MemberRemoved> MemberRemoved;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MemberShipsChanged::Payload &, GroupObject::Messages::MemberShipsChanged> MemberShipsChanged;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MemberShipAdded::Payload &, GroupObject::Messages::MemberShipAdded> MemberShipAdded;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::MemberShipRemoved::Payload &, GroupObject::Messages::MemberShipRemoved> MemberShipRemoved;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::FormationNameCrcChanged::Payload &, GroupObject::Messages::FormationNameCrcChanged> FormationNameCrcChanged;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::LootMasterChanged::Payload &, GroupObject::Messages::LootMasterChanged> LootMasterChanged;
        typedef MessageDispatch::Transceiver<const GroupObject::Messages::LootRuleChanged::Payload &, GroupObject::Messages::LootRuleChanged> LootRuleChanged;

        MembersChanged &membersChanged() { static MembersChanged *const t = new MembersChanged; return *t; }
        MemberAdded &memberAdded() { static MemberAdded *const t = new MemberAdded; return *t; }
        MemberRemoved &memberRemoved() { static MemberRemoved *const t = new MemberRemoved; return *t; }
        MemberShipsChanged &memberShipsChanged() { static MemberShipsChanged *const t = new MemberShipsChanged; return *t; }
        MemberShipAdded &memberShipAdded() { static MemberShipAdded *const t = new MemberShipAdded; return *t; }
        MemberShipRemoved &memberShipRemoved() { static MemberShipRemoved *const t = new MemberShipRemoved; return *t; }
        FormationNameCrcChanged &formationNameCrcChanged() { static FormationNameCrcChanged *const t = new FormationNameCrcChanged; return *t; }
        LootMasterChanged &lootMasterChanged() { static LootMasterChanged *const t = new LootMasterChanged; return *t; }
        LootRuleChanged &lootRuleChanged() { static LootRuleChanged *const t = new LootRuleChanged; return *t; }
    }

    const uint32_t kCrcNull = 0;   // Crc::crcNull (the CRC of the empty string)

    // the case insensitive compare of two wide strings of the same length
    bool wideEqualsNoCase(const Unicode::String &a, const Unicode::String &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
        {
            unsigned int x = a[i], y = b[i];
            if (x < 128)
                x = static_cast<unsigned int>(std::tolower(static_cast<int>(x)));
            if (y < 128)
                y = static_cast<unsigned int>(std::tolower(static_cast<int>(y)));
            if (x != y)
                return false;
        }
        return true;
    }

    int compareNoCase(const char *a, const char *b, size_t n)
    {
        for (size_t i = 0; i < n; ++i)
        {
            const int x = std::tolower(static_cast<unsigned char>(a[i]));
            const int y = std::tolower(static_cast<unsigned char>(b[i]));
            if (x != y)
                return x < y ? -1 : 1;
            if (x == 0)
                return 0;
        }
        return 0;
    }
}

void GroupObject::Callbacks::FormationNameCrcChanged::modified(GroupObject &target, const uint32_t &, const uint32_t &, bool)
{
    Transceivers::formationNameCrcChanged().emitMessage(target);
}

void GroupObject::Callbacks::LootMasterChanged::modified(GroupObject &target, const NetworkId &, const NetworkId &, bool)
{
    Transceivers::lootMasterChanged().emitMessage(target);
}

void GroupObject::Callbacks::LootRuleChanged::modified(GroupObject &target, const uint32_t &, const uint32_t &, bool)
{
    Transceivers::lootRuleChanged().emitMessage(target);
}

GroupObject::GroupObject(const SharedObjectTemplate *newTemplate)
    : UniverseObject(newTemplate),
      m_groupName(),
      m_groupMembers(),
      m_groupShipFormationMembers(),
      m_groupLevel(0),
      m_formationNameCrc(kCrcNull),
      m_lootMaster(),
      m_lootRule(0)
{
    // the registration order of the constructor (ClientObject::addSharedVariable_np for every variable)
    addSharedVariable_np(m_groupMembers);               // +0x2ac
    addSharedVariable_np(m_groupShipFormationMembers);  // +0x2e4
    addSharedVariable_np(m_groupName);                  // +0x288
    addSharedVariable_np(m_groupLevel);                 // +0x31c
    addSharedVariable_np(m_formationNameCrc);           // +0x32c
    addSharedVariable_np(m_lootMaster);                 // +0x348
    addSharedVariable_np(m_lootRule);                   // +0x370

    m_formationNameCrc.setSourceObject(this);           // +0x344
    m_lootMaster.setSourceObject(this);                 // +0x36c
    m_lootRule.setSourceObject(this);                   // +0x388

    m_groupMembers.setOnChanged(this, &GroupObject::membersOnChanged);                     // slot +0x28
    m_groupMembers.setOnInsert(this, &GroupObject::membersOnInsert);                       // slot +0x30
    m_groupMembers.setOnErase(this, &GroupObject::membersOnErase);                         // slot +0x2c
    m_groupShipFormationMembers.setOnChanged(this, &GroupObject::memberShipsOnChanged);
    m_groupShipFormationMembers.setOnErase(this, &GroupObject::memberShipsOnErase);
    m_groupShipFormationMembers.setOnInsert(this, &GroupObject::memberShipsOnInsert);
}

GroupObject::~GroupObject() {}

void GroupObject::membersOnChanged()
{
    Transceivers::membersChanged().emitMessage(*this);
}

// the member is added; the other_joined_prose system message follows when the local player is in this group and is not the new member
void GroupObject::membersOnInsert(unsigned int, const GroupMember &member)
{
    Messages::MemberAdded::Payload payload(this, &member);
    Transceivers::memberAdded().emitMessage(payload);

    NetworkId groupId, playerId;
    if (ObjectSocialExternals::hooks().getPlayerGroupInfo(groupId, playerId) && groupId == getNetworkId() && playerId != member.first)
        ObjectSocialExternals::hooks().sendGroupMemberProse(true, member.second);
}

// other_left_prose
void GroupObject::membersOnErase(unsigned int, const GroupMember &member)
{
    Messages::MemberRemoved::Payload payload(this, &member);
    Transceivers::memberRemoved().emitMessage(payload);

    NetworkId groupId, playerId;
    if (ObjectSocialExternals::hooks().getPlayerGroupInfo(groupId, playerId) && groupId == getNetworkId() && playerId != member.first)
        ObjectSocialExternals::hooks().sendGroupMemberProse(false, member.second);
}

void GroupObject::memberShipsOnChanged()
{
    Transceivers::memberShipsChanged().emitMessage(*this);
}

void GroupObject::memberShipsOnInsert(unsigned int, const GroupShipFormationMember &member)
{
    Messages::MemberShipAdded::Payload payload(this, &member);
    Transceivers::memberShipAdded().emitMessage(payload);
}

void GroupObject::memberShipsOnErase(unsigned int, const GroupShipFormationMember &member)
{
    Messages::MemberShipRemoved::Payload payload(this, &member);
    Transceivers::memberShipRemoved().emitMessage(payload);
}

// the member with this id (a 24 byte stride walk over the member vector); isLeader = it is the first one
const GroupObject::GroupMember *GroupObject::findMember(const NetworkId &id, bool &isLeader) const
{
    const GroupMemberVector &members = m_groupMembers.get();
    int index = 0;
    for (GroupMemberVector::const_iterator it = members.begin(); it != members.end(); ++it, ++index)
    {
        if (it->first == id)
        {
            isLeader = (index == 0);
            return &*it;
        }
    }
    return 0;
}

// the member named by the first token of `name` (prefix compare of the token against the member name, or a case insensitive compare of the whole
// decoded names)
const GroupObject::GroupMember *GroupObject::findMember(const std::string &name, bool &isLeader) const
{
    std::string shortName;
    size_t dummySize = 0;
    if (!Unicode::getFirstToken(name, 0, dummySize, shortName))
        return 0;

    const Unicode::String wideName = Unicode::narrowToWide(name);
    const size_t nameLen = shortName.size();

    const GroupMemberVector &members = m_groupMembers.get();
    for (GroupMemberVector::const_iterator it = members.begin(); it != members.end(); ++it)
    {
        const std::string &groupMemberName = it->second;
        bool match = compareNoCase(shortName.c_str(), groupMemberName.c_str(), nameLen) == 0;
        if (!match)
            match = wideEqualsNoCase(StringId::decodeString(Unicode::narrowToWide(groupMemberName)), wideName);
        if (match)
        {
            isLeader = true;   // stores 1 for every match (the retail code does not look at the index here; verified by the differential test)
            return &*it;
        }
    }
    return 0;
}

// the index-th member that is not `ignoreId`
const GroupObject::GroupMember *GroupObject::findMemberByIndex(int indexToFind, const NetworkId &ignoreId) const
{
    const GroupMemberVector &members = m_groupMembers.get();
    int index = 0;
    for (GroupMemberVector::const_iterator it = members.begin(); it != members.end(); ++it)
    {
        if (it->first == ignoreId)
            continue;
        if (index == indexToFind)
            return &*it;
        ++index;
    }
    return 0;
}

NetworkId GroupObject::findShipByIndex(int index) const
{
    const std::vector<ShipMemberData> members = getMembersInShipsList();
    if (index < 0 || index >= static_cast<int>(members.size()))
        return NetworkId::cms_invalid;
    return members[static_cast<size_t>(index)].m_ship;
}

int GroupObject::getIndexForMember(const NetworkId &id) const
{
    const GroupMemberVector &members = m_groupMembers.get();
    int index = 0;
    for (GroupMemberVector::const_iterator it = members.begin(); it != members.end(); ++it, ++index)
        if (it->first == id)
            return index;
    return -1;
}

// the first member, the invalid id for an empty group
const NetworkId &GroupObject::getLeader() const
{
    const GroupMemberVector &members = m_groupMembers.get();
    if (!members.empty())
        return members.front().first;
    return NetworkId::cms_invalid;
}

// the ship of the member (the formation member at the member's index), the invalid id when the index is out of range
const NetworkId &GroupObject::getShipFromMember(const NetworkId &id) const
{
    const int index = getIndexForMember(id);
    const std::vector<GroupShipFormationMember> &ships = m_groupShipFormationMembers.get();
    if (index >= 0 && index < static_cast<int>(ships.size()))
        return ships[static_cast<size_t>(index)].first;
    return NetworkId::cms_invalid;
}

// the formation slot of the member, -1 when out of range
int GroupObject::getShipFormationSlotFromMember(const NetworkId &id) const
{
    const int index = getIndexForMember(id);
    const std::vector<GroupShipFormationMember> &ships = m_groupShipFormationMembers.get();
    if (index >= 0 && index < static_cast<int>(ships.size()))
        return ships[static_cast<size_t>(index)].second;
    return -1;
}

// the member whose ship formation slot is `formationSlot` (the member at the same index)
const GroupObject::GroupMember *GroupObject::findMemberFromFormationSlot(int formationSlot) const
{
    const std::vector<GroupShipFormationMember> &ships = m_groupShipFormationMembers.get();
    const GroupMemberVector &members = m_groupMembers.get();
    for (size_t i = 0; i < ships.size(); ++i)
    {
        if (ships[i].second == formationSlot && i < members.size())
            return &members[i];
    }
    return 0;
}

bool GroupObject::isGroupMember(const NetworkId &networkId) const
{
    bool dummy = false;
    return findMember(networkId, dummy) != 0;
}

void GroupObject::targetGroupMember(CreatureObject &creature, int index)
{
    GroupObject *const group = dynamic_cast<GroupObject *>(creature.getGroup().getObject());   // +0x7b8
    if (!group)
        return;
    if (creature.getSeatType() == 0)                                                           // not in a ship seat
    {
        const GroupMember *const member = group->findMemberByIndex(index, creature.getNetworkId());
        creature.setLookAtTarget(CachedNetworkId(member ? member->first : NetworkId::cms_invalid));   // the invalid id when there is none
        return;
    }
    creature.setLookAtTarget(CachedNetworkId(group->findShipByIndex(index + 1)));
}

// the ships that contain group members with their player count (and whether the leader is one of them); sorted by ship id, the ship the local player sits
// in first
std::vector<GroupObject::ShipMemberData> GroupObject::getMembersInShipsList() const
{
    typedef std::map<NetworkId, ShipMemberData> ResultsType;
    ResultsType results;

    const NetworkId playerContainingShipId = ObjectSocialExternals::hooks().getPlayerContainingShipId();

    const GroupMemberVector &members = getGroupMembers();
    for (GroupMemberVector::const_iterator i = members.begin(); i != members.end(); ++i)
    {
        const NetworkId &shipId = getShipFromMember(i->first);
        if (shipId != NetworkId::cms_invalid)
        {
            ResultsType::iterator shipData = results.find(shipId);
            if (shipData == results.end())
            {
                ShipMemberData newShip;
                newShip.m_ship = shipId;
                newShip.m_playerCount = 0;
                newShip.m_leader = false;
                shipData = results.insert(std::make_pair(shipId, newShip)).first;
            }
            ++shipData->second.m_playerCount;
            if (i->first == getLeader())
                shipData->second.m_leader = true;
        }
    }

    std::vector<ShipMemberData> sorted;
    sorted.reserve(results.size());
    for (ResultsType::const_iterator it = results.begin(); it != results.end(); ++it)
    {
        if (it->first == playerContainingShipId)
            sorted.insert(sorted.begin(), it->second);
        else
            sorted.push_back(it->second);
    }
    return sorted;
}
