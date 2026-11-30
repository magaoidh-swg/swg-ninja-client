// SlotIdManager.cpp -- see SlotIdManager.h.
#include "SlotIdManager.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <algorithm>
#include <cstddef>
#include <map>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace SlotIdManagerNamespace
{
    // Slot::Slot(slotName, isPlayerModifiable, isAppearanceRelated, hardpointName, combatBone, observe, expose)
    class Slot
    {
    public:
        Slot(const char *slotName, bool playerModifiable, bool appearanceRelated, const char *hardpointName,
             uint16_t combatBone, bool observeWithParent, bool exposeWithParent)
        : m_slotName(slotName, true), m_isPlayerModifiable(playerModifiable), m_isAppearanceRelated(appearanceRelated),
          m_hardpointName(hardpointName, true), m_combatBone(combatBone), m_observeWithParent(observeWithParent),
          m_exposeWithParent(exposeWithParent) {}

        const CrcName &getSlotName() const { return m_slotName; }
        bool isPlayerModifiable() const { return m_isPlayerModifiable; }
        bool isAppearanceRelated() const { return m_isAppearanceRelated; }
        const CrcName &getHardpointName() const { return m_hardpointName; }
        uint16_t getCombatBone() const { return m_combatBone; }
        bool getObserveWithParent() const { return m_observeWithParent; }
        bool getExposeWithParent() const { return m_exposeWithParent; }

    private:
        CrcName m_slotName;
        bool m_isPlayerModifiable;
        bool m_isAppearanceRelated;
        CrcName m_hardpointName;
        uint16_t m_combatBone;
        bool m_observeWithParent;
        bool m_exposeWithParent;
    };

    struct LessSlotName
    {
        bool operator()(const Slot *a, const Slot *b) const { return a->getSlotName() < b->getSlotName(); }
    };

    bool s_installed = false;
    std::vector<Slot *> s_slots;
    std::multimap<uint32_t, Slot *> s_slotsSortedByBone;
    SlotIdManager::AnythingSlotVector s_slotsThatHoldAnything;
    const CrcName s_emptyName;

    // [ClientImprovements] fastAlters (new code, no original counterpart): the generation of the slot table and the caches of the fast alter paths
    unsigned s_generation = 1;
    struct NameCacheEntry
    {
        std::string name;
        SlotId id;
        unsigned generation = 0;
    };
    const unsigned kNameCacheSize = 8;
    NameCacheEntry s_nameCache[kNameCacheSize];
    unsigned s_nameCacheNext = 0;
    std::vector<unsigned char> s_exposeFlags;
    unsigned s_exposeFlagsGeneration = 0;
}

using namespace SlotIdManagerNamespace;

// Compatibility description of the original Slot object (operator new 0x28).
namespace SlotLayoutX86
{
    struct PersistentCrcStringBytes { void *vptr; unsigned crc; void *mbm; char *buffer; };   // 16 bytes
    struct Slot
    {
        PersistentCrcStringBytes slotName;        // +0x00
        unsigned char isPlayerModifiable;         // +0x10
        unsigned char isAppearanceRelated;        // +0x11
        unsigned char pad12[2];
        PersistentCrcStringBytes hardpointName;   // +0x14
        unsigned short combatBone;                // +0x24
        unsigned char observeWithParent;          // +0x26
        unsigned char exposeWithParent;           // +0x27
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Slot) == 0x28, "original Slot is 0x28 bytes (operator new(0x28))");
    SWG_ORIGINAL_LAYOUT(offsetof(Slot, isPlayerModifiable) == 0x10 && offsetof(Slot, isAppearanceRelated) == 0x11, "flags at +0x10/+0x11");
    SWG_ORIGINAL_LAYOUT(offsetof(Slot, hardpointName) == 0x14 && offsetof(Slot, combatBone) == 0x24, "hardpoint +0x14, bone +0x24");
    SWG_ORIGINAL_LAYOUT(offsetof(Slot, observeWithParent) == 0x26 && offsetof(Slot, exposeWithParent) == 0x27, "observe +0x26, expose +0x27");
}

namespace
{
    const Tag TAG_0006 = TAG_STR("0006");
    const Tag TAG_DATA = TAG_STR("DATA");

    const Slot *slotFor(const SlotId &id, const char *what)
    {
        if (id == SlotId::invalid) return nullptr;
        if (id.getSlotId() < 0 || id.getSlotId() >= static_cast<int>(s_slots.size()))
            UtilityDiag::fatal("SlotIdManager::%s: slot id %d out of range [0,%d)", what, id.getSlotId(), static_cast<int>(s_slots.size()));
        return s_slots[static_cast<size_t>(id.getSlotId())];
    }
}

void SlotIdManager::install(const std::string &filename, bool loadHardpointNameData)
{
    Iff iff;
    IffSource::open(filename, iff, false);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0006)
        load_0006(iff, loadHardpointNameData);
    else
        UtilityDiag::fatal("unsupported SlotIdManager file format [%s]", tagToString(version).c_str());
    s_installed = true;
    ++s_generation;   // the caches of the fast alter paths start again
}

bool SlotIdManager::isInstalled() { return s_installed; }

void SlotIdManager::load_0006(Iff &iff, bool loadHardpointNameData)
{
    if (!iff.enterForm(TAG_0006)) UtilityDiag::fatal("SlotIdManager: expected FORM 0006");
    if (!iff.enterChunk(TAG_DATA)) UtilityDiag::fatal("SlotIdManager: expected chunk DATA");

    // entries until the chunk is exhausted (there is no count)
    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string slotName = iff.read_string();
        const bool canAcceptAnyItem = iff.read_uint8() != 0;
        const bool isPlayerModifiable = iff.read_uint8() != 0;
        const bool isAppearanceRelated = iff.read_uint8() != 0;
        const std::string hardpointName = iff.read_string();
        const uint16_t combatBone = iff.read_uint16();
        const bool observeWithParent = iff.read_uint8() != 0;
        const bool exposeWithParent = iff.read_uint8() != 0;

        Slot *slot = new Slot(slotName.c_str(), isPlayerModifiable, isAppearanceRelated,
                              loadHardpointNameData ? hardpointName.c_str() : "", combatBone, observeWithParent, exposeWithParent);
        s_slots.push_back(slot);

        if (canAcceptAnyItem)
            s_slotsThatHoldAnything.push_back(slotName);

        // one multimap entry per set bone bit
        for (uint16_t mask = 0x8000; mask != 0; mask = static_cast<uint16_t>(mask >> 1))
            if (combatBone & mask)
                s_slotsSortedByBone.insert(std::make_pair(static_cast<uint32_t>(combatBone & mask), slot));
    }
    iff.exitChunk();
    iff.exitForm();

    std::sort(s_slots.begin(), s_slots.end(), LessSlotName());
}

void SlotIdManager::remove()
{
    s_slotsThatHoldAnything.clear();
    s_slotsThatHoldAnything.shrink_to_fit();
    s_slotsSortedByBone.clear();
    for (size_t i = 0; i < s_slots.size(); ++i)
        delete s_slots[i];
    s_slots.clear();
    s_slots.shrink_to_fit();
    s_installed = false;
    ++s_generation;   // the caches of the fast alter paths start again
}

SlotId SlotIdManager::findSlotId(const CrcName &slotName)
{
    // equal_range over the CRC-ordered vector; the first element of the range is used
    size_t lo = 0, count = s_slots.size();
    while (count > 0)
    {
        const size_t half = count >> 1;
        if (s_slots[lo + half]->getSlotName() < slotName)
        {
            lo += half + 1;
            count -= half + 1;
        }
        else
            count = half;
    }
    if (lo < s_slots.size() && !(slotName < s_slots[lo]->getSlotName()))
        return SlotId(static_cast<int>(lo));
    return SlotId::invalid;
}

SlotId SlotIdManager::findSlotId(const std::string &slotName)
{
    return findSlotId(CrcName(slotName.c_str(), true));
}

void SlotIdManager::findSlotIdsForCombatBone(uint32_t bone, std::vector<SlotId> &slots)
{
    typedef std::multimap<uint32_t, Slot *>::const_iterator It;
    for (It i = s_slotsSortedByBone.lower_bound(bone); i != s_slotsSortedByBone.upper_bound(bone); ++i)
        slots.push_back(findSlotId(i->second->getSlotName()));
}

const CrcName &SlotIdManager::getSlotName(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "getSlotName");
    return s ? s->getSlotName() : s_emptyName;
}

bool SlotIdManager::isSlotPlayerModifiable(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "isSlotPlayerModifiable");
    return s ? s->isPlayerModifiable() : false;
}

bool SlotIdManager::isSlotAppearanceRelated(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "isSlotAppearanceRelated");
    return s ? s->isAppearanceRelated() : false;
}

const CrcName &SlotIdManager::getSlotHardpointName(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "getSlotHardpointName");
    return s ? s->getHardpointName() : s_emptyName;
}

bool SlotIdManager::getSlotObserveWithParent(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "getSlotObserveWithParent");
    return s ? s->getObserveWithParent() : false;
}

bool SlotIdManager::getSlotExposeWithParent(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "getSlotExposeWithParent");
    return s ? s->getExposeWithParent() : false;
}

uint16_t SlotIdManager::getSlotCombatBone(const SlotId &slotId)
{
    const Slot *s = slotFor(slotId, "getSlotCombatBone");
    return s ? s->getCombatBone() : 0;
}

int SlotIdManager::getSlotCount() { return static_cast<int>(s_slots.size()); }

SlotId SlotIdManager::getSlotIdByIndex(int index)
{
    if (index < 0 || index >= getSlotCount())
        UtilityDiag::fatal("SlotIdManager::getSlotIdByIndex: index %d out of range [0,%d)", index, getSlotCount());
    return SlotId(index);
}

const SlotIdManager::AnythingSlotVector &SlotIdManager::getSlotsThatHoldAnything() { return s_slotsThatHoldAnything; }

// ---- [ClientImprovements] fastAlters (new code; see the header) ----

unsigned SlotIdManager::getGeneration() { return s_generation; }

SlotId SlotIdManager::findSlotIdCached(const char *slotName)
{
    for (unsigned i = 0; i < kNameCacheSize; ++i)
    {
        const NameCacheEntry &entry = s_nameCache[i];
        if (entry.generation == s_generation && entry.name.compare(slotName) == 0)
            return entry.id;
    }
    const SlotId id = findSlotId(std::string(slotName));
    NameCacheEntry &entry = s_nameCache[s_nameCacheNext];
    s_nameCacheNext = (s_nameCacheNext + 1) % kNameCacheSize;
    entry.name = slotName;
    entry.id = id;
    entry.generation = s_generation;
    return id;
}

bool SlotIdManager::getSlotExposeWithParentFast(const SlotId &slotId)
{
    if (slotId == SlotId::invalid)
        return false;                                          // slotFor's answer for the invalid id
    if (s_exposeFlagsGeneration != s_generation || s_exposeFlags.size() != s_slots.size())
    {
        s_exposeFlags.resize(s_slots.size());
        for (size_t i = 0; i < s_slots.size(); ++i)
            s_exposeFlags[i] = s_slots[i]->getExposeWithParent() ? 1 : 0;
        s_exposeFlagsGeneration = s_generation;
    }
    const int index = slotId.getSlotId();
    if (index < 0 || index >= static_cast<int>(s_exposeFlags.size()))
        return getSlotExposeWithParent(slotId);                // out of range: the slow path reports the fatal
    return s_exposeFlags[static_cast<size_t>(index)] != 0;
}
