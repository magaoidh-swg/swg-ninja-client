// manufacture_unit_test -- behaviour tests of the manufacture schematic classes that do not need the client assets:
// ManufactureSchematicObject, ClientManufactureSchematicSynchronizedUi, MessageQueueCraftFillSlot and DraftSchematicGroupManager.
//
// The expected bytes are written by an INDEPENDENT encoder in this file from the server side layouts of the MSCO baselines (the server's
// ManufactureSchematicObjectMessage3 / Message6 / Message7 and the CraftingSession delta writers) -- never produced by the code under test.
#include "TestHarness.h"

#include "ClientManufactureSchematicObjectTemplate.h"
#include "ClientManufactureSchematicSynchronizedUi.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "ConfigFile.h"
#include "ConfigSharedGame.h"
#include "Controller.h"
#include "CrcString.h"
#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "DraftSchematicGroupManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "ManufactureExternals.h"
#include "ManufactureSchematicObject.h"
#include "MessageQueueCraftFillSlot.h"
#include "ObjectTemplateList.h"
#include "PerThreadData.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    typedef ManufactureSchematicObject MSO;
    typedef ClientManufactureSchematicSynchronizedUi SUI;

    ClientManufactureSchematicObjectTemplate *g_template = 0;   // a template without a file: every parameter is 'not loaded'

    // ---- captured Warning() output
    std::vector<std::string> g_warnings;
    void captureSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            g_warnings.push_back(text);
    }
    bool warned(const char *needle)
    {
        for (size_t i = 0; i < g_warnings.size(); ++i)
            if (g_warnings[i].find(needle) != std::string::npos)
                return true;
        return false;
    }

    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    // ---- the independent writer: the primitives of the server's baseline packets ------------------------------------------------------------
    struct W
    {
        std::vector<uint8_t> b;
        void u8(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); }
        void u16(uint32_t v) { u8(v & 0xff); u8((v >> 8) & 0xff); }
        void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
        void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
        void u64(uint64_t v) { u32(static_cast<uint32_t>(v)); u32(static_cast<uint32_t>(v >> 32)); }
        void f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); }
        void ascii(const std::string &s) { u16(static_cast<uint32_t>(s.size())); for (size_t i = 0; i < s.size(); ++i) u8(static_cast<uint8_t>(s[i])); }
        void unicode(const std::string &s) { u32(static_cast<uint32_t>(s.size())); for (size_t i = 0; i < s.size(); ++i) u16(static_cast<uint8_t>(s[i])); }
        void stringId(const std::string &file, const std::string &name) { ascii(file); u32(0); ascii(name); }
        Archive::ByteStream stream() const { return Archive::ByteStream(b.empty() ? 0 : &b[0], b.size()); }
    };

    // ---- MSCO 3 exactly as ManufactureSchematicObjectMessage3(manufactureSchematic, playerName) writes it ---------------------------------------
    //   complexity, object name string id, custom name, volume (data size), count (manufacturing limit), then the map { 1 entry } of attributes,
    //   the creator name, items per container, manufacture time
    W makeMsco3(float complexity, const char *customName, int volume, int count, const char *creator, int itemsPerContainer, float manufactureTime, int opCount = 9)
    {
        W w;
        w.u16(static_cast<uint32_t>(opCount));
        w.f32(complexity);
        w.stringId("string_id_table", "");   // Core3 sends the default string id table with an empty key
        w.unicode(customName);
        w.i32(volume);
        w.i32(count);
        w.u32(1);                            // map entry count
        w.u32(1);                            // update counter
        w.u8(0);                             // ADD
        w.stringId("crafting", "complexity");
        w.f32(complexity);
        w.unicode(creator);
        w.i32(itemsPerContainer);
        w.f32(manufactureTime);
        return w;
    }

    // ---- MSCO 6: authServerProcessId, appearance data, custom appearance, draft crc, isCrafting (bool), change signal (byte)
    W makeMsco6(uint32_t draftCrc, bool crafting, const char *appearanceData = "", const char *customAppearance = "", int opCount = 6)
    {
        W w;
        w.u16(static_cast<uint32_t>(opCount));
        w.u32(0x76);
        w.ascii(appearanceData);
        w.ascii(customAppearance);
        w.u32(draftCrc);
        w.u8(crafting ? 1 : 0);
        w.u8(0);
        return w;
    }

    // ---- MSCO 7 (the synchronized ui): 21 operands in the order of ManufactureSchematicImplementation::sendTo
    void vecHeader(W &w, size_t count, uint32_t updateCount = 0) { w.u32(static_cast<uint32_t>(count)); w.u32(updateCount); }

    W makeMsco7()
    {
        W w;
        w.u16(21);
        // 0 slot names
        vecHeader(w, 2); w.stringId("craft_weapon_ingredients", "slot_a"); w.stringId("craft_weapon_ingredients", "slot_b");
        // 1 slot types
        vecHeader(w, 2); w.i32(4); w.i32(1);
        // 2 slot ingredients (vector of vector of ids)
        vecHeader(w, 2); w.u32(2); w.u64(0x1122334455667788ull); w.u64(5); w.u32(0);
        // 3 slot ingredient counts
        vecHeader(w, 2); w.u32(2); w.i32(10); w.i32(20); w.u32(0);
        // 4 slot complexity
        vecHeader(w, 2); w.f32(1.5f); w.f32(0.25f);
        // 5 slot draft option
        vecHeader(w, 2); w.i32(2); w.i32(-1);
        // 6 slot draft index
        vecHeader(w, 2); w.i32(0); w.i32(1);
        // 7 slot ingredients changed (signal byte)
        w.u8(0);
        // 8 attribute names
        vecHeader(w, 3); w.stringId("crafting", "attr_one"); w.stringId("crafting", "attr_two"); w.stringId("crafting", "attr_three");
        // 9 attribute values, 10 min, 11 max, 12 resource max
        vecHeader(w, 3); w.f32(0.5f); w.f32(0.25f); w.f32(0.75f);
        vecHeader(w, 3); w.f32(0.0f); w.f32(0.1f); w.f32(0.2f);
        vecHeader(w, 3); w.f32(1.0f); w.f32(0.9f); w.f32(0.8f);
        vecHeader(w, 3); w.f32(0.9f); w.f32(0.8f); w.f32(0.7f);
        // 13 custom names, 14 index, 15 min, 16 max
        vecHeader(w, 2); w.ascii("color_a"); w.ascii("color_b");
        vecHeader(w, 2); w.i32(3); w.i32(4);
        vecHeader(w, 2); w.i32(0); w.i32(1);
        vecHeader(w, 2); w.i32(10); w.i32(20);
        // 17 customization changed (signal byte)
        w.u8(0);
        // 18 experiment mod
        w.f32(1.25f);
        // 19 appearances
        vecHeader(w, 3); w.ascii("object/tangible/a.iff"); w.ascii("object/tangible/b.iff"); w.ascii("object/tangible/c.iff");
        // 20 ready
        w.u8(0);
        return w;
    }

    // a delta stream: u16 operand count, then (u16 index, payload) for each changed operand
    struct D
    {
        W w;
        unsigned count;
        D() : count(0) {}
        void begin(unsigned index) { ++count; w.u16(index); }
        Archive::ByteStream stream() const
        {
            W out;
            out.u16(count);
            out.b.insert(out.b.end(), w.b.begin(), w.b.end());
            return out.stream();
        }
    };

    std::vector<uint8_t> bytesOf(const Archive::ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }

    // ---- listeners for the four notifications
    template <class Msg>
    struct Listener : public MessageDispatch::Transceiver<const MSO &, Msg>
    {
        Listener() : count(0), last(0) { this->listenForAny(); }
        virtual void receiveMessage(const MSO &o) { ++count; last = &o; }
        int count;
        const MSO *last;
    };

    // ---- tests ------------------------------------------------------------------------------------------------------------------------------

    void testPackages()
    {
        std::printf("-- package registration and the MSCO 3 / MSCO 6 baselines\n");
        ClientObjectExternals::resetHooks();
        std::printf("  ctor\n");
        MSO *o = new MSO(g_template);
        std::printf("  ctor done\n");

        // IntangibleObject: shared = ClientObject's 4 + count; this class adds 4 (shared) and 5 (shared np); np has ClientObject's authServerProcessId first
        CHECK_EQ(o->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(9));
        CHECK_EQ(o->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(6));
        CHECK(o->getCustomizationAppearance() == -1);           // +0x3bc
        CHECK(o->getClientSynchronizedUi() == 0);
        CHECK_EQ(o->getIngredientCount(), 0);                    // no ui: every forwarder returns its neutral value
        CHECK(!o->isReadyToCraft());

        std::printf("  forwarders ok\n");
        o->setNetworkId(NetworkId(1234567890123LL));
        o->beginBaselines();
        Archive::ByteStream p3 = makeMsco3(14.5f, "Fancy Thing", 3, 7, "Tester", 25, 8.0f).stream();
        Archive::ReadIterator r3 = p3.begin();
        o->applyBaselines(ClientObject::PI_shared, r3);
        CHECK_EQ(r3.getSize(), static_cast<size_t>(0));
        CHECK_EQ(o->getComplexity(), 14.5f);
        CHECK(o->getObjectName() == wide("Fancy Thing"));
        CHECK_EQ(o->getVolume(), 3);
        CHECK_EQ(o->getCount(), 7);                              // IntangibleObject +0x288
        CHECK(o->getCreatorName() == wide("Tester"));
        CHECK_EQ(o->getItemsPerContainer(), 25);
        CHECK_EQ(o->getManufactureTime(), 8.0f);
        CHECK_EQ(o->getAttributes().size(), static_cast<size_t>(1));
        const std::map<StringId, float>::const_iterator attr = o->getAttributes().find(StringId("crafting", "complexity"));
        CHECK(attr != o->getAttributes().end() && attr->second == 14.5f);

        // the package packs back to the very bytes the server sent
        {
            Archive::ByteStream again;
            o->getPackage(ClientObject::PI_shared)->pack(again);
            CHECK(bytesOf(again) == bytesOf(p3));
        }

        // MSCO 6 as sent for a schematic that is not in a crafting session: draft crc 0x1234ABCD is unknown to the (empty) object template list
        g_warnings.clear();
        Listener<MSO::Messages::ChangeSignal> change;
        Archive::ByteStream p6 = makeMsco6(0x1234ABCDu, false).stream();
        Archive::ReadIterator r6 = p6.begin();
        o->applyBaselines(ClientObject::PI_sharedNp, r6);
        CHECK_EQ(r6.getSize(), static_cast<size_t>(0));
        CHECK_EQ(o->getAuthServerProcessId(), 0x76ul);
        CHECK_EQ(o->getDraftSchematicSharedTemplate(), 0x1234ABCDu);
        CHECK(o->getCustomAppearanceName().empty() && o->getCustomAppearanceData().empty());
        CHECK(!o->isCrafting());
        // the crc changed, no custom appearance: the template is looked up; it is unknown -> warning, appearance cleared, ChangeSignal emitted
        CHECK(warned("invalid draft schematic for manf schem: 305441741"));
        CHECK(o->getAppearance() == 0);
        CHECK_EQ(change.count, 1);
        {
            Archive::ByteStream again;
            o->getPackage(ClientObject::PI_sharedNp)->pack(again);
            CHECK(bytesOf(again) == bytesOf(p6));
        }

        // the same crc again: no callback (unpack only calls when the value really changed)
        g_warnings.clear();
        Archive::ReadIterator r6b = p6.begin();
        o->applyBaselines(ClientObject::PI_sharedNp, r6b);
        CHECK_EQ(change.count, 1);
        CHECK(g_warnings.empty());

        // the server's operand count (0x07 in Core3's MSCO 6) is read and ignored: the members are unpacked in registration order
        {
            MSO *o2 = new MSO(g_template);
            Archive::ByteStream core3 = makeMsco6(0, true, "", "", 7).stream();
            Archive::ReadIterator rc = core3.begin();
            o2->applyBaselines(ClientObject::PI_sharedNp, rc);
            CHECK_EQ(rc.getSize(), static_cast<size_t>(0));
            CHECK(o2->isCrafting());
            delete o2;
        }
        delete o;
    }

    void testEndBaselinesAndUi()
    {
        std::printf("-- endBaselines and the synchronized ui\n");
        ClientObjectExternals::resetHooks();
        static std::vector<uint32_t> s_crcs;
        static std::vector<NetworkId> s_targets;
        static std::vector<Unicode::String> s_params;
        s_crcs.clear(); s_targets.clear(); s_params.clear();
        ClientObjectExternals::hooks().enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params)
        {
            s_crcs.push_back(crc); s_targets.push_back(target); s_params.push_back(params);
        };

        // not crafting: no ui, no command
        {
            MSO *o = new MSO(g_template);
            o->setNetworkId(NetworkId(77));
            o->beginBaselines();
            Archive::ByteStream p6 = makeMsco6(0, false).stream();
            Archive::ReadIterator r = p6.begin();
            o->applyBaselines(ClientObject::PI_sharedNp, r);
            o->endBaselines();
            CHECK(o->getClientSynchronizedUi() == 0);
            CHECK(s_crcs.empty());
            delete o;
        }

        MSO *o = new MSO(g_template);
        o->setNetworkId(NetworkId(1234567890123LL));
        o->beginBaselines();
        Archive::ByteStream p6 = makeMsco6(0, true).stream();
        Archive::ReadIterator r6 = p6.begin();
        o->applyBaselines(ClientObject::PI_sharedNp, r6);
        o->endBaselines();
        CHECK(o->isInitialized());
        CHECK(o->getClientSynchronizedUi() != 0);
        CHECK_EQ(s_crcs.size(), static_cast<size_t>(1));
        if (s_crcs.size() == 1)
        {
            CHECK_EQ(s_crcs[0], CrcString::normalizeAndCalculate("synchronizedUiListen"));
            CHECK(s_targets[0] == NetworkId(1234567890123LL));
            CHECK(s_params[0].empty());
        }

        SUI *ui = static_cast<SUI *>(o->getClientSynchronizedUi());
        CHECK(ui->getOwner() == o);
        CHECK_EQ(ui->getUiPackageForTesting().getVariableCount(), static_cast<size_t>(21));
        CHECK_EQ(o->getIngredientCount(), 0);

        Listener<MSO::Messages::ChangeSignal> change;
        Listener<MSO::Messages::Ingredients> ingredients;
        Listener<MSO::Messages::Ready> ready;
        Listener<MSO::Messages::Customization> customization;

        Archive::ByteStream p7 = makeMsco7().stream();
        Archive::ReadIterator r7 = p7.begin();
        ui->applyBaselines(r7);
        CHECK_EQ(r7.getSize(), static_cast<size_t>(0));
        // baselines are values, no signal bytes changed: nothing is emitted
        CHECK_EQ(change.count + ingredients.count + ready.count + customization.count, 0);

        // ---- ingredients
        CHECK_EQ(o->getIngredientCount(), 2);
        CHECK(o->isReadyToCraft());
        Crafting::IngredientSlot slot;
        CHECK(o->getIngredient(0, slot));
        CHECK(slot.ingredientType == Crafting::IT_resourceClass);
        CHECK(slot.name == StringId("craft_weapon_ingredients", "slot_a"));
        CHECK_EQ(slot.complexity, 1.5f);
        CHECK_EQ(slot.draftSlotOption, 2);
        CHECK_EQ(slot.draftSlotIndex, 0);
        CHECK_EQ(slot.ingredients.size(), static_cast<size_t>(2));
        if (slot.ingredients.size() == 2)
        {
            CHECK(slot.ingredients[0]->ingredient == NetworkId(0x1122334455667788ll) && slot.ingredients[0]->count == 10);
            CHECK(slot.ingredients[1]->ingredient == NetworkId(5) && slot.ingredients[1]->count == 20);
            CHECK(slot.ingredients[0]->source == NetworkId::cms_invalid && slot.ingredients[0]->xpType == 0);
        }
        // a later call replaces the ingredient list, it does not append
        CHECK(o->getIngredient(1, slot));
        CHECK(slot.ingredientType == Crafting::IT_item && slot.name == StringId("craft_weapon_ingredients", "slot_b"));
        CHECK_EQ(slot.complexity, 0.25f);
        CHECK_EQ(slot.draftSlotOption, -1);
        CHECK_EQ(slot.draftSlotIndex, 1);
        CHECK(slot.ingredients.empty());
        CHECK(!o->getIngredient(2, slot));
        CHECK(!o->getIngredient(-1, slot));
        CHECK(o->getIngredient(StringId("craft_weapon_ingredients", "slot_b"), slot) && slot.draftSlotIndex == 1);
        CHECK(o->getIngredient(StringId("craft_weapon_ingredients", "slot_a"), slot) && slot.draftSlotIndex == 0);
        CHECK(!o->getIngredient(StringId("craft_weapon_ingredients", "slot_c"), slot));

        // ---- experimentation
        CHECK_EQ(o->getExperimentMod(), 1.25f);
        CHECK_EQ(o->getExperimentAttribCount(), 3);
        StringId an; float mn = -9, mx = -9, rm = -9, cur = -9;
        CHECK(o->getExperimentAttribData(1, an, mn, mx, rm, cur));
        CHECK(an == StringId("crafting", "attr_two"));
        CHECK(mn == 0.1f && mx == 0.9f && rm == 0.8f && cur == 0.25f);
        CHECK(!o->getExperimentAttribData(3, an, mn, mx, rm, cur));
        CHECK(!o->getExperimentAttribData(-1, an, mn, mx, rm, cur));

        // ---- customization
        CHECK_EQ(o->getCustomizationCount(), 2);
        std::string name; int minI = -1, idx = -1, maxI = -1;
        CHECK(o->getCustomizationInfo(1, name, minI, idx, maxI));
        CHECK(name == "color_b" && minI == 1 && idx == 4 && maxI == 20);
        CHECK(o->getCustomizationValue(0, idx) && idx == 3);
        CHECK(!o->getCustomizationInfo(2, name, minI, idx, maxI));
        CHECK(!o->getCustomizationValue(-1, idx));
        CHECK_EQ(o->getCustomAppearanceCount(), 3);
        std::string app;
        CHECK(o->getCustomAppearanceName(2, app) && app == "object/tangible/c.iff");
        CHECK(!o->getCustomAppearanceName(3, app) && !o->getCustomAppearanceName(-1, app));
        CHECK(app == "object/tangible/c.iff");   // a failed call leaves the string alone
        CHECK(!o->setCustomizationAppearance(3));
        CHECK_EQ(o->getCustomizationAppearance(), -1);
        CHECK(o->setCustomizationAppearance(1));
        CHECK_EQ(o->getCustomizationAppearance(), 1);

        // ---- local customization changes go to the index vector and become a delta
        CHECK(!o->setCustomizationInfo(2, 1) && !o->setCustomizationInfo(-1, 1) && !o->setCustomizationInfo(std::string("nope"), 1));
        CHECK(o->setCustomizationInfo(std::string("color_b"), 15));
        CHECK(o->getCustomizationValue(1, idx) && idx == 15);
        {
            Archive::ByteStream d;
            ui->getUiPackageForTesting().packDeltas(d);
            W want;
            want.u16(1);          // one dirty operand
            want.u16(14);         // m_customIndex
            want.u32(1);          // one command
            want.u32(1);          // baseline command count after the change
            want.u8(2);           // SET
            want.u16(1);
            want.i32(15);
            CHECK(bytesOf(d) == want.b);
        }
        CHECK(o->setCustomizationInfo(0, 9));
        ui->getUiPackageForTesting().clearDeltas();

        // ---- deltas from the server: ingredients-changed signal, customization index set, ready
        D d;
        d.begin(7); d.w.u8(1);
        d.begin(14); d.w.u32(1); d.w.u32(3); d.w.u8(2); d.w.u16(0); d.w.i32(6);   // SET index 0 := 6 (target baseline count 3: applied)
        d.begin(17); d.w.u8(1);
        d.begin(20); d.w.u8(1);
        Archive::ByteStream ds = d.stream();
        Archive::ReadIterator dr = ds.begin();
        ui->applyDeltas(dr);
        CHECK_EQ(dr.getSize(), static_cast<size_t>(0));
        CHECK_EQ(change.count, 1);            // onIngredientsChanged: ChangeSignal first ...
        CHECK_EQ(ingredients.count, 1);       // ... then Ingredients
        CHECK_EQ(ready.count, 1);             // onReady
        CHECK_EQ(customization.count, 0);     // onCustomizationChanged is empty in this build: nothing is emitted
        CHECK(ui->isReadyForTesting());
        CHECK(o->getCustomizationValue(0, idx) && idx == 6);
        CHECK(change.last == o && ingredients.last == o && ready.last == o);

        // the same ready value again is not a change: no second emission
        D d2;
        d2.begin(20); d2.w.u8(1);
        Archive::ByteStream ds2 = d2.stream();
        Archive::ReadIterator dr2 = ds2.begin();
        ui->applyDeltas(dr2);
        CHECK_EQ(ready.count, 1);

        // a new baseline replaces everything and does not touch the callback variables' signals (unchanged values)
        Archive::ByteStream p7b = makeMsco7().stream();
        Archive::ReadIterator r7b = p7b.begin();
        ui->applyBaselines(r7b);
        CHECK_EQ(o->getIngredientCount(), 2);
        CHECK_EQ(o->getCustomizationCount(), 2);

        // setClientSynchronizedUi twice: the second call clears the first with a warning in the original; here the ui is simply replaced by the
        // virtual createSynchronizedUi of a NEW baseline cycle (endBaselines again)
        o->endBaselines();
        CHECK(o->getClientSynchronizedUi() != 0);
        delete o;
    }

    void testFillSlot()
    {
        std::printf("-- transferToSlot / MessageQueueCraftFillSlot\n");
        ClientObjectExternals::resetHooks();
        MSO *o = new MSO(g_template);
        o->transferToSlot(NetworkId(99), 3, 2, 17);        // no player: nothing happens

        static Object *s_player = 0;
        ClientObject *player = new ClientObject(g_template);
        Controller *controller = new Controller(player);
        player->setController(controller);
        s_player = player;
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return s_player; };
        CHECK_EQ(controller->getNumberOfMessages(), 0);

        o->transferToSlot(NetworkId(0x0102030405060708ll), 3, 2, 17);
        CHECK_EQ(controller->getMessageQueue()->getNumberOfPendingMessages(), 1);   // appended to the write list ...
        controller->getMessageQueue()->beginFrame();                                // ... and visible after the next frame
        CHECK_EQ(controller->getNumberOfMessages(), 1);
        int message = 0; float value = -1; uint32_t flags = 0; MessageQueue::Data *data = 0;
        controller->getMessage(0, &message, &value, &data, &flags);
        CHECK_EQ(message, 0x107);
        CHECK_EQ(value, 0.0f);
        CHECK_EQ(flags, 0x83u);                           // send | reliable | to the server
        const MessageQueueCraftFillSlot *fill = dynamic_cast<const MessageQueueCraftFillSlot *>(data);
        CHECK(fill != 0);
        if (fill)
        {
            CHECK(fill->getIngredient() == NetworkId(0x0102030405060708ll));
            CHECK_EQ(fill->getSlot(), 3);
            CHECK_EQ(fill->getOption(), 2);
            CHECK_EQ(static_cast<int>(fill->getSequence()), 17);
        }
        controller->clearMessageAndData(0);
        delete o;
        delete player;           // the object deletes its controller
        s_player = 0;
        ClientObjectExternals::resetHooks();
    }

    void testAttributeMap()
    {
        std::printf("-- the attribute map AutoDeltaMap<StringId, float>: keys with equal tables, empty tables and repeated keys\n");
        W w;
        w.u32(4); w.u32(1);
        w.u8(0); w.ascii("craft"); w.u32(0); w.ascii("complexity"); w.f32(-2.0f);
        w.u8(0); w.ascii("crafting"); w.u32(0); w.ascii("a"); w.f32(0.0f);
        w.u8(0); w.ascii(""); w.u32(0); w.ascii("complexity"); w.f32(-2.0f);
        w.u8(0); w.ascii("crafting"); w.u32(0); w.ascii("complexity"); w.f32(14.5f);
        Archive::AutoDeltaMap<StringId, float> map;
        Archive::ByteStream bs(&w.b[0], w.b.size());
        Archive::ReadIterator it = bs.begin();
        map.unpack(it);
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
        CHECK_EQ(map.size(), static_cast<size_t>(4));
        CHECK_EQ(map.getBaselineCommandCount(), static_cast<size_t>(1));
        Archive::ByteStream again;
        map.pack(again);
        // packed in key order: the empty table first, then "craft", then "crafting" ("a" before "complexity")
        W want;
        want.u32(4); want.u32(1);
        want.u8(0); want.ascii(""); want.u32(0); want.ascii("complexity"); want.f32(-2.0f);
        want.u8(0); want.ascii("craft"); want.u32(0); want.ascii("complexity"); want.f32(-2.0f);
        want.u8(0); want.ascii("crafting"); want.u32(0); want.ascii("a"); want.f32(0.0f);
        want.u8(0); want.ascii("crafting"); want.u32(0); want.ascii("complexity"); want.f32(14.5f);
        CHECK(bytesOf(again) == want.b);

        // a regression sequence: deltas that insert, erase and set entries, then a baseline that replaces everything
        Archive::AutoDeltaMap<StringId, float> m2;
        auto read = [](Archive::AutoDeltaMap<StringId, float> &target, const W &payload, bool delta)
        {
            Archive::ByteStream s(&payload.b[0], payload.b.size());
            Archive::ReadIterator r = s.begin();
            if (delta) target.unpackDelta(r); else target.unpack(r);
            Archive::ByteStream tmp, tmp2;
            target.pack(tmp);
            target.packDelta(tmp2);
        };
        W b0; b0.u32(0); b0.u32(3); read(m2, b0, false);
        W d1; d1.u32(2); d1.u32(5);
        d1.u8(2); d1.ascii("crafting"); d1.u32(0); d1.ascii("a"); d1.f32(0.001f);
        d1.u8(0); d1.ascii("craft"); d1.u32(0); d1.ascii(""); d1.f32(1.0f);
        read(m2, d1, true);
        CHECK_EQ(m2.size(), static_cast<size_t>(2));
        W d2; d2.u32(2); d2.u32(7);
        d2.u8(1); d2.ascii("crafting"); d2.u32(0); d2.ascii("a"); d2.f32(1.0f);
        d2.u8(0); d2.ascii("crafting"); d2.u32(0); d2.ascii(""); d2.f32(14.5f);
        read(m2, d2, true);
        CHECK_EQ(m2.size(), static_cast<size_t>(2));
        W d3; d3.u32(1); d3.u32(7);
        d3.u8(2); d3.ascii("craft"); d3.u32(0); d3.ascii("quality"); d3.f32(0.0f);
        read(m2, d3, true);
        read(m2, w, false);        // the 4 entry baseline from above
        CHECK_EQ(m2.size(), static_cast<size_t>(4));
    }

    void testFactory()
    {
        std::printf("-- ClientObjectFactory seam (kind ManufactureSchematic, constructor, size 0x3c0)\n");
        CHECK_EQ(ClientObjectFactory::getOriginalConstructor(ClientObjectFactory::K_ManufactureSchematic), 0x701500u);
        CHECK_EQ(ClientObjectFactory::getOriginalObjectSize(ClientObjectFactory::K_ManufactureSchematic), 0x3c0u);
        MSO::registerWithObjectFactory();
        Object *created = ClientObjectFactory::create(ClientObjectFactory::K_ManufactureSchematic, g_template);
        CHECK(created != 0 && dynamic_cast<MSO *>(created) != 0);
        delete created;
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_ManufactureSchematic, 0);
    }

    // ---- DraftSchematicGroupManager over a synthetic datatable ------------------------------------------------------------------------------
    namespace iffw
    {
        void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
        std::string table(const std::vector<std::vector<std::string> > &rows)
        {
            std::string colsP; le32(colsP, 2); cstr(colsP, "group"); cstr(colsP, "schematic");
            std::string typeP; cstr(typeP, "s"); cstr(typeP, "s");
            std::string rowsP; le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < 2; ++c)
                    cstr(rowsP, rows[r][c]);
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
        }
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        bool exists(const std::string &p) const override { return files.count(p) != 0; }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // an independent SWG crc (CRC-32, polynomial 0x04c11db7, MSB first, initial value 0xffffffff, final complement) -- reflected nowhere
    uint32_t refCrc(const std::string &s)
    {
        static uint32_t table[256];
        static bool init = false;
        if (!init)
        {
            for (uint32_t i = 0; i < 256; ++i)
            {
                uint32_t c = i << 24;
                for (int k = 0; k < 8; ++k)
                    c = (c & 0x80000000u) ? (c << 1) ^ 0x04c11db7u : (c << 1);
                table[i] = c;
            }
            init = true;
        }
        uint32_t crc = 0xffffffffu;
        for (size_t i = 0; i < s.size(); ++i)
            crc = table[(crc >> 24) ^ static_cast<uint8_t>(s[i])] ^ (crc << 8);
        return crc ^ 0xffffffffu;
    }

    void testGroupManager()
    {
        std::printf("-- DraftSchematicGroupManager\n");
        typedef DraftSchematicGroupManager::StringVector SV;
        typedef DraftSchematicGroupManager::SchematicVector SCV;

        ConfigFile cfg;
        cfg.loadString("", "");                                  // every key at its default: schematicGroupDataTable = datatables/crafting/schematic_group.iff
        ConfigSharedGame::install(cfg);

        MapProvider provider;
        provider.files["datatables/crafting/schematic_group.iff"] = iffw::table({
            {"Weapons", "object/draft_schematic/weapon/rifle.iff"},
            {"clothing", "object/draft_schematic/clothing/shirt.iff"},
            {"WEAPONS", "object/draft_schematic/weapon/pistol.iff"},        // same group after lower casing
            {"Food", "plain_name.iff"},                                     // no slash: the whole name gets the prefix
            {"weapons", "object/draft_schematic/weapon/rifle.iff"},         // duplicate pair -> warning, appended anyway
            {"zeta", "a/b/c/d.iff"},
        });
        IffSource::setProvider(&provider);
        DataTableManager::install(true);

        DraftSchematicGroupManager::resetForTesting();
        CHECK(!DraftSchematicGroupManager::isInstalledForTesting());
        g_warnings.clear();
        SV groups;
        DraftSchematicGroupManager::getGroups(groups);
        CHECK(DraftSchematicGroupManager::isInstalledForTesting());
        CHECK_EQ(groups.size(), static_cast<size_t>(4));
        if (groups.size() == 4)
            CHECK(groups[0] == "clothing" && groups[1] == "food" && groups[2] == "weapons" && groups[3] == "zeta");   // std::map order, lower cased
        CHECK(warned("DraftSchematicGroupManager group [weapons] schematic [object/draft_schematic/weapon/rifle.iff] appears multiple times"));

        SCV weapons;
        CHECK(DraftSchematicGroupManager::getSchematicsForGroup("WeApOnS", weapons));       // lookup lower cases too
        CHECK_EQ(weapons.size(), static_cast<size_t>(3));      // rifle, pistol and the duplicate rifle row (appended after the warning)
        if (weapons.size() == 3)
        {
            const uint32_t rifleServer = refCrc("object/draft_schematic/weapon/rifle.iff");
            const uint32_t rifleShared = refCrc("object/draft_schematic/weapon/shared_rifle.iff");
            const uint32_t pistolServer = refCrc("object/draft_schematic/weapon/pistol.iff");
            const uint32_t pistolShared = refCrc("object/draft_schematic/weapon/shared_pistol.iff");
            CHECK(weapons[0] == std::make_pair(rifleServer, rifleShared));
            CHECK(weapons[1] == std::make_pair(pistolServer, pistolShared));
            CHECK(weapons[2] == std::make_pair(rifleServer, rifleShared));
        }
        SCV food;
        CHECK(DraftSchematicGroupManager::getSchematicsForGroup("food", food));
        CHECK_EQ(food.size(), static_cast<size_t>(1));
        if (food.size() == 1)
            CHECK(food[0] == std::make_pair(refCrc("plain_name.iff"), refCrc("shared_plain_name.iff")));
        SCV zeta;
        CHECK(DraftSchematicGroupManager::getSchematicsForGroup("ZETA", zeta));
        if (zeta.size() == 1)
            CHECK(zeta[0] == std::make_pair(refCrc("a/b/c/d.iff"), refCrc("a/b/c/shared_d.iff")));

        // a miss leaves the vector alone; a hit replaces its contents
        SCV untouched(3, std::make_pair(1u, 2u));
        CHECK(!DraftSchematicGroupManager::getSchematicsForGroup("nothing", untouched));
        CHECK_EQ(untouched.size(), static_cast<size_t>(3));
        CHECK(DraftSchematicGroupManager::getSchematicsForGroup("food", untouched));
        CHECK_EQ(untouched.size(), static_cast<size_t>(1));
        // getGroups appends
        SV again(1, "keep");
        DraftSchematicGroupManager::getGroups(again);
        CHECK_EQ(again.size(), static_cast<size_t>(5));
        CHECK(again[0] == "keep");

        // a missing table: warns once, installed stays set, nothing is listed afterwards
        DraftSchematicGroupManager::resetForTesting();
        provider.files.clear();
        DataTableManager::close("datatables/crafting/schematic_group.iff");
        g_warnings.clear();
        SV none;
        DraftSchematicGroupManager::getGroups(none);
        CHECK(none.empty());
        CHECK(warned("Cannot load schematic group datatable [datatables/crafting/schematic_group.iff]"));
        const size_t warningsBefore = g_warnings.size();
        SCV s;
        CHECK(!DraftSchematicGroupManager::getSchematicsForGroup("food", s));
        CHECK_EQ(g_warnings.size(), warningsBefore);      // not attempted again
        DraftSchematicGroupManager::resetForTesting();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&captureSink);
    PerThreadData::install();
    ObjectTemplateList::install(false);
    g_template = new ClientManufactureSchematicObjectTemplate("object/manufacture_schematic/shared_unit.iff");

    testPackages();
    testEndBaselinesAndUi();
    testFillSlot();
    testFactory();
    testAttributeMap();
    testGroupManager();

    std::printf("manufacture_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
