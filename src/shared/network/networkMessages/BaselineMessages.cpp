// BaselineMessages.cpp -- see BaselineMessages.h for the field status.
#include "BaselineMessages.h"

namespace ObjectTag
{
    std::string toString(uint32_t tag)
    {
        std::string s(4, '?');
        for (int i = 0; i < 4; ++i)
        {
            const char c = static_cast<char>((tag >> (24 - 8 * i)) & 0xFF);
            s[i] = (c >= 32 && c < 127) ? c : '?';
        }
        return s;
    }
}

// ---- envelopes ----------------------------------------------------------------------------------------------------------
BaselinesMessage::BaselinesMessage(int64_t objectId, uint32_t typeTag, uint8_t packageId, const Archive::ByteStream &payload)
    : GameNetworkMessage("BaselinesMessage"), m_objectId(objectId), m_typeTag(typeTag), m_packageId(packageId), m_payload(payload)
{
    init();
}
BaselinesMessage::BaselinesMessage(Archive::ReadIterator &source) : GameNetworkMessage("BaselinesMessage")
{
    init();
    unpack(source);
}
void BaselinesMessage::init()
{
    addVariable(m_objectId);
    addVariable(m_typeTag);
    addVariable(m_packageId);
    addVariable(m_payload);
}

DeltasMessage::DeltasMessage(int64_t objectId, uint32_t typeTag, uint8_t packageId, const Archive::ByteStream &payload)
    : GameNetworkMessage("DeltasMessage"), m_objectId(objectId), m_typeTag(typeTag), m_packageId(packageId), m_payload(payload)
{
    init();
}
DeltasMessage::DeltasMessage(Archive::ReadIterator &source) : GameNetworkMessage("DeltasMessage")
{
    init();
    unpack(source);
}
void DeltasMessage::init()
{
    addVariable(m_objectId);
    addVariable(m_typeTag);
    addVariable(m_packageId);
    addVariable(m_payload);
}

// ---- field readers ------------------------------------------------------------------------------------------------------
namespace
{
    typedef Archive::ReadIterator ReadIterator;

    template <typename T>
    T readValue(ReadIterator &s)
    {
        T v = T();
        Archive::get(s, v);
        return v;
    }

    void getStringId(ReadIterator &s, StringIdRef &v)
    {
        Archive::get(s, v.table);
        Archive::get(s, v.spacer);
        Archive::get(s, v.key);
    }

    // DeltaVector<T> baseline form: u32 size, u32 updateCounter, size x element
    template <typename T, typename F>
    void getDeltaVector(ReadIterator &s, uint32_t &counter, std::vector<T> &out, F elem)
    {
        const uint32_t n = readValue<uint32_t>(s);
        Archive::get(s, counter);
        if (n > s.getSize())
            throw Archive::ReadException("DeltaVector - size exceeds stream");
        out.clear();
        out.reserve(n);
        for (uint32_t i = 0; i < n; ++i)
            out.push_back(elem(s));
    }

    void getTangible3(ReadIterator &s, TangibleShared3 &v)
    {
        Archive::get(s, v.complexity);
        getStringId(s, v.objectName);
        Archive::get(s, v.customName);
        Archive::get(s, v.volume);
        Archive::get(s, v.appearanceData);
        getDeltaVector(s, v.componentsCounter, v.visibleComponents, [](ReadIterator &r) { return readValue<int32_t>(r); });
        Archive::get(s, v.optionsBitmask);
        Archive::get(s, v.useCount);
        Archive::get(s, v.conditionDamage);
        Archive::get(s, v.maxCondition);
        v.visible = readValue<uint8_t>(s) != 0;
    }
    void getTangible6(ReadIterator &s, TangibleShared6 &v)
    {
        Archive::get(s, v.unknown0);
        getDeltaVector(s, v.defendersCounter, v.defenders, [](ReadIterator &r) { return readValue<int64_t>(r); });
    }
    void getIntangible3(ReadIterator &s, Intangible3 &v)
    {
        Archive::get(s, v.complexity);
        getStringId(s, v.objectName);
        Archive::get(s, v.customName);
        Archive::get(s, v.volume);
        Archive::get(s, v.status);
    }
    void getWaypoint(ReadIterator &s, BaselineWaypointData &v)
    {
        Archive::get(s, v.cellId);
        get(s, v.position);
        Archive::get(s, v.unknown);
        Archive::get(s, v.planetCrc);
        Archive::get(s, v.name);
        Archive::get(s, v.objectId);
        Archive::get(s, v.color);
        Archive::get(s, v.active);
    }
    void getLocation(ReadIterator &s, Mission3::Location &l)
    {
        Archive::get(s, l.x);
        Archive::get(s, l.z);
        Archive::get(s, l.y);
        Archive::get(s, l.objectId);
        Archive::get(s, l.planetCrc);
    }
    void getBitArray(ReadIterator &s, std::vector<uint32_t> &v)
    {
        const uint32_t n = readValue<uint32_t>(s);
        readValue<uint32_t>(s); // update counter
        if (n > s.getSize())
            throw Archive::ReadException("BitArray - size exceeds stream");
        v.resize(n);
        for (uint32_t &d : v)
            Archive::get(s, d);
    }
    void getU32Counted(ReadIterator &s, std::vector<uint32_t> &v) // u32 count + values, no update counter (PLAY3 bitmasks)
    {
        const uint32_t n = readValue<uint32_t>(s);
        if (n > s.getSize())
            throw Archive::ReadException("u32 array - size exceeds stream");
        v.resize(n);
        for (uint32_t &d : v)
            Archive::get(s, d);
    }

    // ---- package parsers ----
    void parseCreature1(ReadIterator &s, ParsedBaseline &o)
    {
        Creature1 v;
        Archive::get(s, v.bankCredits);
        Archive::get(s, v.cashCredits);
        getDeltaVector(s, v.baseHamCounter, v.baseHam, [](ReadIterator &r) { return readValue<int32_t>(r); });
        getDeltaVector(s, v.skillsCounter, v.skills, [](ReadIterator &r) { return readValue<std::string>(r); });
        o.data = std::move(v);
    }
    void parseCreature3(ReadIterator &s, ParsedBaseline &o)
    {
        Creature3 v;
        getTangible3(s, v.tangible);
        Archive::get(s, v.posture);
        Archive::get(s, v.factionRank);
        Archive::get(s, v.creatureLinkId);
        Archive::get(s, v.height);
        Archive::get(s, v.shockWounds);
        Archive::get(s, v.stateBitmask);
        getDeltaVector(s, v.woundsCounter, v.wounds, [](ReadIterator &r) { return readValue<int32_t>(r); });
        o.data = std::move(v);
    }
    void parseCreature4(ReadIterator &s, ParsedBaseline &o)
    {
        Creature4 v;
        Archive::get(s, v.accelerationBase);
        Archive::get(s, v.accelerationMod);
        getDeltaVector(s, v.encumbrancesCounter, v.encumbrances, [](ReadIterator &r) { return readValue<int32_t>(r); });
        getDeltaVector(s, v.skillModsCounter, v.skillMods, [](ReadIterator &r) {
            SkillModEntry e;
            Archive::get(r, e.flag);
            Archive::get(r, e.name);
            Archive::get(r, e.base);
            Archive::get(r, e.modifier);
            return e;
        });
        Archive::get(s, v.speedBase);
        Archive::get(s, v.speedMod);
        Archive::get(s, v.listenToId);
        Archive::get(s, v.runSpeed);
        Archive::get(s, v.slopeModAngle);
        Archive::get(s, v.slopeModPercent);
        Archive::get(s, v.turnScale);
        Archive::get(s, v.walkSpeed);
        Archive::get(s, v.waterModPercent);
        getDeltaVector(s, v.spaceMissionCounter, v.spaceMissionObjects, [](ReadIterator &r) {
            const int64_t a = readValue<int64_t>(r);
            const int64_t b = readValue<int64_t>(r);
            return std::make_pair(a, b);
        });
        o.data = std::move(v);
    }
    void parseCreature6(ReadIterator &s, ParsedBaseline &o)
    {
        Creature6 v;
        getTangible6(s, v.tangible);
        Archive::get(s, v.level);
        Archive::get(s, v.performanceAnimation);
        Archive::get(s, v.moodString);
        Archive::get(s, v.weaponId);
        Archive::get(s, v.groupId);
        Archive::get(s, v.groupInviterId);
        Archive::get(s, v.groupInviteCounter);
        Archive::get(s, v.guildId);
        Archive::get(s, v.targetId);
        Archive::get(s, v.moodId);
        Archive::get(s, v.performanceStartTime);
        Archive::get(s, v.performanceType);
        getDeltaVector(s, v.hamCounter, v.ham, [](ReadIterator &r) { return readValue<int32_t>(r); });
        getDeltaVector(s, v.maxHamCounter, v.maxHam, [](ReadIterator &r) { return readValue<int32_t>(r); });
        getDeltaVector(s, v.equipmentCounter, v.equipment, [](ReadIterator &r) {
            EquipmentEntry e;
            Archive::get(r, e.customization);
            Archive::get(r, e.slotArrangement);
            Archive::get(r, e.objectId);
            Archive::get(r, e.templateCrc);
            return e;
        });
        Archive::get(s, v.alternateAppearance);
        v.frozen = readValue<uint8_t>(s) != 0;
        o.data = std::move(v);
    }
    void parsePlayer3(ReadIterator &s, ParsedBaseline &o)
    {
        Player3 v;
        getIntangible3(s, v.intangible);
        getU32Counted(s, v.bitmasks);
        getU32Counted(s, v.profileSettings);
        Archive::get(s, v.title);
        Archive::get(s, v.birthDate);
        Archive::get(s, v.totalPlayTime);
        for (uint32_t &u : v.unknown)
            Archive::get(s, u);
        o.data = std::move(v);
    }
    void parsePlayer8(ReadIterator &s, ParsedBaseline &o)
    {
        Player8 v;
        {
            const uint32_t n = readValue<uint32_t>(s);
            Archive::get(s, v.xpCounter);
            if (n > s.getSize())
                throw Archive::ReadException("xp map size");
            for (uint32_t i = 0; i < n; ++i)
            {
                readValue<uint8_t>(s); // map command (ADD)
                XpEntry e;
                Archive::get(s, e.type);
                Archive::get(s, e.value);
                v.experience.push_back(e);
            }
        }
        {
            const uint32_t n = readValue<uint32_t>(s);
            Archive::get(s, v.waypointCounter);
            if (n > s.getSize())
                throw Archive::ReadException("waypoint map size");
            for (uint32_t i = 0; i < n; ++i)
            {
                readValue<uint8_t>(s);
                WaypointEntry e;
                Archive::get(s, e.key);
                getWaypoint(s, e.waypoint);
                v.waypoints.push_back(e);
            }
        }
        Archive::get(s, v.forcePower);
        Archive::get(s, v.forcePowerMax);
        getBitArray(s, v.completedQuests);
        getBitArray(s, v.activeQuests);
        {
            const uint32_t n = readValue<uint32_t>(s);
            Archive::get(s, v.questCounter);
            if (n != 0)
                throw Archive::ReadException("PlayerQuestData entries: layout not recovered (non-empty quest map)");
        }
        Archive::get(s, v.unknown0);
        Archive::get(s, v.unknown1);
        o.data = std::move(v);
    }
    void parsePlayer9(ReadIterator &s, ParsedBaseline &o)
    {
        Player9 v;
        getDeltaVector(s, v.abilitiesCounter, v.abilities, [](ReadIterator &r) { return readValue<std::string>(r); });
        Archive::get(s, v.craftingState0);
        Archive::get(s, v.craftingState1);
        Archive::get(s, v.nearestCraftingStation);
        getDeltaVector(s, v.schematicsCounter, v.draftSchematics, [](ReadIterator &r) {
            const uint32_t a = readValue<uint32_t>(r);
            const uint32_t b = readValue<uint32_t>(r);
            return std::make_pair(a, b);
        });
        Archive::get(s, v.unknown0);
        Archive::get(s, v.unknown1);
        uint32_t c = 0;
        getDeltaVector(s, c, v.friends, [](ReadIterator &r) { return readValue<std::string>(r); });
        getDeltaVector(s, c, v.ignored, [](ReadIterator &r) { return readValue<std::string>(r); });
        Archive::get(s, v.language);
        Archive::get(s, v.foodFilling);
        Archive::get(s, v.foodMax);
        Archive::get(s, v.drinkFilling);
        Archive::get(s, v.drinkMax);
        for (uint32_t &u : v.unknownTail)
            Archive::get(s, u);
        Archive::get(s, v.jediState);
        o.data = std::move(v);
    }
    void parseMission3(ReadIterator &s, ParsedBaseline &o)
    {
        Mission3 v;
        Archive::get(s, v.complexity);
        getStringId(s, v.objectName);
        Archive::get(s, v.customName);
        Archive::get(s, v.volume);
        Archive::get(s, v.unused);
        Archive::get(s, v.difficulty);
        getLocation(s, v.end);
        Archive::get(s, v.creatorName);
        Archive::get(s, v.reward);
        getLocation(s, v.start);
        Archive::get(s, v.targetTemplateCrc);
        getStringId(s, v.description);
        getStringId(s, v.title);
        Archive::get(s, v.refreshCounter);
        Archive::get(s, v.typeCrc);
        Archive::get(s, v.targetName);
        getWaypoint(s, v.waypoint);
        o.data = std::move(v);
    }
    void parseGuild3(ReadIterator &s, ParsedBaseline &o)
    {
        Guild3 v;
        Archive::get(s, v.complexity);
        getStringId(s, v.objectName);
        Archive::get(s, v.customName);
        Archive::get(s, v.volume);
        const uint32_t n = readValue<uint32_t>(s);
        Archive::get(s, v.guildSetCounter);
        if (n > s.getSize())
            throw Archive::ReadException("guild set size");
        for (uint32_t i = 0; i < n; ++i)
        {
            readValue<uint8_t>(s);
            v.guildSet.push_back(readValue<std::string>(s));
        }
        o.data = std::move(v);
    }
}

void parseBaselinePackage(uint32_t tag, uint8_t package, const uint8_t *payload, size_t size, ParsedBaseline &out)
{
    out = ParsedBaseline();
    out.tag = tag;
    out.package = package;
    using namespace ObjectTag;
    typedef void (*Parser)(ReadIterator &, ParsedBaseline &);
    Parser parser = nullptr;
    const uint32_t key = tag;
    switch (package)
    {
    case 1:
        if (key == CREO) parser = parseCreature1;
        break;
    case 3:
        if (key == TANO || key == WEAO) parser = [](ReadIterator &s, ParsedBaseline &o) { TangibleShared3 v; getTangible3(s, v); o.data = std::move(v); };
        else if (key == CREO) parser = parseCreature3;
        else if (key == ONTI) parser = [](ReadIterator &s, ParsedBaseline &o) { Intangible3 v; getIntangible3(s, v); o.data = std::move(v); };
        else if (key == OATS) parser = [](ReadIterator &s, ParsedBaseline &o) {
            StaticObject3 v;
            Archive::get(s, v.complexity);
            getStringId(s, v.objectName);
            Archive::get(s, v.customName);
            Archive::get(s, v.volume);
            o.data = std::move(v);
        };
        else if (key == PLAY) parser = parsePlayer3;
        else if (key == MISO) parser = parseMission3;
        else if (key == GILD) parser = parseGuild3;
        else if (key == FCYT) parser = [](ReadIterator &s, ParsedBaseline &o) { TangibleShared3 v; getTangible3(s, v); o.data = std::move(v); };
        else if (key == INSO) parser = [](ReadIterator &s, ParsedBaseline &o) {
            Installation3 v;
            getTangible3(s, v.tangible);
            Archive::get(s, v.active);
            Archive::get(s, v.energyStore);
            Archive::get(s, v.energyRate);
            o.data = std::move(v);
        };
        else if (key == MSCO) parser = [](ReadIterator &s, ParsedBaseline &o) {
            ManufactureSchematic3 v;
            Archive::get(s, v.complexity);
            getStringId(s, v.objectName);
            Archive::get(s, v.customName);
            Archive::get(s, v.volume);
            Archive::get(s, v.manufactureCount);
            Archive::get(s, v.unknown0);
            Archive::get(s, v.unknown1);
            Archive::get(s, v.flag);
            Archive::get(s, v.attributeFile);
            Archive::get(s, v.attributeSpacer);
            Archive::get(s, v.attributeName);
            Archive::get(s, v.attributeValue);
            Archive::get(s, v.crafterName);
            Archive::get(s, v.unknown2);
            Archive::get(s, v.unknown3);
            o.data = std::move(v);
        };
        else if (key == RCNO) parser = [](ReadIterator &s, ParsedBaseline &o) {
            ResourceContainer3 v;
            getTangible3(s, v.tangible);
            Archive::get(s, v.quantity);
            Archive::get(s, v.resourceTypeId);
            o.data = std::move(v);
        };
        break;
    case 4:
        if (key == CREO) parser = parseCreature4;
        break;
    case 6:
        if (key == TANO || key == WEAO) parser = [](ReadIterator &s, ParsedBaseline &o) { TangibleShared6 v; getTangible6(s, v); o.data = std::move(v); };
        else if (key == CREO) parser = parseCreature6;
        else if (key == ONTI) parser = [](ReadIterator &s, ParsedBaseline &o) {
            Intangible6 v;
            Archive::get(s, v.unknown0);
            Archive::get(s, v.itemIdentifier);
            Archive::get(s, v.detailedDescription);
            o.data = std::move(v);
        };
        else if (key == OATS) parser = [](ReadIterator &s, ParsedBaseline &o) { StaticObject6 v; Archive::get(s, v.unknown0); getStringId(s, v.stringId); o.data = std::move(v); };
        else if (key == PLAY) parser = [](ReadIterator &s, ParsedBaseline &o) { Player6 v; Archive::get(s, v.unknown0); Archive::get(s, v.privilegeFlag); o.data = std::move(v); };
        else if (key == MISO) parser = [](ReadIterator &s, ParsedBaseline &o) { Mission6 v; Archive::get(s, v.unknown0); o.data = std::move(v); };
        else if (key == GILD) parser = [](ReadIterator &s, ParsedBaseline &o) { Guild6 v; Archive::get(s, v.unknown0); o.data = std::move(v); };
        else if (key == INSO) parser = [](ReadIterator &s, ParsedBaseline &o) { TangibleShared6 v; getTangible6(s, v); o.data = std::move(v); };
        else if (key == FCYT) parser = [](ReadIterator &s, ParsedBaseline &o) {
            FactoryCrate6 v;
            Archive::get(s, v.header);
            for (uint32_t &u : v.values)
                Archive::get(s, u);
            Archive::get(s, v.flag);
            o.data = std::move(v);
        };
        else if (key == MSCO) parser = [](ReadIterator &s, ParsedBaseline &o) {
            ManufactureSchematic6 v;
            Archive::get(s, v.unknown0);
            Archive::get(s, v.unknown1);
            Archive::get(s, v.schematicCrc);
            Archive::get(s, v.active);
            o.data = std::move(v);
        };
        else if (key == RCNO) parser = [](ReadIterator &s, ParsedBaseline &o) {
            ResourceContainer6 v;
            Archive::get(s, v.resourceClassStf);
            Archive::get(s, v.spacer);
            Archive::get(s, v.resourceTypeKey);
            Archive::get(s, v.containerName);
            Archive::get(s, v.maxQuantity);
            Archive::get(s, v.resourceTypeName);
            Archive::get(s, v.resourceName);
            o.data = std::move(v);
        };
        break;
    case 8:
        if (key == PLAY) parser = parsePlayer8;
        else if (key == MSCO) parser = [](ReadIterator &, ParsedBaseline &o) { o.data = EmptyPackage(); };
        break;
    case 9:
        if (key == PLAY) parser = parsePlayer9;
        else if (key == MSCO) parser = [](ReadIterator &, ParsedBaseline &o) { o.data = EmptyPackage(); };
        break;
    default:
        break;
    }
    if (!parser)
    {
        out.leftover = size;
        return;
    }
    out.known = true;
    ReadIterator s(payload, size);
    try
    {
        out.operandCount = readValue<uint16_t>(s);
        parser(s, out);
        out.ok = true;
    }
    catch (const Archive::ReadException &e)
    {
        out.error = e.what();
    }
    out.leftover = s.getSize();
}

// ---- deltas ---------------------------------------------------------------------------------------------------------------
namespace
{
    struct DeltaOperand
    {
        uint32_t tag;
        uint8_t package;
        uint16_t index;
        DeltaKind kind;
    };
    using K = DeltaKind;
    // Operand index == position in the baseline package of the same (tag, package). Kinds proven by captured deltas are marked
    // the others follow the baseline element encoding / Core3 Delta message sources.
#define TANO3_OPERANDS(TAG)                                                                                                    \
    {TAG, 3, 0, K::F32}, {TAG, 3, 1, K::StringId}, {TAG, 3, 2, K::Unicode}, {TAG, 3, 3, K::I32}, {TAG, 3, 4, K::Ascii},        \
        {TAG, 3, 6, K::U32}, {TAG, 3, 7, K::I32}, {TAG, 3, 8, K::I32}, {TAG, 3, 9, K::I32},           \
        {TAG, 3, 10, K::U8}
    const DeltaOperand kOperands[] = {
        TANO3_OPERANDS(ObjectTag::TANO),
        TANO3_OPERANDS(ObjectTag::CREO),
        {ObjectTag::CREO, 3, 11, K::U8}, {ObjectTag::CREO, 3, 12, K::U8}, {ObjectTag::CREO, 3, 13, K::U64},
        {ObjectTag::CREO, 3, 14, K::F32}, {ObjectTag::CREO, 3, 15, K::I32}, {ObjectTag::CREO, 3, 16, K::U64},
        {ObjectTag::CREO, 3, 17, K::ListI32},
        {ObjectTag::CREO, 1, 0, K::I32}, {ObjectTag::CREO, 1, 1, K::I32}, {ObjectTag::CREO, 1, 2, K::ListI32},
        {ObjectTag::CREO, 4, 0, K::F32}, {ObjectTag::CREO, 4, 1, K::F32}, {ObjectTag::CREO, 4, 2, K::ListI32}, {ObjectTag::CREO, 4, 3, K::MapSkillMod},
        {ObjectTag::CREO, 4, 4, K::F32}, {ObjectTag::CREO, 4, 5, K::F32}, {ObjectTag::CREO, 4, 6, K::U64},
        {ObjectTag::CREO, 4, 7, K::F32}, {ObjectTag::CREO, 4, 8, K::F32}, {ObjectTag::CREO, 4, 9, K::F32}, {ObjectTag::CREO, 4, 10, K::F32},
        {ObjectTag::CREO, 4, 11, K::F32}, {ObjectTag::CREO, 4, 12, K::F32},
        {ObjectTag::CREO, 6, 0, K::U32}, {ObjectTag::CREO, 6, 1, K::ListU64}, {ObjectTag::CREO, 6, 2, K::U16},
        {ObjectTag::CREO, 6, 3, K::Ascii}, {ObjectTag::CREO, 6, 4, K::Ascii}, {ObjectTag::CREO, 6, 5, K::U64}, {ObjectTag::CREO, 6, 6, K::U64},
        {ObjectTag::CREO, 6, 7, K::PairU64U64}, {ObjectTag::CREO, 6, 8, K::U32}, {ObjectTag::CREO, 6, 9, K::U64}, {ObjectTag::CREO, 6, 10, K::U8},
        {ObjectTag::CREO, 6, 11, K::U32}, {ObjectTag::CREO, 6, 12, K::U32}, {ObjectTag::CREO, 6, 13, K::ListI32}, {ObjectTag::CREO, 6, 14, K::ListI32},
        {ObjectTag::CREO, 6, 15, K::ListEquipment}, {ObjectTag::CREO, 6, 16, K::Ascii}, {ObjectTag::CREO, 6, 17, K::U8},
        {ObjectTag::TANO, 6, 0, K::U32}, {ObjectTag::TANO, 6, 1, K::ListU64},
        {ObjectTag::ONTI, 3, 0, K::F32}, {ObjectTag::ONTI, 3, 1, K::StringId}, {ObjectTag::ONTI, 3, 2, K::Unicode}, {ObjectTag::ONTI, 3, 3, K::I32}, {ObjectTag::ONTI, 3, 4, K::I32},
        {ObjectTag::ONTI, 6, 0, K::U32}, {ObjectTag::ONTI, 6, 1, K::Ascii}, {ObjectTag::ONTI, 6, 2, K::Unicode},
        {ObjectTag::PLAY, 3, 0, K::F32}, {ObjectTag::PLAY, 3, 1, K::StringId}, {ObjectTag::PLAY, 3, 2, K::Unicode}, {ObjectTag::PLAY, 3, 3, K::I32},
        {ObjectTag::PLAY, 3, 4, K::I32}, {ObjectTag::PLAY, 3, 5, K::U32Array}, {ObjectTag::PLAY, 3, 6, K::U32Array}, {ObjectTag::PLAY, 3, 7, K::Ascii},
        {ObjectTag::PLAY, 3, 8, K::U32}, {ObjectTag::PLAY, 3, 9, K::U32}, {ObjectTag::PLAY, 3, 10, K::U32}, {ObjectTag::PLAY, 3, 11, K::U32}, {ObjectTag::PLAY, 3, 12, K::U32},
        {ObjectTag::PLAY, 6, 0, K::U32}, {ObjectTag::PLAY, 6, 1, K::U8},
        {ObjectTag::PLAY, 8, 0, K::MapXp}, {ObjectTag::PLAY, 8, 1, K::MapWaypoint}, {ObjectTag::PLAY, 8, 2, K::U32}, {ObjectTag::PLAY, 8, 3, K::U32},
        {ObjectTag::PLAY, 8, 7, K::U32}, {ObjectTag::PLAY, 8, 8, K::U32},
        {ObjectTag::PLAY, 9, 0, K::ListString}, {ObjectTag::PLAY, 9, 1, K::U32}, {ObjectTag::PLAY, 9, 2, K::U32}, {ObjectTag::PLAY, 9, 3, K::U64},
        {ObjectTag::PLAY, 9, 4, K::ListU32Pair}, {ObjectTag::PLAY, 9, 5, K::U32}, {ObjectTag::PLAY, 9, 6, K::U32}, {ObjectTag::PLAY, 9, 7, K::ListString},
        {ObjectTag::PLAY, 9, 8, K::ListString}, {ObjectTag::PLAY, 9, 9, K::U32}, {ObjectTag::PLAY, 9, 10, K::U32}, {ObjectTag::PLAY, 9, 11, K::U32},
        {ObjectTag::PLAY, 9, 12, K::U32}, {ObjectTag::PLAY, 9, 13, K::U32}, {ObjectTag::PLAY, 9, 14, K::U32}, {ObjectTag::PLAY, 9, 15, K::U32},
        {ObjectTag::PLAY, 9, 16, K::U32}, {ObjectTag::PLAY, 9, 17, K::U32}, {ObjectTag::PLAY, 9, 18, K::U32},
    };
#undef TANO3_OPERANDS

    bool tableKnows(uint32_t tag, uint8_t package)
    {
        for (const DeltaOperand &o : kOperands)
            if (o.tag == tag && o.package == package)
                return true;
        if (package == 3 && (tag == ObjectTag::WEAO || tag == ObjectTag::RCNO))
            return true;
        return false;
    }
    bool findOperand(uint32_t tag, uint8_t package, uint16_t index, DeltaKind &kind)
    {
        for (const DeltaOperand &o : kOperands)
            if (o.tag == tag && o.package == package && o.index == index)
            {
                kind = o.kind;
                return true;
            }
        if (package == 3 && (tag == ObjectTag::WEAO || tag == ObjectTag::RCNO)) // tangible base operands
            for (const DeltaOperand &o : kOperands)
                if (o.tag == ObjectTag::TANO && o.package == 3 && o.index == index)
                {
                    kind = o.kind;
                    return true;
                }
        return false;
    }

    // Walk one DeltaVector update list (cmd 0 remove u16 idx; 1 add / 2 change u16 idx + element; 3 reset u16 n + n elements; 4 clear).
    template <typename Elem>
    void walkList(ReadIterator &s, DeltaField &f, Elem elem)
    {
        Archive::get(s, f.listUpdates);
        Archive::get(s, f.listCounter);
        const uint8_t *start = s.getBuffer();
        for (uint32_t i = 0; i < f.listUpdates; ++i)
        {
            const uint8_t cmd = readValue<uint8_t>(s);
            switch (cmd)
            {
            case 0: readValue<uint16_t>(s); break;
            case 1:
            case 2: readValue<uint16_t>(s); elem(s); break;
            case 3:
            {
                const uint16_t n = readValue<uint16_t>(s);
                for (uint16_t k = 0; k < n; ++k)
                    elem(s);
                break;
            }
            case 4: break;
            default: throw Archive::ReadException("DeltaVector - unknown update command");
            }
        }
        f.raw.assign(start, s.getBuffer());
    }
    // DeltaVectorMap update list: cmd 0 ADD / 1 DROP / 2 SET, each followed by key and value (Core3 drop() also writes the value).
    template <typename Key, typename Val>
    void walkMap(ReadIterator &s, DeltaField &f, Key key, Val val)
    {
        Archive::get(s, f.listUpdates);
        Archive::get(s, f.listCounter);
        const uint8_t *start = s.getBuffer();
        for (uint32_t i = 0; i < f.listUpdates; ++i)
        {
            const uint8_t cmd = readValue<uint8_t>(s);
            if (cmd > 2)
                throw Archive::ReadException("DeltaVectorMap - unknown update command");
            key(s);
            val(s);
        }
        f.raw.assign(start, s.getBuffer());
    }
}

void parseDeltaPackage(uint32_t tag, uint8_t package, const uint8_t *payload, size_t size, ParsedDeltas &out)
{
    out = ParsedDeltas();
    out.tag = tag;
    out.package = package;
    if (!tableKnows(tag, package))
    {
        out.leftover = size;
        return;
    }
    out.known = true;
    ReadIterator s(payload, size);
    try
    {
        out.updateCount = readValue<uint16_t>(s);
        for (uint16_t u = 0; u < out.updateCount; ++u)
        {
            DeltaField f;
            f.index = readValue<uint16_t>(s);
            if (!findOperand(tag, package, f.index, f.kind))
            {
                out.error = "unsupported delta operand " + std::to_string(f.index);
                out.leftover = s.getSize();
                return;
            }
            switch (f.kind)
            {
            case K::U8: f.u = readValue<uint8_t>(s); break;
            case K::U16: f.u = readValue<uint16_t>(s); break;
            case K::U32: f.u = readValue<uint32_t>(s); break;
            case K::I32: f.u = static_cast<uint32_t>(readValue<int32_t>(s)); break;
            case K::U64: f.u = readValue<uint64_t>(s); break;
            case K::F32: f.f = readValue<float>(s); break;
            case K::Ascii: f.s = readValue<std::string>(s); break;
            case K::Unicode: f.us = readValue<std::u16string>(s); break;
            case K::StringId: { StringIdRef r; getStringId(s, r); f.s = r.table + ":" + r.key; break; }
            case K::U32Array:
            {
                const uint8_t *start = s.getBuffer();
                std::vector<uint32_t> v;
                getU32Counted(s, v);
                f.u = v.size();
                f.raw.assign(start, s.getBuffer());
                break;
            }
            case K::PairU64U64: f.u = readValue<uint64_t>(s); readValue<uint64_t>(s); break;
            case K::ListI32: walkList(s, f, [](ReadIterator &r) { readValue<int32_t>(r); }); break;
            case K::ListU64: walkList(s, f, [](ReadIterator &r) { readValue<uint64_t>(r); }); break;
            case K::ListU64Pair: walkList(s, f, [](ReadIterator &r) { readValue<uint64_t>(r); readValue<uint64_t>(r); }); break;
            case K::ListU32Pair: walkList(s, f, [](ReadIterator &r) { readValue<uint32_t>(r); readValue<uint32_t>(r); }); break;
            case K::ListString: walkList(s, f, [](ReadIterator &r) { readValue<std::string>(r); }); break;
            case K::MapSkillMod: walkMap(s, f, [](ReadIterator &r) { readValue<std::string>(r); }, [](ReadIterator &r) { readValue<int32_t>(r); readValue<int32_t>(r); }); break;
            case K::ListEquipment: walkList(s, f, [](ReadIterator &r) { readValue<std::string>(r); readValue<uint32_t>(r); readValue<uint64_t>(r); readValue<uint32_t>(r); }); break;
            case K::MapXp: walkMap(s, f, [](ReadIterator &r) { readValue<std::string>(r); }, [](ReadIterator &r) { readValue<int32_t>(r); }); break;
            case K::MapWaypoint: walkMap(s, f, [](ReadIterator &r) { readValue<uint64_t>(r); }, [](ReadIterator &r) { BaselineWaypointData w; getWaypoint(r, w); }); break;
            default: throw Archive::ReadException("delta kind without decoder");
            }
            out.fields.push_back(std::move(f));
        }
        out.ok = true;
    }
    catch (const Archive::ReadException &e)
    {
        out.error = e.what();
    }
    out.leftover = s.getSize();
}
