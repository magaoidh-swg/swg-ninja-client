// controller_payload_test.cpp -- ObjController payloads.
//
// 1. registry      controllerPayloadTable() has 139 rows, sorted by id.
// 2. wire layout   Hand-assembled byte strings (NOT produced by the classes) must be produced by pack() and must unpack back
//                  to the same field values, for the layouts with conditionals, nested records, length escapes and nibble
//                  packing.
// 3. factory       Every one of the 139 ids creates a known payload with the right id and name; truncated input throws.
#include "ControllerPayloads.h"
#include "GameNetworkMessage.h"
#include "UdpManager.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
    void check(bool ok, const char *what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("  CHECK FAILED: %s\n", what);
        }
    }

    // ---- byte string builder (little endian) ------------------------------------------------------------------------
    struct Bytes
    {
        std::vector<uint8_t> v;
        Bytes &u8(unsigned x) { v.push_back(static_cast<uint8_t>(x)); return *this; }
        Bytes &u16(unsigned x) { u8(x & 0xFF); u8(x >> 8); return *this; }
        Bytes &u32(uint32_t x) { u16(x & 0xFFFF); u16(x >> 16); return *this; }
        Bytes &u64(uint64_t x) { u32(static_cast<uint32_t>(x)); u32(static_cast<uint32_t>(x >> 32)); return *this; }
        Bytes &f32(float f) { uint32_t b; std::memcpy(&b, &f, 4); return u32(b); }
        Bytes &str(const std::string &s)
        {
            if (s.size() < 0xFFFF)
                u16(static_cast<unsigned>(s.size()));
            else
                u16(0xFFFF).u32(static_cast<uint32_t>(s.size()));
            v.insert(v.end(), s.begin(), s.end());
            return *this;
        }
        Bytes &ustr(const std::u16string &s)
        {
            u32(static_cast<uint32_t>(s.size()));
            for (char16_t c : s)
                u16(c);
            return *this;
        }
        Bytes &stringId(const std::string &table, uint32_t index, const std::string &text) { return str(table).u32(index).str(text); }
    };

    template <class T>
    std::vector<uint8_t> packed(const T &d)
    {
        Archive::ByteStream s;
        d.pack(s);
        return std::vector<uint8_t>(s.getBuffer(), s.getBuffer() + s.getSize());
    }

    // pack `d`, compare with the expected bytes, unpack the expected bytes into `back` and compare the repack
    template <class T>
    void expectWire(const char *what, const T &d, const Bytes &expected, T &back)
    {
        const std::vector<uint8_t> got = packed(d);
        const bool same = got == expected.v;
        if (!same)
        {
            std::printf("  %s: got %zu bytes, expected %zu\n", what, got.size(), expected.v.size());
            for (size_t i = 0; i < std::min(got.size(), expected.v.size()); ++i)
                if (got[i] != expected.v[i])
                {
                    std::printf("    first difference at byte %zu: got %02X expected %02X\n", i, got[i], expected.v[i]);
                    break;
                }
        }
        check(same, what);
        Archive::ReadIterator it(expected.v.data(), expected.v.size());
        try
        {
            back.unpack(it);
            check(it.getSize() == 0, what);
            check(packed(back) == expected.v, what);
        }
        catch (const Archive::ReadException &)
        {
            check(false, what);
        }
    }

    // ---- 1. registry ----------------------------------------------------------------------------------------------------
    void testRegistry()
    {
        std::printf("[registry]\n");
        size_t n = 0;
        const ControllerPayloadInfo *table = controllerPayloadTable(n);
        check(n == 139, "table has 139 rows");
        for (size_t i = 1; i < n; ++i)
            check(table[i - 1].id < table[i].id, "table sorted by id");
    }

    // ---- 2. wire layouts ------------------------------------------------------------------------------------------------
    void testLayouts()
    {
        std::printf("[wire layouts]\n");
        {
            CombatActionData d, back;
            d.actionId = 0x11223344;
            d.attacker = 0x0102030405060708LL;
            d.weapon = 0x1112131415161718LL;
            d.endPosture = 1;
            d.trailBits = 2;
            d.clientEffectId = 3;
            d.defenders.push_back({0x21, 4, 5, 6});
            d.defenders.push_back({0x22, 7, 8, 9});
            Bytes e;
            e.u32(0x11223344).u64(0x0102030405060708ULL).u64(0x1112131415161718ULL).u8(1).u8(2).u8(3).u16(2);
            e.u64(0x21).u8(4).u8(5).u8(6).u64(0x22).u8(7).u8(8).u8(9);
            expectWire("CombatAction", d, e, back);
            check(back.defenders.size() == 2 && back.defenders[1].defense == 8, "CombatAction values");
        }
        {
            CombatSpamData withId, noId, back;
            withId.attacker = 1; withId.defender = 2; withId.weapon = 3; withId.damage = 4;
            withId.stringId.table = "cbt_spam"; withId.stringId.textIndex = 7; withId.stringId.text = "hit"; withId.flags = 9;
            withId.text = u"ignored";
            Bytes e;
            e.u64(1).u64(2).u64(3).u32(4).stringId("cbt_spam", 7, "hit").u8(9);
            expectWire("CombatSpam with StringId (no Unicode text)", withId, e, back);
            noId.attacker = 1; noId.defender = 2; noId.weapon = 3; noId.damage = 4; noId.flags = 9; noId.text = u"hello";
            Bytes e2;
            e2.u64(1).u64(2).u64(3).u32(4).stringId("", 0, "").u8(9).ustr(u"hello");
            CombatSpamData back2;
            expectWire("CombatSpam with empty StringId (Unicode text follows)", noId, e2, back2);
            check(back2.text == u"hello", "CombatSpam text");

            // The unpack decides with the StringId as read, whose index is forced to 0: non-empty table + empty text + index 7
            // means a Unicode message follows on read, although the pack (which uses the wire index) would not write one.
            Bytes e3;
            e3.u64(1).u64(2).u64(3).u32(4).stringId("cbt_spam", 7, "").u8(9).ustr(u"hi");
            CombatSpamData back3;
            Archive::ReadIterator it3(e3.v.data(), e3.v.size());
            try
            {
                back3.unpack(it3);
                check(it3.getSize() == 0 && back3.text == u"hi" && back3.stringId.textIndex == 0, "CombatSpam: unpack tests the StringId with index 0");
                Bytes e3repack;
                e3repack.u64(1).u64(2).u64(3).u32(4).stringId("cbt_spam", 0, "").u8(9).ustr(u"hi");
                check(packed(back3) == e3repack.v, "CombatSpam: re-pack carries the index 0 of the original's object");
            }
            catch (const Archive::ReadException &)
            {
                check(false, "CombatSpam: unpack tests the StringId with index 0");
            }
            // the matching pack output (no message) is unreadable for that unpack
            CombatSpamData packOnly;
            packOnly.attacker = 1; packOnly.defender = 2; packOnly.weapon = 3; packOnly.damage = 4; packOnly.flags = 9;
            packOnly.stringId.table = "cbt_spam"; packOnly.stringId.textIndex = 7; packOnly.text = u"not packed";
            Bytes e4;
            e4.u64(1).u64(2).u64(3).u32(4).stringId("cbt_spam", 7, "").u8(9);
            check(packed(packOnly) == e4.v, "CombatSpam: pack tests the StringId with its own index");
            bool threw4 = false;
            try
            {
                CombatSpamData back4;
                Archive::ReadIterator it4(e4.v.data(), e4.v.size());
                back4.unpack(it4);
            }
            catch (const Archive::ReadException &)
            {
                threw4 = true;
            }
            check(threw4, "CombatSpam: unpack of that pack output reads past the end");
        }
        {
            DraftSlotsData d, back;
            d.tool = 1; d.manufactureSchematic = 2; d.prototype = 3; d.volume = 4; d.canManufacture = 1;
            DraftSlotEntry s0, s1;
            s0.name.table = "craft"; s0.name.text = "a"; s0.flag = 5;
            DraftSlotEntry::Option o0;
            o0.name.text = "n"; o0.text = u"t"; o0.type = 0; o0.value = 10;
            s0.options.push_back(o0);
            s0.resource = "not on the wire";
            s1.name.table = "craft"; s1.name.text = "b";
            DraftSlotEntry::Option o1 = o0;
            o1.type = 2; // type 1 or 2 -> the resource string follows
            s1.options.push_back(o1);
            s1.resource = "iron";
            d.slots = {s0, s1};
            Bytes e;
            e.u64(1).u64(2).u64(3).u32(4).u8(1).u32(2);
            e.stringId("craft", 0, "a").u8(5).u32(1).stringId("", 0, "n").ustr(u"t").u8(0).u32(10);
            e.stringId("craft", 0, "b").u8(0).u32(1).stringId("", 0, "n").ustr(u"t").u8(2).u32(10).str("iron");
            expectWire("DraftSlots (conditional resource string)", d, e, back);
            check(back.slots.size() == 2 && back.slots[0].resource.empty() && back.slots[1].resource == "iron", "DraftSlots values");
        }
        {
            ResourceWeightsData d, back;
            d.schematicCrc = 0xAABBCCDD; d.value = 5;
            d.assemblyWeights = {{{3, 7}, {15, 1}}, {}};
            d.resourceMaxWeights = {{{2, 9}}};
            Bytes e;
            e.u32(0xAABBCCDD).u32(5).u8(2).u8(2).u8(0x37).u8(0xF1).u8(0).u8(1).u8(1).u8(0x29);
            expectWire("ResourceWeights (nibble packed)", d, e, back);
            check(back.assemblyWeights.size() == 2 && back.assemblyWeights[0][1].attribute == 15 && back.assemblyWeights[0][1].weight == 1, "ResourceWeights nibbles");
        }
        {
            StartNpcConversationData d, back;
            d.npc = 9; d.flag = 1; d.text = std::string(70000, 'x'); d.value = 3;
            Bytes e;
            e.u64(9).u8(1).str(d.text).u32(3); // length >= 0xFFFF -> 0xFFFF escape + u32
            expectWire("StartNpcConversation (long string escape)", d, e, back);
            check(e.v[9] == 0xFF && e.v[10] == 0xFF, "escape bytes");
        }
        {
            HarvesterResourceDataData d, back;
            d.harvester = 5;
            d.resources.push_back({6, "name", "class", 1});
            Bytes e;
            e.u64(5).u32(1).u64(6).str("name").str("class").u8(1);
            expectWire("HarvesterResourceData", d, e, back);
        }
        {
            MissionListResponseData d, back;
            d.byte0 = 1; d.byte1 = 2;
            MissionListResponseData::Entry en;
            en.missionIndex = 3; en.title = u"T"; en.description = u"D"; en.type.table = "m"; en.type.text = "x"; en.level = 4;
            en.planet = "tatooine"; en.location = u"L"; en.creator = 5; en.creatorName = u"C"; en.reward = 6; en.spawnType = "s"; en.npcName = u"N";
            en.difficulty.table = "d";
            d.entries.push_back(en);
            Bytes e;
            e.u8(1).u8(2).u32(1).u32(3).ustr(u"T").ustr(u"D").stringId("m", 0, "x").u32(4).str("tatooine").ustr(u"L").u64(5).ustr(u"C").u32(6).str("s").ustr(u"N").stringId("d", 0, "");
            expectWire("MissionListResponse", d, e, back);
        }
        {
            ForwardNpcConversationData d, back;
            d.stringId.table = "conv"; d.stringId.text = "k";
            d.prose.stringId.table = "p"; d.prose.actor.id = 1; d.prose.actor.text = u"a"; d.prose.target.stringId.text = "t";
            d.prose.digitInteger = 7; d.prose.digitFloatBits = 0x3F800000; d.prose.complexGrammar = 1;
            d.text = u"fwd";
            Bytes e;
            e.stringId("conv", 0, "k").stringId("p", 0, "");
            e.u64(1).stringId("", 0, "").ustr(u"a");
            e.u64(0).stringId("", 0, "t").ustr(u"");
            e.u64(0).stringId("", 0, "").ustr(u"");
            e.u32(7).u32(0x3F800000).u8(1).ustr(u"fwd");
            expectWire("ForwardNpcConversation (ProsePackage)", d, e, back);
        }
        {
            CommandQueueRemoveData d, back;
            d.sequenceId = 8; d.timer = 1.5f; d.flags = 2; d.state = 3;
            Bytes e;
            e.u32(8).f32(1.5f).u32(2).u32(3);
            expectWire("CommandQueueRemove", d, e, back);
        }
        {
            NetworkIdAndTransformData d, back;
            d.networkId = 77;
            d.transform.rotation = {0.1f, 0.2f, 0.3f, 0.9f};
            d.transform.position.x = 1; d.transform.position.y = 2; d.transform.position.z = 3;
            Bytes e;
            e.u64(77).f32(0.1f).f32(0.2f).f32(0.3f).f32(0.9f).f32(1).f32(2).f32(3);
            expectWire("NetworkIdAndTransform", d, e, back);
        }
        {
            EmptyPayloadData d(0xE1), back(0xE1);
            expectWire("Empty payload", d, Bytes(), back);
        }
        {
            ImageDesignChangeData d, back;
            d.designer = 1; d.recipient = 2; d.terminal = 3; d.flag0 = 4; d.hairData = "h"; d.customizationData = "cd";
            d.value0 = 5; d.value1 = 6; d.value2 = 7; d.value3 = 8; d.flag1 = 9; d.value4 = 10; d.flag2 = 11;
            d.value5 = 12; d.value6 = 13; d.value7 = 14; d.value8 = 15;
            d.morphParameters = {{"a", 1}, {"b", -2}};
            d.indexParameters = {{"c", 3}};
            d.holoemote = "hx";
            Bytes e;
            e.u64(1).u64(2).u64(3).u8(4).str("h").str("cd").u32(5).u32(6).u32(7).u32(8).u8(9).u32(10).u8(11).u32(12).u32(13).u32(14).u32(15);
            e.u32(2).str("a").u32(1).str("b").u32(0xFFFFFFFE).u32(1).str("c").u32(3).str("hx");
            expectWire("ImageDesignChange", d, e, back);
        }
        {
            MatchMakingCharacterResultsData d, back;
            MatchMakingCharacterResultsData::Result r;
            r.values = {1, 2, 3, 4};
            r.name = u"Ab"; r.value = 9; r.text0 = "a"; r.text1 = "b"; r.text2 = "c"; r.text3 = "d";
            d.results.push_back(r);
            Bytes e;
            e.u32(1).u32(4).u32(1).u32(2).u32(3).u32(4).ustr(u"Ab").u32(9).str("a").str("b").str("c").str("d");
            expectWire("MatchMakingCharacterResults (128-bit id as 4 words)", d, e, back);
        }
        {
            DroidCommandProgrammingData d, back;
            d.commands = {"x", "yy"};
            d.chipsA = {1};
            d.chipsB = {2, 3};
            d.droid = 4;
            Bytes e;
            e.u32(2).str("x").str("yy").u32(1).u64(1).u32(2).u64(2).u64(3).u64(4);
            expectWire("DroidCommandProgramming", d, e, back);
        }
        {
            CraftCustomizationData d, back;
            d.name = u"nm"; d.flag = 1; d.appearanceIndex = 2;
            d.properties = {{3, 4}, {5, 6}};
            Bytes e;
            e.ustr(u"nm").u8(1).u32(2).u8(2).u32(3).u32(4).u32(5).u32(6);
            expectWire("CraftCustomization", d, e, back);
        }
        {
            // the unpack sign-extends the property count: 0x80 reads no properties, the 8 bytes after stay unread
            CraftCustomizationData back;
            Bytes e;
            e.ustr(u"nm").u8(1).u32(2).u8(0x80).u32(3).u32(4);
            Archive::ReadIterator it(e.v.data(), e.v.size());
            back.unpack(it);
            check(back.properties.empty() && it.getSize() == 8, "CraftCustomization: count byte >= 0x80 is negative in the original unpack");
        }
        {
            // the unpacks reuse one slot temporary: a slot without the resource on the wire keeps the previous one
            DraftSlotsData back;
            Bytes e;
            e.u64(1).u64(2).u64(3).u32(4).u8(1).u32(3);
            e.stringId("craft", 0, "a").u8(0).u32(1).stringId("", 0, "n").ustr(u"t").u8(1).u32(10).str("iron");
            e.stringId("craft", 0, "b").u8(0).u32(1).stringId("", 0, "n").ustr(u"t").u8(0).u32(10);
            e.stringId("craft", 0, "c").u8(0).u32(0);
            Archive::ReadIterator it(e.v.data(), e.v.size());
            back.unpack(it);
            check(it.getSize() == 0 && back.slots.size() == 3 && back.slots[1].resource == "iron" && back.slots[2].resource == "iron",
                  "DraftSlots: resource carried from the previous slot (reused unpack temporary)");
            check(packed(back) == e.v, "DraftSlots: carried resource is not re-packed");
        }
        {
            // unpack: a NaN quaternion component makes the rotation the identity, the position is kept
            NetworkIdAndTransformData back;
            Bytes e;
            e.u64(77).f32(0.1f).f32(std::numeric_limits<float>::quiet_NaN()).f32(0.3f).f32(0.9f).f32(1).f32(2).f32(3);
            Archive::ReadIterator it(e.v.data(), e.v.size());
            back.unpack(it);
            const NetQuaternion &q = back.transform.rotation;
            check(it.getSize() == 0 && q.w == 1.0f && q.x == 0.0f && q.y == 0.0f && q.z == 0.0f && back.transform.position.z == 3.0f,
                  "NetworkIdAndTransform: NaN rotation -> identity");
        }
        {
            QuestTaskCounterData c, cb;
            c.questName = "q"; c.taskId = 1; c.text = u"t"; c.value0 = 2; c.value1 = 3;
            Bytes e;
            e.str("q").u32(1).ustr(u"t").u32(2).u32(3);
            expectWire("QuestTaskCounter", c, e, cb);
            QuestTaskTimerData t, tb;
            t.questName = "q"; t.taskId = 1; t.text = u"t"; t.value0 = 2;
            Bytes e2;
            e2.str("q").u32(1).ustr(u"t").u32(2);
            expectWire("QuestTaskTimer", t, e2, tb);
        }
        {
            UpdateShipOnCollisionData d, back;
            for (int i = 0; i < 3; ++i) { d.deltaToMove[i] = float(i + 1); d.newVelocity[i] = float(-i); }
            d.clampedStrengthOfImpact = 0.25f;
            Bytes e;
            e.f32(1).f32(2).f32(3).f32(0).f32(-1).f32(-2).f32(0.25f);
            expectWire("UpdateShipOnCollision", d, e, back);
        }
        {
            // truncated input must throw rather than read garbage
            NpcConversationResponsesData d;
            Bytes e;
            e.u8(2).ustr(u"only one");
            Archive::ReadIterator it(e.v.data(), e.v.size());
            bool threw = false;
            try { d.unpack(it); } catch (const Archive::ReadException &) { threw = true; }
            check(threw, "truncated NpcConversationResponses throws");
            // a hostile element count cannot allocate
            MissionListResponseData m;
            Bytes h;
            h.u8(0).u8(0).u32(0x7FFFFFFF);
            Archive::ReadIterator it2(h.v.data(), h.v.size());
            threw = false;
            try { m.unpack(it2); } catch (const Archive::ReadException &) { threw = true; }
            check(threw, "hostile list count throws");
        }
    }

    // ---- 3. factory -----------------------------------------------------------------------------------------------------
    void testFactory()
    {
        std::printf("[factory]\n");
        size_t n = 0;
        const ControllerPayloadInfo *table = controllerPayloadTable(n);
        int known = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const ControllerPayloadInfo &e = table[i];
            // 64 zero bytes parse as an all-empty/zero payload for most layouts; layouts needing more fail with ReadException,
            // so feed a stream of zero bytes long enough for every record (the largest fixed part is far below 4 KB)
            std::vector<uint8_t> zeros(4096, 0);
            Archive::ReadIterator it(zeros.data(), zeros.size());
            std::unique_ptr<ControllerMessageData> d;
            try
            {
                d = unpackControllerData(e.id, it);
            }
            catch (const Archive::ReadException &)
            {
                check(false, "zero stream unpacks");
                continue;
            }
            const bool ok = d && d->isKnown() && d->getMessageId() == e.id && std::strcmp(d->getName(), controllerMessageName(e.id)) == 0 &&
                            controllerMessageName(e.id)[0] != 0;
            if (!ok)
                std::printf("  id 0x%X: factory result wrong (known=%d, id=%d, name '%s')\n", e.id, d ? d->isKnown() : -1, d ? d->getMessageId() : -1, d ? d->getName() : "");
            check(ok, "factory builds a known payload with the registered id and name");
            known += ok;
            // the payload packs back to a prefix of what it consumed (all-zero input: lengths/counts are zero)
            if (d)
            {
                Archive::ByteStream out;
                d->pack(out);
                check(out.getSize() <= zeros.size() - it.getSize() + 64, "repacked size is bounded");
            }
        }
        std::printf("  %d / %zu ids build a known payload\n", known, n);
        Archive::ReadIterator none(nullptr, 0);
        auto unk = unpackControllerData(0x7777, none);
        check(unk && !unk->isKnown(), "unregistered id -> UnknownControllerData");
    }
}

int main()
{
    testRegistry();
    testLayouts();
    testFactory();
    std::printf("\ncontroller_payload_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
