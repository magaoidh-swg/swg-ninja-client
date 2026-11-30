// CreatureArchive.h -- the Archive::put / Archive::get overloads of the value types the creature and player AutoDelta packages carry that no other library
// provides: CachedNetworkId, a skill (by name), the wearable list entry, a pair of network ids.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATUREARCHIVE_H
#define SWG_CLIENT_GAME_OBJECT_CREATUREARCHIVE_H

#include "Archive.h"
#include "CachedNetworkId.h"
#include "NetworkId.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "ClientValueArchive.h"

#include <cstdint>
#include <string>
#include <utility>

// one entry of the wearable list of a creature (CreatureObject::m_wearableData, baseline 6)
struct WearableEntry
{
    std::string appearanceData;   // +0 (customization variables of the worn object)
    int arrangement;              // +0xc (-1 = none)
    NetworkId networkId;          // +0x10
    uint32_t objectTemplate;      // +0x18 (the crc of the object template)

    WearableEntry() : appearanceData(), arrangement(-1), networkId(), objectTemplate(0) {}
    bool operator==(const WearableEntry &rhs) const
    {
        return appearanceData == rhs.appearanceData && arrangement == rhs.arrangement && networkId == rhs.networkId && objectTemplate == rhs.objectTemplate;
    }
    bool operator!=(const WearableEntry &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const WearableEntry &source)
{
    Archive::put(target, source.appearanceData);
    Archive::put(target, static_cast<int32_t>(source.arrangement));
    put(target, source.networkId);
    Archive::put(target, static_cast<uint32_t>(source.objectTemplate));
}

inline void get(Archive::ReadIterator &source, WearableEntry &target)
{
    Archive::get(source, target.appearanceData);
    int32_t arrangement = 0;
    Archive::get(source, arrangement);
    target.arrangement = arrangement;
    get(source, target.networkId);
    uint32_t crc = 0;
    Archive::get(source, crc);
    target.objectTemplate = crc;
}

inline void put(Archive::ByteStream &target, const CachedNetworkId &source) { put(target, source.getNetworkId()); }

inline void get(Archive::ReadIterator &source, CachedNetworkId &target)
{
    NetworkId id;
    get(source, id);
    target = id;
}

inline void put(Archive::ByteStream &target, const SkillObject *const &source)
{
    if (source)
        Archive::put(target, source->getSkillName());
    else
        Archive::put(target, std::string());
}

inline void get(Archive::ReadIterator &source, const SkillObject *&target)
{
    std::string name;
    Archive::get(source, name);
    target = name.empty() ? 0 : SkillManager::getInstance().getSkill(name);
}

#endif
