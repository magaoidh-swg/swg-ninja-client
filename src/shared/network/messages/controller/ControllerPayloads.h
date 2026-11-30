// ControllerPayloads.h -- the ObjController ("MessageQueue*") payload classes that ObjControllerMessages.h does not cover.
//
// Wire primitives and the visit() mechanism: see ControllerPayloadVisitor.h.
#ifndef SWG_CONTROLLER_PAYLOADS_H
#define SWG_CONTROLLER_PAYLOADS_H

#include "ControllerPayloadVisitor.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// ---- shared sub-structures --------------------------------------------------------------------------------------------
// StringId as packed: std::string table, u32 text index, std::string text.
// Known difference (in-memory only): the original's get reads table, index and text and then calls setTable,
// setText (both clear the index at +0x18) and setTextIndex(0), so an unpacked StringId
// always has index 0. The wire index is kept here so messages re-pack byte for byte; isEmptyAfterGet() is isEmpty() of the object the
// original's get produces.
struct ControllerStringId
{
    std::string table;
    uint32_t textIndex = 0;
    std::string text;
    // true when the table is empty or (text empty and index 0)
    bool isEmpty() const { return table.empty() || (text.empty() && textIndex == 0); }
    bool isEmptyAfterGet() const { return table.empty() || text.empty(); }
    template <class V>
    void visit(V &v)
    {
        v(table);
        v(textIndex);
        v(text);
    }
};

// One of the three participants of a ProsePackage: NetworkId, StringId, Unicode::String.
struct ControllerProseTarget
{
    int64_t id = 0;
    ControllerStringId stringId;
    std::u16string text;
    template <class V>
    void visit(V &v)
    {
        v(id);
        v(stringId);
        v(text);
    }
};

// ProsePackage: StringId, actor, target, other, u32 digit (integer), u32 digit (float bits), u8 complex-grammar flag.
struct ControllerProsePackage
{
    ControllerStringId stringId;
    ControllerProseTarget actor, target, other;
    uint32_t digitInteger = 0;
    uint32_t digitFloatBits = 0;
    uint8_t complexGrammar = 0;
    template <class V>
    void visit(V &v)
    {
        v(stringId);
        v(actor);
        v(target);
        v(other);
        v(digitInteger);
        v(digitFloatBits);
        v(complexGrammar);
    }
};

// ---- combat ----------------------------------------------------------------------------------------------------------------
// MessageQueueCombatAction  id 0xCC.
// client does not.)
struct CombatActionData : ControllerPayload<CombatActionData>
{
    static constexpr int32_t kDefaultId = 0xCC;
    using ControllerPayload::ControllerPayload;
    struct Defender
    {
        int64_t id = 0;
        uint8_t endPosture = 0, defense = 0, clientEffectId = 0;
        template <class V>
        void visit(V &v)
        {
            v(id);
            v(endPosture);
            v(defense);
            v(clientEffectId);
        }
    };
    uint32_t actionId = 0;
    int64_t attacker = 0, weapon = 0;
    uint8_t endPosture = 0, trailBits = 0, clientEffectId = 0;
    std::vector<Defender> defenders; // u16 count
    template <class V>
    void visit(V &v)
    {
        v(actionId);
        v(attacker);
        v(weapon);
        v(endPosture);
        v(trailBits);
        v(clientEffectId);
        v.template list<uint16_t>(defenders);
    }
};

// MessageQueueCombatDamage  id 0xCD.
struct CombatDamageData : ControllerPayload<CombatDamageData>
{
    static constexpr int32_t kDefaultId = 0xCD;
    using ControllerPayload::ControllerPayload;
    struct Entry
    {
        uint32_t first = 0, second = 0;
        template <class V>
        void visit(V &v)
        {
            v(first);
            v(second);
        }
    };
    uint16_t type = 0;
    int64_t object = 0;
    std::vector<Entry> entries; // u16 count
    template <class V>
    void visit(V &v)
    {
        v(type);
        v(object);
        v.template list<uint16_t>(entries);
    }
};

// MessageQueueCombatSpam  id 0x134. The Unicode message is on the wire only while the
// StringId is empty.
// Pack and unpack are NOT symmetric: the pack tests isEmpty() on the object's StringId (wire index included), the unpack tests it on the
// StringId its get produced, whose index is always 0 (see ControllerStringId). With a non-empty table, an empty text and a
// non-zero index the original packs no Unicode message but its unpack reads one. Reproduced on read; in that case the index is then 0
// as in the original's object, so a re-pack writes the message that was read.
struct CombatSpamData : ControllerPayload<CombatSpamData>
{
    static constexpr int32_t kDefaultId = 0x134;
    using ControllerPayload::ControllerPayload;
    int64_t attacker = 0, defender = 0, weapon = 0;
    uint32_t damage = 0;
    ControllerStringId stringId;
    uint8_t flags = 0;
    std::u16string text;
    // Core3 always writes the Unicode message after the flags byte, also when the StringId is non-empty (the stand/sit "cbt_spam" lines: an
    // empty Unicode, u32 0). The original's unpack stops after the flags byte then (observed with /stand: 4 unread bytes). Kept verbatim
    // so captured messages re-pack byte for byte (as DraftSlotsQueryResponseData::trailer).
    std::vector<uint8_t> trailer;
    template <class V>
    void visit(V &v)
    {
        v(attacker);
        v(defender);
        v(weapon);
        v(damage);
        v(stringId);
        v(flags);
        bool textOnWire = stringId.isEmpty();
        if constexpr (V::reading)
        {
            textOnWire = stringId.isEmptyAfterGet(); // U: on the StringId with index 0
            if (textOnWire && !stringId.isEmpty())
                stringId.textIndex = 0; // only where the wire index would change pack's decision; elsewhere it stays for byte-exact re-packing
        }
        if (textOnWire)
            v(text);
        v.rest(trailer);
    }
};

// MessageQueueOpponentInfo  id 0xE3
struct OpponentInfoData : ControllerPayload<OpponentInfoData>
{
    static constexpr int32_t kDefaultId = 0xE3;
    using ControllerPayload::ControllerPayload;
    int64_t opponent = 0;
    uint16_t health = 0, action = 0, mind = 0;
    template <class V>
    void visit(V &v)
    {
        v(opponent);
        v(health);
        v(action);
        v(mind);
    }
};

// ---- NPC conversation --------------------------------------------------------------------------------------------------------
// MessageQueueStartNpcConversation  id 0xDD
struct StartNpcConversationData : ControllerPayload<StartNpcConversationData>
{
    static constexpr int32_t kDefaultId = 0xDD;
    using ControllerPayload::ControllerPayload;
    int64_t npc = 0;
    uint8_t flag = 0;
    std::string text;
    uint32_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(npc);
        v(flag);
        v(text);
        v(value);
    }
};

// MessageQueueNpcConversationMessage  id 0xDF
struct NpcConversationMessageData : ControllerPayload<NpcConversationMessageData>
{
    static constexpr int32_t kDefaultId = 0xDF;
    using ControllerPayload::ControllerPayload;
    std::u16string message;
    template <class V>
    void visit(V &v)
    {
        v(message);
    }
};

// MessageQueueStringList  id 0xE0 (CM_npcConversationResponses): u8 count + Unicode::String each
struct NpcConversationResponsesData : ControllerPayload<NpcConversationResponsesData>
{
    static constexpr int32_t kDefaultId = 0xE0;
    using ControllerPayload::ControllerPayload;
    std::vector<std::u16string> responses;
    template <class V>
    void visit(V &v)
    {
        v.template list<uint8_t>(responses);
    }
};

// MessageQueueNetworkId / MessageQueueStopNpcConversation (payload = one NetworkId): ids 0xDE 0xE5-0xE9 0x114 0x11C 0x127 0x142 0x153 0x159 0x412 0x413 0x41C 0x436
// 0x437 0x43C 0x43D 0x43E (A / the MessageQueueGenericValueType<NetworkId> pack; same bytes).
// Id 0x126 (TargetUpdate) is TargetUpdateData in ObjControllerMessages.h.
struct NetworkIdData : ControllerPayload<NetworkIdData>
{
    static constexpr int32_t kDefaultId = 0xDE;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
    }
};

// MessageQueueNetworkIdPair  ids 0xEB 0xEC
struct NetworkIdPairData : ControllerPayload<NetworkIdPairData>
{
    static constexpr int32_t kDefaultId = 0xEB;
    using ControllerPayload::ControllerPayload;
    int64_t first = 0, second = 0;
    template <class V>
    void visit(V &v)
    {
        v(first);
        v(second);
    }
};

// ---- harvesters ------------------------------------------------------------------------------------------------------------
// MessageQueueHarvesterResourceData  id 0xEA
struct HarvesterResourceDataData : ControllerPayload<HarvesterResourceDataData>
{
    static constexpr int32_t kDefaultId = 0xEA;
    using ControllerPayload::ControllerPayload;
    struct Resource
    {
        int64_t resourceId = 0;
        std::string name, resourceClass;
        uint8_t flag = 0;
        template <class V>
        void visit(V &v)
        {
            v(resourceId);
            v(name);
            v(resourceClass);
            v(flag);
        }
    };
    int64_t harvester = 0;
    std::vector<Resource> resources; // u32 count
    template <class V>
    void visit(V &v)
    {
        v(harvester);
        v.template list<uint32_t>(resources);
    }
};

// MessageQueueResourceEmptyHopper  id 0xED
struct ResourceEmptyHopperData : ControllerPayload<ResourceEmptyHopperData>
{
    static constexpr int32_t kDefaultId = 0xED;
    using ControllerPayload::ControllerPayload;
    // the ctor stores the player's id at +8 and the harvester at +0x10 (the names were swapped before; the wire order is unchanged)
    int64_t player = 0, harvester = 0, resource = 0;
    uint32_t quantity = 0;
    uint8_t discard = 0, sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(player);
        v(harvester);
        v(resource);
        v(quantity);
        v(discard);
        v(sequence);
    }
};

// ---- generic crafting / mission responses -------------------------------------------------------------------------------------
// MessageQueueGenericResponse  ids 0xEE 0x10D
struct GenericResponseData : ControllerPayload<GenericResponseData>
{
    static constexpr int32_t kDefaultId = 0xEE;
    using ControllerPayload::ControllerPayload;
    uint32_t request = 0;
    uint8_t success = 0, sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(request);
        v(success);
        v(sequence);
    }
};

// MessageQueueGenericIntResponse  ids 0x10C 0x113 0x1BE
struct GenericIntResponseData : ControllerPayload<GenericIntResponseData>
{
    static constexpr int32_t kDefaultId = 0x10C;
    using ControllerPayload::ControllerPayload;
    uint32_t request = 0, value = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(request);
        v(value);
        v(sequence);
    }
};

// MessageQueueGeneric (one byte, the sequence id)  ids 0x109 0x10A 0x10B 0x110 0x111
struct GenericByteData : ControllerPayload<GenericByteData>
{
    static constexpr int32_t kDefaultId = 0x109;
    using ControllerPayload::ControllerPayload;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(sequence);
    }
};

// ---- missions ----------------------------------------------------------------------------------------------------------------
// MessageQueueMissionListRequest  id 0xF5
struct MissionListRequestData : ControllerPayload<MissionListRequestData>
{
    static constexpr int32_t kDefaultId = 0xF5;
    using ControllerPayload::ControllerPayload;
    uint8_t byte0 = 0, byte1 = 0;
    int64_t terminal = 0;
    template <class V>
    void visit(V &v)
    {
        v(byte0);
        v(byte1);
        v(terminal);
    }
};

// MessageQueueMissionListResponse  id 0xF6; an entry is 0xA8 bytes in memory
struct MissionListResponseData : ControllerPayload<MissionListResponseData>
{
    static constexpr int32_t kDefaultId = 0xF6;
    using ControllerPayload::ControllerPayload;
    struct Entry
    {
        uint32_t missionIndex = 0;
        std::u16string title, description;
        ControllerStringId type;
        uint32_t level = 0;
        std::string planet;
        std::u16string location;
        int64_t creator = 0;
        std::u16string creatorName;
        uint32_t reward = 0;
        std::string spawnType;
        std::u16string npcName;
        ControllerStringId difficulty;
        template <class V>
        void visit(V &v)
        {
            v(missionIndex);
            v(title);
            v(description);
            v(type);
            v(level);
            v(planet);
            v(location);
            v(creator);
            v(creatorName);
            v(reward);
            v(spawnType);
            v(npcName);
            v(difficulty);
        }
    };
    uint8_t byte0 = 0, byte1 = 0;
    std::vector<Entry> entries; // u32 count
    template <class V>
    void visit(V &v)
    {
        v(byte0);
        v(byte1);
        v.template list<uint32_t>(entries);
    }
};

// MessageQueueMissionDetailsRequest  id 0xF7
struct MissionDetailsRequestData : ControllerPayload<MissionDetailsRequestData>
{
    static constexpr int32_t kDefaultId = 0xF7;
    using ControllerPayload::ControllerPayload;
    int64_t mission = 0, terminal = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(mission);
        v(terminal);
        v(sequence);
    }
};

// A block of mission text/location (0x4C bytes in memory).
struct MissionTextBlock
{
    std::u16string name;
    ControllerStringId stringId;
    std::string planet;
    uint32_t value0 = 0, value1 = 0, value2 = 0;
    std::string tail;
    template <class V>
    void visit(V &v)
    {
        v(name);
        v(stringId);
        v(planet);
        v(value0);
        v(value1);
        v(value2);
        v(tail);
    }
};

// MessageQueueMissionDetailsResponse  id 0xF8
struct MissionDetailsResponseData : ControllerPayload<MissionDetailsResponseData>
{
    static constexpr int32_t kDefaultId = 0xF8;
    using ControllerPayload::ControllerPayload;
    uint8_t sequence = 0;
    std::string missionName;
    int64_t creator = 0;
    MissionTextBlock block0, block1, block2, block3;
    uint32_t values[5] = {0, 0, 0, 0, 0};
    std::string description;
    uint32_t value5 = 0;
    uint8_t flag0 = 0, flag1 = 0;
    MissionTextBlock block4;
    std::string tail;
    uint8_t flag2 = 0;
    template <class V>
    void visit(V &v)
    {
        v(sequence);
        v(missionName);
        v(creator);
        v(block0);
        v(block1);
        v(block2);
        v(block3);
        for (uint32_t &x : values)
            v(x);
        v(description);
        v(value5);
        v(flag0);
        v(flag1);
        v(block4);
        v(tail);
        v(flag2);
    }
};

// MessageQueueMissionGenericRequest  ids 0xF9 0xFB
struct MissionGenericRequestData : ControllerPayload<MissionGenericRequestData>
{
    static constexpr int32_t kDefaultId = 0xF9;
    using ControllerPayload::ControllerPayload;
    int64_t mission = 0, terminal = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(mission);
        v(terminal);
        v(sequence);
    }
};

// MessageQueueMissionGenericResponse  ids 0xFA 0xFC 0x100
struct MissionGenericResponseData : ControllerPayload<MissionGenericResponseData>
{
    static constexpr int32_t kDefaultId = 0xFA;
    using ControllerPayload::ControllerPayload;
    int64_t mission = 0;
    uint8_t success = 0, sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(mission);
        v(success);
        v(sequence);
    }
};

// MessageQueueMissionCreateRequest  id 0xFF
struct MissionCreateRequestData : ControllerPayload<MissionCreateRequestData>
{
    static constexpr int32_t kDefaultId = 0xFF;
    using ControllerPayload::ControllerPayload;
    uint8_t sequence = 0;
    uint8_t type = 0;
    int64_t object0 = 0, object1 = 0, object2 = 0;
    uint32_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(sequence);
        v(type);
        v(object0);
        v(object1);
        v(object2);
        v(value);
    }
};

// ---- crafting ----------------------------------------------------------------------------------------------------------------
// MessageQueueDraftSchematics  id 0x102
struct DraftSchematicsData : ControllerPayload<DraftSchematicsData>
{
    static constexpr int32_t kDefaultId = 0x102;
    using ControllerPayload::ControllerPayload;
    struct Schematic
    {
        uint32_t serverCrc = 0, sharedCrc = 0, category = 0;
        template <class V>
        void visit(V &v)
        {
            v(serverCrc);
            v(sharedCrc);
            v(category);
        }
    };
    int64_t tool = 0, station = 0;
    std::vector<Schematic> schematics; // u32 count
    template <class V>
    void visit(V &v)
    {
        v(tool);
        v(station);
        v.template list<uint32_t>(schematics);
    }
};

// One draft-schematic slot (option, unpack). The resource string is on the wire only if
// some option has type 1 or 2.
struct DraftSlotEntry
{
    struct Option
    {
        ControllerStringId name;
        std::u16string text;
        uint8_t type = 0;
        uint32_t value = 0;
        template <class V>
        void visit(V &v)
        {
            v(name);
            v(text);
            v(type);
            v(value);
        }
    };
    ControllerStringId name;
    uint8_t flag = 0;
    std::vector<Option> options; // u32 count
    std::string resource;
    bool resourceOnWire() const
    {
        for (const Option &o : options)
            if (o.type == 1 || o.type == 2)
                return true;
        return false;
    }
    template <class V>
    void visit(V &v)
    {
        v(name);
        v(flag);
        v.template list<uint32_t>(options);
        if (resourceOnWire())
            v(resource);
    }
};

// The original slot-list unpackers (DraftSlots, DraftSlotsQueryResponse) read every slot into ONE reused
// temporary and copy it into the list; the temporary's options are cleared after each copy but its resource string
// (+0x2C) is only assigned when the slot has a type 1/2 option. A slot without the resource on the wire therefore carries the
// resource of the last slot that had one. Reproduced here after the list has been read; packing is unaffected (the resource is
// only written when resourceOnWire()).
inline void carryDraftSlotResources(std::vector<DraftSlotEntry> &slots)
{
    for (size_t i = 1; i < slots.size(); ++i)
        if (!slots[i].resourceOnWire())
            slots[i].resource = slots[i - 1].resource;
}

// MessageQueueDraftSlots  id 0x103
struct DraftSlotsData : ControllerPayload<DraftSlotsData>
{
    static constexpr int32_t kDefaultId = 0x103;
    using ControllerPayload::ControllerPayload;
    int64_t tool = 0, manufactureSchematic = 0, prototype = 0;
    uint32_t volume = 0;
    uint8_t canManufacture = 0;
    std::vector<DraftSlotEntry> slots; // u32 count
    template <class V>
    void visit(V &v)
    {
        v(tool);
        v(manufactureSchematic);
        v(prototype);
        v(volume);
        v(canManufacture);
        v.template list<uint32_t>(slots);
        if constexpr (V::reading)
            carryDraftSlotResources(slots);
    }
};

// MessageQueueDraftSlotsQueryResponse  id 0x1BF
struct DraftSlotsQueryResponseData : ControllerPayload<DraftSlotsQueryResponseData>
{
    static constexpr int32_t kDefaultId = 0x1BF;
    using ControllerPayload::ControllerPayload;
    uint32_t serverCrc = 0, sharedCrc = 0;
    uint32_t volume = 0;
    uint32_t value = 0;
    uint8_t canManufacture = 0;
    std::vector<DraftSlotEntry> slots; // u32 count
    // Core3 appends insertShort(0) after the slot list (DraftSchematicImplementation::insertIngredients); the original's unpack stops
    // after the last slot. Kept verbatim so captured messages re-pack byte for byte.
    std::vector<uint8_t> trailer;
    template <class V>
    void visit(V &v)
    {
        v(serverCrc);
        v(sharedCrc);
        v(volume);
        v(value);
        v(canManufacture);
        v.template list<uint32_t>(slots);
        if constexpr (V::reading)
            carryDraftSlotResources(slots);
        v.rest(trailer);
    }
};

// MessageQueueCraftIngredients  id 0x105
struct CraftIngredientsData : ControllerPayload<CraftIngredientsData>
{
    static constexpr int32_t kDefaultId = 0x105;
    using ControllerPayload::ControllerPayload;
    struct Ingredient
    {
        std::u16string name;
        uint8_t type = 0;
        uint32_t quantity = 0;
        template <class V>
        void visit(V &v)
        {
            v(name);
            v(type);
            v(quantity);
        }
    };
    std::vector<Ingredient> ingredients; // u32 count
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(ingredients);
    }
};

// MessageQueueCraftExperiment  id 0x106
struct CraftExperimentData : ControllerPayload<CraftExperimentData>
{
    static constexpr int32_t kDefaultId = 0x106;
    using ControllerPayload::ControllerPayload;
    struct Attribute
    {
        uint32_t attribute = 0, points = 0;
        template <class V>
        void visit(V &v)
        {
            v(attribute);
            v(points);
        }
    };
    uint8_t sequence = 0;
    std::vector<Attribute> attributes; // u32 count
    template <class V>
    void visit(V &v)
    {
        v(sequence);
        v.template list<uint32_t>(attributes);
    }
};

// MessageQueueCraftFillSlot  id 0x107
struct CraftFillSlotData : ControllerPayload<CraftFillSlotData>
{
    static constexpr int32_t kDefaultId = 0x107;
    using ControllerPayload::ControllerPayload;
    int64_t ingredient = 0;
    uint32_t slot = 0, option = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(ingredient);
        v(slot);
        v(option);
        v(sequence);
    }
};

// MessageQueueCraftEmptySlot  id 0x108
struct CraftEmptySlotData : ControllerPayload<CraftEmptySlotData>
{
    static constexpr int32_t kDefaultId = 0x108;
    using ControllerPayload::ControllerPayload;
    uint32_t slot = 0;
    int64_t container = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(slot);
        v(container);
        v(sequence);
    }
};

// MessageQueueCraftSelectSchematic  id 0x10E
struct CraftSelectSchematicData : ControllerPayload<CraftSelectSchematicData>
{
    static constexpr int32_t kDefaultId = 0x10E;
    using ControllerPayload::ControllerPayload;
    uint32_t schematicIndex = 0;
    template <class V>
    void visit(V &v)
    {
        v(schematicIndex);
    }
};

// MessageQueueCraftRequestSession  id 0x10F
struct CraftRequestSessionData : ControllerPayload<CraftRequestSessionData>
{
    static constexpr int32_t kDefaultId = 0x10F;
    using ControllerPayload::ControllerPayload;
    int64_t tool = 0;
    uint8_t sequence = 0;
    template <class V>
    void visit(V &v)
    {
        v(tool);
        v(sequence);
    }
};

// MessageQueueCraftCustomization  id 0x15A
struct CraftCustomizationData : ControllerPayload<CraftCustomizationData>
{
    static constexpr int32_t kDefaultId = 0x15A;
    using ControllerPayload::ControllerPayload;
    struct Property
    {
        uint32_t index = 0, value = 0;
        template <class V>
        void visit(V &v)
        {
            v(index);
            v(value);
        }
    };
    std::u16string name;
    uint8_t flag = 0;
    uint32_t appearanceIndex = 0;
    std::vector<Property> properties; // u8 count
    template <class V>
    void visit(V &v)
    {
        v(name);
        v(flag);
        v(appearanceIndex);
        uint8_t count = static_cast<uint8_t>(properties.size());
        v(count);
        if constexpr (V::reading)
        {
            // U sign-extends the count byte (movsx) and loops while index < count: a count byte of
            // 0x80..0xFF reads no properties (the bytes that follow stay unread).
            const int n = static_cast<int8_t>(count);
            properties.assign(n > 0 ? static_cast<size_t>(n) : 0u, Property());
        }
        for (Property &p : properties)
            v(p);
    }
};

// ---- trade, commands, world --------------------------------------------------------------------------------------------------
// MessageQueueSecureTrade  id 0x115
struct SecureTradeData : ControllerPayload<SecureTradeData>
{
    static constexpr int32_t kDefaultId = 0x115;
    using ControllerPayload::ControllerPayload;
    uint32_t tradeMessage = 0;
    int64_t initiator = 0, recipient = 0;
    template <class V>
    void visit(V &v)
    {
        v(tradeMessage);
        v(initiator);
        v(recipient);
    }
};

// MessageQueueCommandQueueRemove  id 0x117
struct CommandQueueRemoveData : ControllerPayload<CommandQueueRemoveData>
{
    static constexpr int32_t kDefaultId = 0x117;
    using ControllerPayload::ControllerPayload;
    uint32_t sequenceId = 0;
    float timer = 0;
    uint32_t flags = 0, state = 0;
    template <class V>
    void visit(V &v)
    {
        v(sequenceId);
        v(timer);
        v(flags);
        v(state);
    }
};

// MessageQueueNetworkIdAndTransform  id 0x12D
struct NetworkIdAndTransformData : ControllerPayload<NetworkIdAndTransformData>
{
    static constexpr int32_t kDefaultId = 0x12D;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    NetTransform transform;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(transform);
        if constexpr (V::reading)
        {
            // U: if any quaternion component is NaN (_isnan on the value widened to double) the rotation
            // becomes the identity (w 1, x y z 0) before it is converted to the Transform; the position is kept.
            NetQuaternion &q = transform.rotation;
            if (std::isnan(q.w) || std::isnan(q.x) || std::isnan(q.y) || std::isnan(q.z))
            {
                q.w = 1.0f;
                q.x = q.y = q.z = 0.0f;
            }
        }
    }
};

// MessageQueueSitOnObject  id 0x13B
struct SitOnObjectData : ControllerPayload<SitOnObjectData>
{
    static constexpr int32_t kDefaultId = 0x13B;
    using ControllerPayload::ControllerPayload;
    int64_t chair = 0;
    float x = 0, y = 0, z = 0;
    template <class V>
    void visit(V &v)
    {
        v(chair);
        v(x);
        v(y);
        v(z);
    }
};

// ---- MessageQueueGenericValueType<T> instantiations (pack = dynamic_cast then put of the value) -----------------------------
// ids 0x149 0x14A: pair<int,int>
struct GenericIntPairData : ControllerPayload<GenericIntPairData>
{
    static constexpr int32_t kDefaultId = 0x149;
    using ControllerPayload::ControllerPayload;
    int32_t first = 0, second = 0;
    template <class V>
    void visit(V &v)
    {
        v(first);
        v(second);
    }
};
// ids 0x14B 0x14F 0x150: pair<int,float>
struct GenericIntFloatData : ControllerPayload<GenericIntFloatData>
{
    static constexpr int32_t kDefaultId = 0x14B;
    using ControllerPayload::ControllerPayload;
    int32_t first = 0;
    float second = 0;
    template <class V>
    void visit(V &v)
    {
        v(first);
        v(second);
    }
};
// id 0x14C: pair<NetworkId,pair<int,float>>
struct GenericNetworkIdIntFloatData : ControllerPayload<GenericNetworkIdIntFloatData>
{
    static constexpr int32_t kDefaultId = 0x14C;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    int32_t first = 0;
    float second = 0;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(first);
        v(second);
    }
};
// ids 0x14D 0x154 0x157 0x166 0x3FA: int
struct GenericIntData : ControllerPayload<GenericIntData>
{
    static constexpr int32_t kDefaultId = 0x14D;
    using ControllerPayload::ControllerPayload;
    int32_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(value);
    }
};
// id 0x14E: pair<NetworkId,pair<int,pair<float,int>>>
struct GenericNetworkIdIntFloatIntData : ControllerPayload<GenericNetworkIdIntFloatIntData>
{
    static constexpr int32_t kDefaultId = 0x14E;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    int32_t first = 0;
    float second = 0;
    int32_t third = 0;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(first);
        v(second);
        v(third);
    }
};
// id 0x151: char; ids 0x152 0x155 0x156 0x1C2: bool -- both one byte
struct GenericByteValueData : ControllerPayload<GenericByteValueData>
{
    static constexpr int32_t kDefaultId = 0x151;
    using ControllerPayload::ControllerPayload;
    uint8_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(value);
    }
};
// id 0x158: pair<NetworkId,unsigned long>
struct GenericNetworkIdUIntData : ControllerPayload<GenericNetworkIdUIntData>
{
    static constexpr int32_t kDefaultId = 0x158;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    uint32_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(value);
    }
};
// id 0x167: pair<unsigned long,unsigned long>
struct GenericUIntPairData : ControllerPayload<GenericUIntPairData>
{
    static constexpr int32_t kDefaultId = 0x167;
    using ControllerPayload::ControllerPayload;
    uint32_t first = 0, second = 0;
    template <class V>
    void visit(V &v)
    {
        v(first);
        v(second);
    }
};

// ---- misc (NPC chat forwarding, character matching, starting locations, resources) --------------------------------------------
// id 0x165 (CM_forwardNpcConversationMessage): StringId, ProsePackage, Unicode::String
struct ForwardNpcConversationData : ControllerPayload<ForwardNpcConversationData>
{
    static constexpr int32_t kDefaultId = 0x165;
    using ControllerPayload::ControllerPayload;
    ControllerStringId stringId;
    ControllerProsePackage prose;
    std::u16string text;
    template <class V>
    void visit(V &v)
    {
        v(stringId);
        v(prose);
        v(text);
    }
};

// id 0x1E7 (MessageQueueGenericValueType<vector<MatchMakingCharacterResult>>). The element's first
// field is the 128-bit MatchMakingId bitset (the original packs it bit by bit into words, so `values` always holds 4 words when the original
// writes it); the strings are the element members at +0x1C, +0x28, +0x38, +0x44 and the Unicode name is at +0x10, the u32 at +0x34.
struct MatchMakingCharacterResultsData : ControllerPayload<MatchMakingCharacterResultsData>
{
    static constexpr int32_t kDefaultId = 0x1E7;
    using ControllerPayload::ControllerPayload;
    struct Result
    {
        std::vector<int32_t> values; // u32 count + u32 each
        std::u16string name;
        uint32_t value = 0;
        std::string text0, text1, text2, text3;
        template <class V>
        void visit(V &v)
        {
            v.template list<uint32_t>(values);
            v(name);
            v(value);
            v(text0);
            v(text1);
            v(text2);
            v(text3);
        }
    };
    std::vector<Result> results; // u32 count
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(results);
    }
};

// id 0x1FC (vector<pair<StartingLocationData,bool>>: element + u8)
struct StartingLocationsData : ControllerPayload<StartingLocationsData>
{
    static constexpr int32_t kDefaultId = 0x1FC;
    using ControllerPayload::ControllerPayload;
    struct Location
    {
        std::string name, planet;
        uint32_t value0 = 0, value1 = 0;
        std::string text0, text1, text2;
        uint8_t available = 0;
        template <class V>
        void visit(V &v)
        {
            v(name);
            v(planet);
            v(value0);
            v(value1);
            v(text0);
            v(text1);
            v(text2);
            v(available);
        }
    };
    std::vector<Location> locations; // u32 count
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(locations);
    }
};

// id 0x1FD: std::string, u8
struct StartingLocationSelectionResultData : ControllerPayload<StartingLocationSelectionResultData>
{
    static constexpr int32_t kDefaultId = 0x1FD;
    using ControllerPayload::ControllerPayload;
    std::string name;
    uint8_t success = 0;
    template <class V>
    void visit(V &v)
    {
        v(name);
        v(success);
    }
};

// MessageQueueResourceWeights  id 0x207. Each weight byte is (attribute << 4) ^ (weight & 0xF).
// Known difference (in-memory only, wire identical): the original's unpack adds each weight through a helper (resize the outer vector to
// group index + 1, then push_back), so the original object holds only up to the last NON-EMPTY group; trailing empty groups that are
// on the wire are kept here (as their count byte) so captured messages re-pack byte for byte.
struct ResourceWeightsData : ControllerPayload<ResourceWeightsData>
{
    static constexpr int32_t kDefaultId = 0x207;
    using ControllerPayload::ControllerPayload;
    struct Weight
    {
        uint8_t attribute = 0, weight = 0; // 4-bit values
    };
    uint32_t schematicCrc = 0, value = 0;
    std::vector<std::vector<Weight>> assemblyWeights;    // u8 count, each u8 count + packed bytes
    std::vector<std::vector<Weight>> resourceMaxWeights; // same layout
    template <class V>
    void visit(V &v)
    {
        v(schematicCrc);
        v(value);
        group(v, assemblyWeights);
        group(v, resourceMaxWeights);
    }

private:
    template <class V>
    static void group(V &v, std::vector<std::vector<Weight>> &groups)
    {
        uint8_t groupCount = static_cast<uint8_t>(groups.size());
        v(groupCount);
        if (V::reading)
            groups.assign(groupCount, std::vector<Weight>());
        for (std::vector<Weight> &g : groups)
        {
            uint8_t n = static_cast<uint8_t>(g.size());
            v(n);
            if (V::reading)
                g.assign(n, Weight());
            for (Weight &w : g)
            {
                uint8_t packed = static_cast<uint8_t>((w.weight & 0xF) ^ (w.attribute << 4));
                v(packed);
                if (V::reading)
                {
                    w.attribute = static_cast<uint8_t>(packed >> 4);
                    w.weight = static_cast<uint8_t>(packed & 0xF);
                }
            }
        }
    }
};

// id 0x229 AddBuff: two raw 32-bit values (buff crc, value)
struct AddBuffData : ControllerPayload<AddBuffData>
{
    static constexpr int32_t kDefaultId = 0x229;
    using ControllerPayload::ControllerPayload;
    uint32_t buffCrc = 0;
    uint32_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(buffCrc);
        v(value);
    }
};

// ---- image designer ----------------------------------------------------------------------------------------------------------
// image designer change/cancel  ids 0x238 0x239
// Known difference (in-memory only): the original keeps morph/index parameters in std::map<std::string,int> (+0x58 / +0x64) filled by
// map[key] = value: keys sorted, a repeated key keeps its LAST value. Here the wire order and duplicates
// are kept so messages re-pack byte for byte; look keys up from the back to get the original's value.
struct ImageDesignChangeData : ControllerPayload<ImageDesignChangeData>
{
    static constexpr int32_t kDefaultId = 0x238;
    using ControllerPayload::ControllerPayload;
    int64_t designer = 0, recipient = 0, terminal = 0;
    uint8_t flag0 = 0;
    std::string hairData; // raw bytes with a std::string style length prefix
    std::string customizationData;
    uint32_t value0 = 0, value1 = 0, value2 = 0, value3 = 0;
    uint8_t flag1 = 0;
    uint32_t value4 = 0;
    uint8_t flag2 = 0;
    uint32_t value5 = 0, value6 = 0, value7 = 0, value8 = 0;
    std::vector<std::pair<std::string, int32_t>> morphParameters; // u32 count, string + i32
    std::vector<std::pair<std::string, int32_t>> indexParameters; // u32 count, string + i32
    std::string holoemote;
    template <class V>
    void visit(V &v)
    {
        v(designer);
        v(recipient);
        v(terminal);
        v(flag0);
        v(hairData);
        v(customizationData);
        v(value0);
        v(value1);
        v(value2);
        v(value3);
        v(flag1);
        v(value4);
        v(flag2);
        v(value5);
        v(value6);
        v(value7);
        v(value8);
        v.template list<uint32_t>(morphParameters);
        v.template list<uint32_t>(indexParameters);
        v(holoemote);
    }
};

// id 0x23A
struct ImageDesignStartData : ControllerPayload<ImageDesignStartData>
{
    static constexpr int32_t kDefaultId = 0x23A;
    using ControllerPayload::ControllerPayload;
    int64_t designer = 0, recipient = 0, terminal = 0;
    std::string data;
    template <class V>
    void visit(V &v)
    {
        v(designer);
        v(recipient);
        v(terminal);
        v(data);
    }
};

// ---- ids >= 0x3E8 (space expansion / group / quest; names per GameControllerMessage.def, +1 from 0x432) ---------------------------
// id 0x3F5: NetworkId + 4 raw 32-bit values (MessageQueueGenericValueType<ShipDamageMessage>)
struct ShipDamageMessageData : ControllerPayload<ShipDamageMessageData>
{
    static constexpr int32_t kDefaultId = 0x3F5;
    using ControllerPayload::ControllerPayload;
    int64_t ship = 0;
    uint32_t value0 = 0, value1 = 0, value2 = 0, value3 = 0;
    template <class V>
    void visit(V &v)
    {
        v(ship);
        v(value0);
        v(value1);
        v(value2);
        v(value3);
    }
};

// id 0x3F6: vector<Sphere> (u32 count, 4 floats each)
struct SphereListData : ControllerPayload<SphereListData>
{
    static constexpr int32_t kDefaultId = 0x3F6;
    using ControllerPayload::ControllerPayload;
    struct Sphere
    {
        float x = 0, y = 0, z = 0, radius = 0;
        template <class V>
        void visit(V &v)
        {
            v(x);
            v(y);
            v(z);
            v(radius);
        }
    };
    std::vector<Sphere> spheres;
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(spheres);
    }
};

// id 0x3F8: u16, u8, u32 (lightning hit)
struct LightningHitShipData : ControllerPayload<LightningHitShipData>
{
    static constexpr int32_t kDefaultId = 0x3F8;
    using ControllerPayload::ControllerPayload;
    uint16_t value0 = 0;
    uint8_t value1 = 0;
    uint32_t value2 = 0;
    template <class V>
    void visit(V &v)
    {
        v(value0);
        v(value1);
        v(value2);
    }
};

// id 0x3F9: u32, u8, u32 (environmental hit)
struct EnvironmentHitShipData : ControllerPayload<EnvironmentHitShipData>
{
    static constexpr int32_t kDefaultId = 0x3F9;
    using ControllerPayload::ControllerPayload;
    uint32_t value0 = 0;
    uint8_t value1 = 0;
    uint32_t value2 = 0;
    template <class V>
    void visit(V &v)
    {
        v(value0);
        v(value1);
        v(value2);
    }
};

// MessageQueueUpdateShipOnCollision  id 0x3FD: deltaToMove(3 f32), newVelocity(3 f32), clampedStrengthOfImpact(f32)
struct UpdateShipOnCollisionData : ControllerPayload<UpdateShipOnCollisionData>
{
    static constexpr int32_t kDefaultId = 0x3FD;
    using ControllerPayload::ControllerPayload;
    float deltaToMove[3] = {0, 0, 0};
    float newVelocity[3] = {0, 0, 0};
    float clampedStrengthOfImpact = 0;
    template <class V>
    void visit(V &v)
    {
        for (float &f : deltaToMove)
            v(f);
        for (float &f : newVelocity)
            v(f);
        v(clampedStrengthOfImpact);
    }
};

// ids 0x3FE 0x42D: pair<std::string, Vector>
struct StringAndVectorData : ControllerPayload<StringAndVectorData>
{
    static constexpr int32_t kDefaultId = 0x3FE;
    using ControllerPayload::ControllerPayload;
    std::string text;
    float x = 0, y = 0, z = 0;
    template <class V>
    void visit(V &v)
    {
        v(text);
        v(x);
        v(y);
        v(z);
    }
};

// id 0x401: NetworkId + std::string (uiPlayEffect)
struct NetworkIdAndStringData : ControllerPayload<NetworkIdAndStringData>
{
    static constexpr int32_t kDefaultId = 0x401;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    std::string text;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(text);
    }
};

// id 0x41D: vector<pair<NetworkId, std::string>>
struct NetworkIdStringListData : ControllerPayload<NetworkIdStringListData>
{
    static constexpr int32_t kDefaultId = 0x41D;
    using ControllerPayload::ControllerPayload;
    std::vector<std::pair<int64_t, std::string>> items; // u32 count
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(items);
    }
};

// id 0x432 (ShipHit): six 32-bit floats (two vectors: up, hit location)
struct ShipHitData : ControllerPayload<ShipHitData>
{
    static constexpr int32_t kDefaultId = 0x432;
    using ControllerPayload::ControllerPayload;
    float up[3] = {0, 0, 0};
    float hitLocation[3] = {0, 0, 0};
    template <class V>
    void visit(V &v)
    {
        for (float &f : up)
            v(f);
        for (float &f : hitLocation)
            v(f);
    }
};

// id 0x435 (droid command programming): u32 count + std::string each, u32 count + NetworkId each (x2), NetworkId
struct DroidCommandProgrammingData : ControllerPayload<DroidCommandProgrammingData>
{
    static constexpr int32_t kDefaultId = 0x435;
    using ControllerPayload::ControllerPayload;
    std::vector<std::string> commands;
    std::vector<int64_t> chipsA, chipsB;
    int64_t droid = 0;
    template <class V>
    void visit(V &v)
    {
        v.template list<uint32_t>(commands);
        v.template list<uint32_t>(chipsA);
        v.template list<uint32_t>(chipsB);
        v(droid);
    }
};

// ids 0x438 0x439: NetworkId + u8
struct NetworkIdAndByteData : ControllerPayload<NetworkIdAndByteData>
{
    static constexpr int32_t kDefaultId = 0x438;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    uint8_t value = 0;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v(value);
    }
};

// id 0x43F: NetworkId + u32 count + NetworkId each
struct NetworkIdAndListData : ControllerPayload<NetworkIdAndListData>
{
    static constexpr int32_t kDefaultId = 0x43F;
    using ControllerPayload::ControllerPayload;
    int64_t networkId = 0;
    std::vector<int64_t> ids;
    template <class V>
    void visit(V &v)
    {
        v(networkId);
        v.template list<uint32_t>(ids);
    }
};

// MessageQueueQuestTaskCounterMessage  id 0x440: std::string, u32, Unicode::String, u32, u32
struct QuestTaskCounterData : ControllerPayload<QuestTaskCounterData>
{
    static constexpr int32_t kDefaultId = 0x440;
    using ControllerPayload::ControllerPayload;
    std::string questName;
    uint32_t taskId = 0;
    std::u16string text;
    uint32_t value0 = 0, value1 = 0;
    template <class V>
    void visit(V &v)
    {
        v(questName);
        v(taskId);
        v(text);
        v(value0);
        v(value1);
    }
};

// MessageQueueQuestTaskTimerMessage  id 0x441: std::string, u32, Unicode::String, u32
struct QuestTaskTimerData : ControllerPayload<QuestTaskTimerData>
{
    static constexpr int32_t kDefaultId = 0x441;
    using ControllerPayload::ControllerPayload;
    std::string questName;
    uint32_t taskId = 0;
    std::u16string text;
    uint32_t value0 = 0;
    template <class V>
    void visit(V &v)
    {
        v(questName);
        v(taskId);
        v(text);
        v(value0);
    }
};

// MessageQueueGenericString. Its install function only creates the memory block manager and
// does NOT call ControllerMessageFactory::register: the pack/unpack pair exists in the client but no controller id uses it.
struct GenericStringData : ControllerPayload<GenericStringData>
{
    static constexpr int32_t kDefaultId = 0;
    using ControllerPayload::ControllerPayload;
    uint8_t flag = 0;
    std::u16string text;
    template <class V>
    void visit(V &v)
    {
        v(flag);
        v(text);
    }
};

// ids with an empty payload: pack = `ret`, unpack returns null.
// ids 0xE1 0x205 0x21C 0x21D 0x22B 0x22C 0x3FF 0x400 0x42E 0x42F
struct EmptyPayloadData : ControllerPayload<EmptyPayloadData>
{
    static constexpr int32_t kDefaultId = 0xE1;
    using ControllerPayload::ControllerPayload;
    template <class V>
    void visit(V &)
    {
    }
};

// ---- ids that share a payload class already in ObjControllerMessages.h --------------------------------------------------------
class SpatialChatSendData : public SpatialChatData // id 0xF3, same pack/unpack as 0xF4
{
public:
    int32_t getMessageId() const override { return 0xF3; }
    const char *getName() const override { return "SpatialChatSend"; }
};
class AnimationActionData : public AnimationData // ids 0x139 0x13A, same functions as 0xF2
{
public:
    explicit AnimationActionData(int32_t id) : m_id(id) {}
    int32_t getMessageId() const override { return m_id; }
    const char *getName() const override { return m_id == 0x139 ? "AttachScript" : "DetachScript"; }

private:
    int32_t m_id;
};
class BiographyVariantData : public BiographyData // ids 0x3E8 0x3F7, same functions as 0x1DB
{
public:
    explicit BiographyVariantData(int32_t id) : m_id(id) {}
    int32_t getMessageId() const override { return m_id; }
    const char *getName() const override { return m_id == 0x3E8 ? "FormDataForEdit" : "CommPlayer"; }

private:
    int32_t m_id;
};

// ---- registry ------------------------------------------------------------------------------------------------------------------
struct ControllerPayloadInfo
{
    int32_t id;
    const char *name;   // CM_ name (GameControllerMessage.def) without the prefix, or the name used by ObjControllerMessages.h
    bool clientSends;   // 4th argument of ControllerMessageFactory::register
    uint32_t packFn;    // 2nd argument (VA in SwgClient_r.exe)
    uint32_t unpackFn;  // 3rd argument
    uint32_t installFn; // the function containing the register() call
    bool inBase;        // handled by the switch in unpackControllerData (ObjControllerMessages.cpp)
};

// Animation ids 0xF2 0x139 0x13A are MessageQueueString: AnimationData / AnimationActionData above.
// All 139 registrations of ControllerMessageFactory, sorted by id.
const ControllerPayloadInfo *controllerPayloadTable(size_t &count);
const ControllerPayloadInfo *findControllerPayload(int32_t id);

// Unpack the payload of controller message `id` for every registered id that ObjControllerMessages.cpp does not handle itself.
// Unregistered ids yield UnknownControllerData (the original fatals: "received a message %d which had no registered unpack function").
std::unique_ptr<ControllerMessageData> unpackExtendedControllerData(int32_t id, Archive::ReadIterator &source);
const char *extendedControllerMessageName(int32_t id);

#endif
