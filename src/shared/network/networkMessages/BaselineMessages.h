// BaselineMessages.h -- BaselinesMessage / DeltasMessage envelopes and the parsed baseline packages of the object types
// seen in the captures (CREO, TANO, WEAO, PLAY, ONTI(ITNO), OATS(STAO), RCNO, MISO, GILD).
//
//
// FIELD STATUS (all packages below parse the captured server data with 0 bytes left over -- tests/network network_game_replay):
//   "binary"   = member list/encoding read in the exe's object constructors (not done for most packages: see docs)
//   "capture"  = layout proven byte-exact by the capture only (every instance of the package consumed exactly)
// Operand counts in the package header are what the SERVER declares; Core3 declares more operands than it sends for some
// packages (e.g. WEAO3 declares 17 and sends the 11 TANO operands; CREO6 declares 22 and sends 18). The real client tolerates
// it (capture: no error), we ignore the header count too.
#ifndef SWG_NETWORKMESSAGES_BASELINEMESSAGES_H
#define SWG_NETWORKMESSAGES_BASELINEMESSAGES_H

#include "GameMessageTypes.h"

#include <variant>

namespace ObjectTag
{
    constexpr uint32_t make(char a, char b, char c, char d) { return (uint32_t(uint8_t(a)) << 24) | (uint32_t(uint8_t(b)) << 16) | (uint32_t(uint8_t(c)) << 8) | uint8_t(d); }
    constexpr uint32_t CREO = make('C', 'R', 'E', 'O'); // creature
    constexpr uint32_t TANO = make('T', 'A', 'N', 'O'); // tangible
    constexpr uint32_t WEAO = make('W', 'E', 'A', 'O'); // weapon
    constexpr uint32_t PLAY = make('P', 'L', 'A', 'Y'); // player (ghost) object
    constexpr uint32_t ONTI = make('O', 'N', 'T', 'I'); // intangible (SOE 'ITNO')
    constexpr uint32_t OATS = make('O', 'A', 'T', 'S'); // static object (SOE 'STAO')
    constexpr uint32_t RCNO = make('R', 'C', 'N', 'O'); // resource container
    constexpr uint32_t MISO = make('M', 'I', 'S', 'O'); // mission
    constexpr uint32_t GILD = make('G', 'I', 'L', 'D'); // guild
    constexpr uint32_t FCYT = make('F', 'C', 'Y', 'T'); // factory crate (short capture only)
    constexpr uint32_t INSO = make('I', 'N', 'S', 'O'); // installation (short capture only)
    constexpr uint32_t MSCO = make('M', 'S', 'C', 'O'); // manufacture schematic (short capture only)
    std::string toString(uint32_t tag);
}

// ---- envelopes ------------------------------------------------------------------------------------------------------------
class BaselinesMessage : public GameNetworkMessage
{
public:
    BaselinesMessage(int64_t objectId, uint32_t typeTag, uint8_t packageId, const Archive::ByteStream &payload);
    explicit BaselinesMessage(Archive::ReadIterator &source);
    int64_t getObjectId() const { return m_objectId.get(); }
    uint32_t getTypeTag() const { return m_typeTag.get(); }
    uint8_t getPackageId() const { return m_packageId.get(); }
    const Archive::ByteStream &getPayload() const { return m_payload.get(); }

private:
    void init();
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<uint32_t> m_typeTag;
    Archive::AutoVariable<uint8_t> m_packageId;
    Archive::AutoVariable<Archive::ByteStream> m_payload;
};

class DeltasMessage : public GameNetworkMessage
{
public:
    DeltasMessage(int64_t objectId, uint32_t typeTag, uint8_t packageId, const Archive::ByteStream &payload);
    explicit DeltasMessage(Archive::ReadIterator &source);
    int64_t getObjectId() const { return m_objectId.get(); }
    uint32_t getTypeTag() const { return m_typeTag.get(); }
    uint8_t getPackageId() const { return m_packageId.get(); }
    const Archive::ByteStream &getPayload() const { return m_payload.get(); }

private:
    void init();
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<uint32_t> m_typeTag;
    Archive::AutoVariable<uint8_t> m_packageId;
    Archive::AutoVariable<Archive::ByteStream> m_payload;
};

// ---- parsed baseline packages -----------------------------------------------------------------------------------------
struct StringIdRef // StringId on the wire: std::string table, u32 spacer (always 0), std::string key   (capture)
{
    std::string table;
    uint32_t spacer = 0;
    std::string key;
};
// CREO4 skill mods (capture)
struct SkillModEntry
{
    uint8_t flag = 0;
    std::string name;
    int32_t base = 0;
    int32_t modifier = 0;
};
// CREO6 (capture)
struct EquipmentEntry
{
    std::string customization;
    uint32_t slotArrangement = 0;
    int64_t objectId = 0;
    uint32_t templateCrc = 0;
};
// Not the global WaypointData: that name would clash (ODR) with sharedGame's class WaypointData
// src/shared/game/packaging/WaypointData.h. Not merged with it: this is the capture-decoding view that keeps the
// waypoint object id the original Archive::get discards.
struct BaselineWaypointData // PLAY8 waypoint value (capture + Core3 WaypointObject::insertToMessage)
{
    uint32_t cellId = 0;
    NetworkVector position; // x, z(height), y as sent
    int64_t unknown = 0;
    uint32_t planetCrc = 0;
    std::u16string name;
    int64_t objectId = 0;
    uint8_t color = 0;
    uint8_t active = 0;
};
struct XpEntry
{
    std::string type;
    int32_t value = 0;
};
struct WaypointEntry
{
    int64_t key = 0;
    BaselineWaypointData waypoint;
};

// Tangible shared package 3 (TANO, WEAO, RCNO, CREO base): 11 operands.                                 capture + Core3
struct TangibleShared3
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0;
    std::string appearanceData; // customization string
    uint32_t componentsCounter = 0;
    std::vector<int32_t> visibleComponents;
    uint32_t optionsBitmask = 0;
    int32_t useCount = 0;
    int32_t conditionDamage = 0;
    int32_t maxCondition = 0;
    bool visible = false;
};
struct TangibleShared6 // TANO6, WEAO6: u32 (0x76 in the capture; Core3 comment "0x3D in creos") + defender list
{
    uint32_t unknown0 = 0;
    uint32_t defendersCounter = 0;
    std::vector<int64_t> defenders;
};
struct Creature1 // CREO package 1 (owner only)
{
    int32_t bankCredits = 0, cashCredits = 0;
    uint32_t baseHamCounter = 0;
    std::vector<int32_t> baseHam;
    uint32_t skillsCounter = 0;
    std::vector<std::string> skills;
};
struct Creature3
{
    TangibleShared3 tangible;
    uint8_t posture = 0, factionRank = 0;
    int64_t creatureLinkId = 0; // mount / rider link
    float height = 0;           // "scale factor"
    int32_t shockWounds = 0;
    int64_t stateBitmask = 0;
    uint32_t woundsCounter = 0;
    std::vector<int32_t> wounds;
};
struct Creature4 // owner-only movement/skill package
{
    float accelerationBase = 0, accelerationMod = 0;
    uint32_t encumbrancesCounter = 0;
    std::vector<int32_t> encumbrances;
    uint32_t skillModsCounter = 0;
    std::vector<SkillModEntry> skillMods;
    float speedBase = 0, speedMod = 0;
    int64_t listenToId = 0;
    float runSpeed = 0, slopeModAngle = 0, slopeModPercent = 0, turnScale = 0, walkSpeed = 0, waterModPercent = 0;
    uint32_t spaceMissionCounter = 0;
    std::vector<std::pair<int64_t, int64_t>> spaceMissionObjects;
};
struct Creature6
{
    TangibleShared6 tangible;
    uint16_t level = 0;
    std::string performanceAnimation, moodString;
    int64_t weaponId = 0, groupId = 0, groupInviterId = 0, groupInviteCounter = 0;
    uint32_t guildId = 0;
    int64_t targetId = 0;
    uint8_t moodId = 0;
    uint32_t performanceStartTime = 0, performanceType = 0;
    uint32_t hamCounter = 0;
    std::vector<int32_t> ham;
    uint32_t maxHamCounter = 0;
    std::vector<int32_t> maxHam;
    uint32_t equipmentCounter = 0;
    std::vector<EquipmentEntry> equipment;
    std::string alternateAppearance;
    bool frozen = false;
};
struct Intangible3 // ONTI3 (and base of PLAY3)
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0;
    int32_t status = 0;
};
struct Intangible6 // ONTI6: u32 0x6E, std::string itemIdentifier, Unicode detailedDescription
{
    uint32_t unknown0 = 0;
    std::string itemIdentifier;
    std::u16string detailedDescription;
};
struct StaticObject3 // OATS3
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0;
};
struct StaticObject6 // OATS6: u32 0x44, StringId
{
    uint32_t unknown0 = 0;
    StringIdRef stringId;
};
struct Player3
{
    Intangible3 intangible;
    std::vector<uint32_t> bitmasks;        // u32 count (no update counter) + values
    std::vector<uint32_t> profileSettings; // same encoding
    std::string title;
    uint32_t birthDate = 0;      // epoch seconds (capture: 1.78e9 = 2026)
    uint32_t totalPlayTime = 0;  // seconds? (Core3)
    uint32_t unknown[3] = {0, 0, 0};
};
struct Player6 // PLAY6: u32 0, u8 privilege flag
{
    uint32_t unknown0 = 0;
    uint8_t privilegeFlag = 0;
};
struct Player8
{
    uint32_t xpCounter = 0;
    std::vector<XpEntry> experience;
    uint32_t waypointCounter = 0;
    std::vector<WaypointEntry> waypoints;
    uint32_t forcePower = 0, forcePowerMax = 0;
    std::vector<uint32_t> completedQuests, activeQuests; // bit arrays (u32 dword count + counter + dwords)
    uint32_t questCounter = 0;                           // quest map: only the empty map is supported (entry layout unknown)
    uint32_t unknown0 = 0, unknown1 = 0;
};
struct Player9
{
    uint32_t abilitiesCounter = 0;
    std::vector<std::string> abilities; // skills/commands the player may use
    uint32_t craftingState0 = 0, craftingState1 = 0;
    int64_t nearestCraftingStation = 0;
    uint32_t schematicsCounter = 0;
    std::vector<std::pair<uint32_t, uint32_t>> draftSchematics; // (serverCrc, clientCrc) -- Core3, only count checked
    uint32_t unknown0 = 0, unknown1 = 0;
    std::vector<std::string> friends, ignored; // DeltaVector<string>; counters dropped
    uint32_t language = 0, foodFilling = 0, foodMax = 0, drinkFilling = 0, drinkMax = 0;
    uint32_t unknownTail[4] = {0, 0, 0, 0}; // Core3: 0,0 (waypoint list?) and 0,0
    uint32_t jediState = 0;
};
struct Mission3 // MISO3 (17 operands)
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0, unused = 0, difficulty = 0;
    struct Location
    {
        float x = 0, z = 0, y = 0;
        int64_t objectId = 0;
        uint32_t planetCrc = 0;
    };
    Location end;
    std::u16string creatorName;
    int32_t reward = 0;
    Location start;
    uint32_t targetTemplateCrc = 0;
    StringIdRef description, title;
    uint32_t refreshCounter = 0, typeCrc = 0;
    std::string targetName;
    BaselineWaypointData waypoint;
};
struct Mission6 { uint32_t unknown0 = 0; };
struct Guild3
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0;
    uint32_t guildSetCounter = 0;
    std::vector<std::string> guildSet; // only the empty set was seen; entries inferred as (u8 1, std::string)
};
struct Guild6 { uint32_t unknown0 = 0; };
struct ResourceContainer3
{
    TangibleShared3 tangible;
    uint32_t quantity = 0;
    int64_t resourceTypeId = 0;
};
struct ResourceContainer6
{
    std::string resourceClassStf;
    uint32_t spacer = 0;
    std::string resourceTypeKey;
    std::u16string containerName;
    uint32_t maxQuantity = 0;
    std::string resourceTypeName;
    std::u16string resourceName;
};

struct FactoryCrate6 // FCYT6 (the first Theed capture, Core3 layout): u16 3, 8 x u32, u8 -- all zero
{
    uint16_t header = 0;
    uint32_t values[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint8_t flag = 0;
};
struct Installation3 // INSO3: tangible shared + active flag, energy store, energy rate
{
    TangibleShared3 tangible;
    uint8_t active = 0;
    float energyStore = 0, energyRate = 0;
};
struct ManufactureSchematic3 // MSCO3 (Core3 layout, 9 operands)
{
    float complexity = 0;
    StringIdRef objectName;
    std::u16string customName;
    int32_t volume = 0, manufactureCount = 0, unknown0 = 0, unknown1 = 0;
    uint8_t flag = 0;
    std::string attributeFile; // "crafting"
    uint32_t attributeSpacer = 0;
    std::string attributeName; // "complexity"
    float attributeValue = 0;
    std::u16string crafterName;
    int32_t unknown2 = 0;
    float unknown3 = 0;
};
struct ManufactureSchematic6
{
    uint32_t unknown0 = 0, unknown1 = 0, schematicCrc = 0;
    uint16_t active = 0;
};
struct EmptyPackage {}; // MSCO8 / MSCO9: operand count 0

typedef std::variant<std::monostate, FactoryCrate6, Installation3, ManufactureSchematic3, ManufactureSchematic6, EmptyPackage, TangibleShared3, TangibleShared6, Creature1, Creature3, Creature4, Creature6, Intangible3,
                     Intangible6, StaticObject3, StaticObject6, Player3, Player6, Player8, Player9, Mission3, Mission6, Guild3,
                     Guild6, ResourceContainer3, ResourceContainer6>
    BaselineData;

struct ParsedBaseline
{
    uint32_t tag = 0;
    uint8_t package = 0;
    uint16_t operandCount = 0; // as declared by the server
    BaselineData data;
    size_t leftover = 0;       // payload bytes not consumed by the known layout (0 = exact)
    bool known = false;        // (tag, package) has a parser
    bool ok = false;           // parsed without a read error
    std::string error;
};
// Parse one baseline package payload. `known` false = no parser for this (tag, package) (not an error).
void parseBaselinePackage(uint32_t tag, uint8_t package, const uint8_t *payload, size_t size, ParsedBaseline &out);

// ---- deltas -----------------------------------------------------------------------------------------------------------------
enum class DeltaKind
{
    Unknown, U8, U16, U32, I32, U64, F32, Ascii, Unicode, StringId, U32Array, // scalars
    ListI32, ListU64, ListU64Pair, ListU32Pair, ListString, ListEquipment,   // AutoDeltaVector updates (u8 cmd, u16 index, element)
    PairU64U64,                                                               // CREO6 inviter (id + counter)
    MapXp, MapWaypoint, MapSkillMod                                           // AutoDeltaMap updates (u8 cmd ADD/DROP/SET, key, value)
};
struct DeltaField
{
    uint16_t index = 0;
    DeltaKind kind = DeltaKind::Unknown;
    uint64_t u = 0;          // scalar integer / bit pattern (F32 stored in `f`)
    float f = 0;
    std::string s;           // Ascii
    std::u16string us;       // Unicode
    uint32_t listUpdates = 0, listCounter = 0; // list/map kinds: number of sub-updates and the new update counter
    std::vector<uint8_t> raw; // list/map/array kinds: the encoded bytes after the two u32 header words
};
struct ParsedDeltas
{
    uint32_t tag = 0;
    uint8_t package = 0;
    uint16_t updateCount = 0;
    std::vector<DeltaField> fields;
    size_t leftover = 0;
    bool known = false;   // (tag, package) has an operand table
    bool ok = false;
    std::string error;    // e.g. "unsupported operand 4" when the index has no known encoding
};
void parseDeltaPackage(uint32_t tag, uint8_t package, const uint8_t *payload, size_t size, ParsedDeltas &out);

#endif
