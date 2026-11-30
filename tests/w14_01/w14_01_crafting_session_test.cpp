// w14_01_crafting_session_test -- the crafting session bound to the game.  No client install needed.
//
// A fake server sends the crafting controller messages (0x102 draft schematics, 0x103 draft slots, 0x10c / 0x113 / 0x1be generic int responses, 0x1c2 session ended) as the wire bytes of
// ControllerPayloads.h that the real controller message factory unpacks, through the hook ClientController::handleMessage calls; the real CuiCraftManager answers with the
// production wiring (CraftSessionBindings) in place and the commands / controller messages it sends are recorded.  The text builders of the crafting pages (DraftSchematicText) are
// checked against strings built by hand with in-memory string tables.
#include "TestHarness.h"
#include "CraftingTestSupport.h"

#include "ClientController.h"
#include "ControllerWireBridge.h"
#include "MessageQueueCraftFillSlot.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "CraftMessages.h"
#include "CraftSessionBindings.h"
#include "CraftingHost.h"
#include "CreatureBuildingExternals.h"
#include "Crc.h"
#include "CuiCraftManager.h"
#include "CuiCraftManagerHost.h"
#include "CuiIconHost.h"
#include "CuiDialogsHost.h"
#include "CuiColorPicker.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "PaletteArgb.h"
#include "PaletteColorCustomizationVariable.h"
#include "CuiManagersHost.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "DraftSchematicText.h"
#include "ExamineHost.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "ObjectExternals.h"
#include "ObjectTemplateList.h"
#include "PerThreadData.h"
#include "Archive.h"
#include "CraftResultHost.h"
#include "ResourceContainerObject.h"
#include "ScreenHostsInternal.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace CraftingTest;
typedef CuiCraftManager CCM;

namespace
{
    std::vector<std::string> g_warnings;
    void reportSink(int, const char *text)
    {
        g_warnings.push_back(text);
    }

    std::vector<std::string> g_log;     // every observable call, in order
    std::vector<std::shared_ptr<const ControllerMessageData> > g_sentPayloads;
    int g_fallbackEncoderCalls = 0;
    std::shared_ptr<ControllerMessageData> testFallbackEncoder(const ControllerSendRequest &request)
    {
        ++g_fallbackEncoderCalls;
        if (request.message == 0x777)
            return std::shared_ptr<ControllerMessageData>(new UnknownControllerData(0x777, std::vector<uint8_t>()));
        return nullptr;
    }
    Object *g_playerForWire = nullptr;
    Object *playerForWire() { return g_playerForWire; }
    void recordWire(const ObjControllerMessage &message, bool reliable)
    {
        CHECK(reliable);
        CHECK_EQ(message.getActorId(), int64_t(1));
        CHECK_EQ(message.getFlags(), 0x83u);
        g_sentPayloads.push_back(message.getSharedData());
    }

    std::string narrow(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    std::string T(const char *name) { return std::string("T:") + name; }
    bool has(const std::string &entry)
    {
        for (size_t i = 0; i < g_log.size(); ++i)
            if (g_log[i] == entry)
                return true;
        return false;
    }
    bool warned(const char *fragment)
    {
        for (size_t i = 0; i < g_warnings.size(); ++i)
            if (g_warnings[i].find(fragment) != std::string::npos)
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------- the scripted neighbours
    class ScriptManagersHost : public CuiManagersHost
    {
    public:
        virtual bool isOfflineMode() { return false; }
        virtual bool playerHasController() { return true; }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            g_log.push_back("cmd:" + std::to_string(hash) + ":" + std::to_string(target.getValue()) + ":" + narrow(params));
            return 0;
        }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &, const Unicode::String &) { g_log.push_back("cmdname:" + name); return 0; }
        virtual void activatePage(const std::string &page) { g_log.push_back("page:" + page); }
    };

    class ScriptCraftHost : public CuiCraftManagerHost
    {
    public:
        ScriptCraftHost() : stage(0), level(0), nextBox(1), queueController(nullptr) {}
        int stage, level, nextBox;
        ClientController *queueController;

        virtual bool isSinglePlayer() { return false; }
        virtual bool hasController() { return true; }
        virtual int getPlayerCraftingStage() { return stage; }
        virtual int getPlayerCraftingLevel() { return level; }
        virtual int getPlayerExperimentPoints() { return 8; }
        virtual ClientObject *getCraftingStation() { return nullptr; }
        virtual bool getConfirmCrafting() { return false; }
        virtual void examineLookAtTarget() { g_log.push_back("examine"); }
        virtual void toolStartCrafting(TangibleObject &t) { g_log.push_back("toolStart:" + std::to_string(t.getNetworkId().getValue())); }
        virtual void toolStopCrafting(TangibleObject &t) { g_log.push_back("toolStop:" + std::to_string(t.getNetworkId().getValue())); }
        virtual void createInfoBox(const Unicode::String &text) { g_log.push_back("info:" + narrow(text)); }
        virtual BoxHandle createMessageBox(const Unicode::String &text)
        {
            const int id = nextBox++;
            g_log.push_back("box:" + std::to_string(id) + ":" + narrow(text));
            return reinterpret_cast<BoxHandle>(static_cast<uintptr_t>(id));
        }
        virtual BoxHandle createYesNoBox(const Unicode::String &text)
        {
            const int id = nextBox++;
            g_log.push_back("yesno:" + std::to_string(id) + ":" + narrow(text));
            return reinterpret_cast<BoxHandle>(static_cast<uintptr_t>(id));
        }
        static int idOf(BoxHandle h) { return static_cast<int>(reinterpret_cast<uintptr_t>(h)); }
        virtual void setBoxRunner(BoxHandle h) { g_log.push_back("runner:" + std::to_string(idOf(h))); }
        virtual void connectBox(BoxHandle h) { g_log.push_back("connect:" + std::to_string(idOf(h))); }
        virtual void closeBox(BoxHandle h) { g_log.push_back("close:" + std::to_string(idOf(h))); }
        virtual void appendControllerMessage(int message, MessageQueue::Data *data)
        {
            std::string s = "msg:" + std::to_string(message);
            if (const MessageQueueCraftEmptySlot *e = dynamic_cast<const MessageQueueCraftEmptySlot *>(data))
                s += ":slot=" + std::to_string(e->getSlot()) + ":container=" + std::to_string(e->getContainer().getValue()) + ":seq=" + std::to_string(e->getSequence());
            else if (const MessageQueueCraftExperiment *x = dynamic_cast<const MessageQueueCraftExperiment *>(data))
            {
                s += ":seq=" + std::to_string(x->getSequence()) + ":total=" + std::to_string(x->getTotalPoints()) + ":";
                for (size_t i = 0; i < x->getExperiments().size(); ++i)
                    s += std::to_string(x->getExperiments()[i].first) + "/" + std::to_string(x->getExperiments()[i].second) + ";";
            }
            g_log.push_back(s);
            if (queueController)
                queueController->appendMessage(message, 0.0f, data, 0x83);
            else
                delete data;
        }
    };

    // the emitted CuiCraftManager::Messages (the same tags the pages of the crafting screens connect to)
    struct EmitLog
    {
        EmitLog()
        {
            cb.connect(*this, &EmitLog::onStage, static_cast<CraftMessages::StageChange *>(nullptr));
            cb.connect(*this, &EmitLog::onEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
            cb.connect(*this, &EmitLog::onTransfer, static_cast<CraftMessages::SlotTransferStatusChanged *>(nullptr));
            cb.connect(*this, &EmitLog::onSlots, static_cast<CraftMessages::DraftSlotsReceived *>(nullptr));
            cb.connect(*this, &EmitLog::onSchematics, static_cast<CraftMessages::DraftSchematicsReceived *>(nullptr));
            cb.connect(*this, &EmitLog::onExperiment, static_cast<CCM::Messages::Experiment *>(nullptr));
            cb.connect(*this, &EmitLog::onCustomize, static_cast<CCM::Messages::Customize *>(nullptr));
            cb.connect(*this, &EmitLog::onComplete, static_cast<CCM::Messages::Complete *>(nullptr));
            cb.connect(*this, &EmitLog::onManf, static_cast<CraftMessages::ManufactureSchematicChanged *>(nullptr));
            cb.connect(*this, &EmitLog::onDraftChanged, static_cast<CraftMessages::DraftSchematicsChanged *>(nullptr));
        }
        void onStage(const int &v) { g_log.push_back("emit:StageChange:" + std::to_string(v)); }
        void onEnded(const bool &v) { g_log.push_back(std::string("emit:SessionEnded:") + (v ? "1" : "0")); }
        void onTransfer(const bool &v) { g_log.push_back(std::string("emit:SlotTransfer:") + (v ? "1" : "0")); }
        void onSlots(const std::vector<DraftSlot> &v) { g_log.push_back("emit:DraftSlots:" + std::to_string(v.size())); }
        void onSchematics(const std::vector<CraftDraftEntry> &v) { g_log.push_back("emit:DraftSchematics:" + std::to_string(v.size())); }
        void onExperiment(const int &v) { g_log.push_back("emit:Experiment:" + std::to_string(v)); }
        void onCustomize(const int &v) { g_log.push_back("emit:Customize:" + std::to_string(v)); }
        void onComplete(const bool &v) { g_log.push_back(std::string("emit:Complete:") + (v ? "1" : "0")); }
        void onManf(const ManufactureSchematicObject &m) { g_log.push_back("emit:ManufactureSchematicChanged:" + std::to_string(m.getNetworkId().getValue())); }
        void onDraftChanged(const CreatureObject &) { g_log.push_back("emit:DraftSchematicsChanged"); }
        MessageDispatch::Callback cb;
    };

    void addTable(MemoryFileFactory &f, const char *name, const std::vector<std::pair<std::string, std::string> > &entries)
    {
        std::vector<StfEntry> stf;
        unsigned int id = 1;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            StfEntry e;
            e.id = id++;
            e.name = entries[i].first;
            e.text = entries[i].second;
            stf.push_back(e);
        }
        f.add(std::string("string/en/") + name + ".stf", makeStf(stf));
    }

    void installTables()
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        std::vector<std::pair<std::string, std::string> > ui;
        const char *const craftNames[] = {
#define W9_NAME(n) #n,
#include "CraftStringNames.inc"
#undef W9_NAME
        };
        for (size_t i = 0; i < sizeof(craftNames) / sizeof(craftNames[0]); ++i)
            ui.push_back(std::make_pair(std::string(craftNames[i]), std::string("T:") + craftNames[i]));
        addTable(*f, "ui_craft", ui);
        std::vector<std::pair<std::string, std::string> > results;
        const char *const resultNames[] = { "internal_failure", "critical_success", "great_success", "good_success", "moderate_success", "success", "failure", "moderate_failure", "big_failure", "critical_failure" };
        for (size_t i = 0; i < sizeof(resultNames) / sizeof(resultNames[0]); ++i)
        {
            results.push_back(std::make_pair(std::string(resultNames[i]) + "_ass", std::string("T:") + resultNames[i] + "_ass"));
            results.push_back(std::make_pair(std::string(resultNames[i]) + "_exp", std::string("T:") + resultNames[i] + "_exp"));
        }
        addTable(*f, "craft_results", results);

        std::vector<std::pair<std::string, std::string> > slots;
        slots.push_back(std::make_pair("slot_a", "Slot A"));
        slots.push_back(std::make_pair("slot_b", "Slot B"));
        slots.push_back(std::make_pair("option_x", "Option X"));
        slots.push_back(std::make_pair("option_y", "Option Y"));
        addTable(*f, "craft_weapon_ingredients", slots);
        std::vector<std::pair<std::string, std::string> > descriptions;
        descriptions.push_back(std::make_pair("slot_a", "Describes A"));
        descriptions.push_back(std::make_pair("option_x", "Describes X"));
        addTable(*f, "craft_weapon_ingredients_d", descriptions);

        std::vector<std::pair<std::string, std::string> > attributes;
        attributes.push_back(std::make_pair("complexity", "Complexity"));
        attributes.push_back(std::make_pair("manufacture_schematic_volume", "Volume"));
        attributes.push_back(std::make_pair("entangle_resistance", "Entangle"));
        attributes.push_back(std::make_pair("res_cold_resist", "Cold"));
        attributes.push_back(std::make_pair("res_conductivity", "Conductivity"));
        attributes.push_back(std::make_pair("res_decay_resist", "Decay"));
        attributes.push_back(std::make_pair("res_flavor", "Flavor"));
        attributes.push_back(std::make_pair("res_heat_resist", "Heat"));
        attributes.push_back(std::make_pair("res_malleability", "Malleability"));
        attributes.push_back(std::make_pair("res_potential_energy", "Potential"));
        attributes.push_back(std::make_pair("res_quality", "Quality"));
        attributes.push_back(std::make_pair("res_shock_resistance", "Shock"));
        attributes.push_back(std::make_pair("res_toughness", "Toughness"));
        addTable(*f, "obj_attr_n", attributes);
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    TangibleObject *makeTool(int64_t id)
    {
        ClientTangibleObjectTemplate *t = new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff");
        TangibleObject *o = new TangibleObject(t);
        o->setNetworkId(NetworkId(id));
        return o;
    }

    ClientObject *makeClientObject(int64_t id)
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(id));
        return o;
    }

    // the wire bytes of a payload, unpacked by the real controller message factory (ControllerMessageFactory::unpack), wrapped as the queue data the controller gets
    std::shared_ptr<MessageQueueWirePayload> fromServer(const ControllerMessageData &message, int id)
    {
        Archive::ByteStream bytes;
        message.pack(bytes);
        Archive::ReadIterator it = bytes.begin();
        std::unique_ptr<ControllerMessageData> unpacked = unpackControllerData(id, it);
        return std::make_shared<MessageQueueWirePayload>(id, std::shared_ptr<const ControllerMessageData>(unpacked.release()));
    }

    struct Fixture
    {
        Fixture()
        {
            g_log.clear();
            g_warnings.clear();
            NetworkIdManager::clearForTesting();
            CCM::resetStateForTest();
            CuiManagersHost::setHost(&managers);
            CuiCraftManagerHost::setHost(&craft);
            CraftSessionBindings::install();
            owner = makeClientObject(1);
            controller = new ClientController(owner);
        }
        ~Fixture()
        {
            CraftSessionBindings::remove();
            CuiCraftManagerHost::setHost(nullptr);
            CuiManagersHost::setHost(nullptr);
            CCM::resetStateForTest();
            delete controller;
            delete owner;
        }
        // what ClientController::handleMessage does with the unpacked message
        void deliver(const ControllerMessageData &message, int id)
        {
            const std::shared_ptr<MessageQueueWirePayload> q = fromServer(message, id);
            controller->handleMessage(id, 0.0f, q.get(), 0);
        }
        ScriptManagersHost managers;
        ScriptCraftHost craft;
        EmitLog emits;
        ClientObject *owner;
        ClientController *controller;
    };

    // The same bridge NetworkController::conclude calls in a live session must
    // encode the concrete in-memory classes created by CuiCraftManager and
    // ManufactureSchematicObject. These are not MessageQueueWirePayload objects.
    void testOutboundCraftWire()
    {
        const ControllerWireBridge::PayloadEncoder prior = ControllerWireBridge::setAdditionalPayloadEncoder(&testFallbackEncoder);
        g_fallbackEncoderCalls = 0;
        Fixture f;
        ControllerSendRequest request;
        request.networkId = NetworkId(17);
        request.value = 0.0f;
        request.flags = 0x83;
        MessageQueueCraftFillSlot fill(NetworkId(123456), 2, 3, 7);
        MessageQueueCraftEmptySlot empty(4, NetworkId(654321), 8);
        MessageQueueCraftExperiment experiment(9);
        experiment.addExperiment(2, 5);
        experiment.addExperiment(7, 3);
        MessageQueueCraftCustomization customization;
        customization.setName(Unicode::narrowToWide("Test name"));
        customization.setAppearance(3);
        customization.setItemCount(12);
        customization.addCustomization(1, 11);
        customization.addCustomization(4, 42);

        const int ids[] = { 0x107, 0x108, 0x106, 0x15a };
        MessageQueue::Data *const data[] = { &fill, &empty, &experiment, &customization };
        for (int i = 0; i < 4; ++i)
        {
            request.message = ids[i];
            request.data = data[i];
            const std::unique_ptr<ObjControllerMessage> outgoing = ControllerWireBridge::build(request);
            CHECK(outgoing != nullptr);
            if (!outgoing) continue;
            CHECK_EQ(outgoing->getMessageId(), ids[i]);
            Archive::ByteStream wire;
            outgoing->getSharedData()->pack(wire);
            Archive::ReadIterator it = wire.begin();
            const std::unique_ptr<ControllerMessageData> decoded = unpackControllerData(ids[i], it);
            CHECK(decoded != nullptr);
            CHECK_EQ(it.getSize(), size_t(0));
            if (i == 0)
            {
                const CraftFillSlotData *const p = dynamic_cast<const CraftFillSlotData *>(decoded.get());
                CHECK(p && p->ingredient == 123456 && p->slot == 2 && p->option == 3 && p->sequence == 7);
            }
            else if (i == 1)
            {
                const CraftEmptySlotData *const p = dynamic_cast<const CraftEmptySlotData *>(decoded.get());
                CHECK(p && p->slot == 4 && p->container == 654321 && p->sequence == 8);
            }
            else if (i == 2)
            {
                const CraftExperimentData *const p = dynamic_cast<const CraftExperimentData *>(decoded.get());
                CHECK(p && p->sequence == 9 && p->attributes.size() == 2 && p->attributes[0].attribute == 2 && p->attributes[0].points == 5 &&
                      p->attributes[1].attribute == 7 && p->attributes[1].points == 3);
            }
            else
            {
                const CraftCustomizationData *const p = dynamic_cast<const CraftCustomizationData *>(decoded.get());
                CHECK(p && p->name == u"Test name" && p->flag == 3 && p->appearanceIndex == 12 && p->properties.size() == 2 &&
                      p->properties[0].index == 1 && p->properties[0].value == 11 && p->properties[1].index == 4 && p->properties[1].value == 42);
            }
        }
        request.message = 0x107;
        request.data = &empty;
        CHECK(ControllerWireBridge::build(request) == nullptr);
        CHECK_EQ(g_fallbackEncoderCalls, 0);
        request.message = 0x777;
        CHECK(ControllerWireBridge::build(request) != nullptr);
        CHECK_EQ(g_fallbackEncoderCalls, 1);
        CraftSessionBindings::remove();
        CHECK(ControllerWireBridge::getAdditionalPayloadEncoder() == &testFallbackEncoder);
        ControllerWireBridge::setAdditionalPayloadEncoder(prior);
    }

    GenericIntResponseData intResponse(uint32_t request, int value, uint8_t sequence)
    {
        GenericIntResponseData d;
        d.request = request;
        d.value = static_cast<uint32_t>(value);
        d.sequence = sequence;
        return d;
    }

    DraftSlotEntry wireSlot(const char *name, bool optional, std::vector<DraftSlotEntry::Option> options, const char *resource)
    {
        DraftSlotEntry e;
        e.name.table = "craft_weapon_ingredients";
        e.name.text = name;
        e.flag = optional ? 1 : 0;
        e.options = options;
        e.resource = resource;
        return e;
    }

    DraftSlotEntry::Option wireOption(const char *name, const char *ingredient, uint8_t type, uint32_t amount)
    {
        DraftSlotEntry::Option o;
        o.name.table = "craft_weapon_ingredients";
        o.name.text = name;
        o.text = Unicode::narrowToWide(ingredient);
        o.type = type;
        o.value = amount;
        return o;
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------------- wire -> messages
    void testConversion()
    {
        std::printf("-- the wire payloads of 0x102 / 0x103 / 0x10c in the messages CuiCraftManager reads\n");
        DraftSchematicsData schematics;
        schematics.tool = 5000;
        DraftSchematicsData::Schematic a, b;
        a.serverCrc = 10; a.sharedCrc = 20; a.category = 4;
        b.serverCrc = 11; b.sharedCrc = 21; b.category = 8;
        schematics.schematics.push_back(a);
        schematics.schematics.push_back(b);
        const std::shared_ptr<MessageQueueWirePayload> q = fromServer(schematics, 0x102);
        const DraftSchematicsData *const back = q->as<DraftSchematicsData>();
        CHECK(back != nullptr);
        if (back)
        {
            const CraftDraftSchematicsMessage m = CraftSessionBindings::convert(*back);
            CHECK(m.tool == NetworkId(5000));
            CHECK_EQ(m.schematics.size(), static_cast<size_t>(2));
            CHECK_EQ(m.schematics[0].serverCrc, 10u);
            CHECK_EQ(m.schematics[0].sharedCrc, 20u);
            CHECK_EQ(m.schematics[0].categories, 4u);
            CHECK_EQ(m.schematics[1].categories, 8u);
        }

        DraftSlotsData slots;
        slots.tool = 5000;
        slots.manufactureSchematic = 9000;
        slots.prototype = 9001;
        slots.canManufacture = 0;
        std::vector<DraftSlotEntry::Option> options;
        options.push_back(wireOption("option_x", "iron", 4, 5));
        options.push_back(wireOption("option_y", "object/x.iff", 2, 1));
        slots.slots.push_back(wireSlot("slot_a", false, options, "hardpoint_a"));
        slots.slots.push_back(wireSlot("slot_b", true, std::vector<DraftSlotEntry::Option>(), ""));
        const std::shared_ptr<MessageQueueWirePayload> q2 = fromServer(slots, 0x103);
        const DraftSlotsData *const back2 = q2->as<DraftSlotsData>();
        CHECK(back2 != nullptr);
        if (back2)
        {
            const CraftDraftSlotsMessage m = CraftSessionBindings::convert(*back2);
            CHECK(m.tool == NetworkId(5000));
            CHECK(m.manufactureSchematic == NetworkId(9000));
            CHECK(m.prototype == NetworkId(9001));
            CHECK(!m.canManufacture);
            CHECK_EQ(m.slots.size(), static_cast<size_t>(2));
            if (m.slots.size() == 2)
            {
                CHECK(m.slots[0].name == StringId("craft_weapon_ingredients", "slot_a"));
                CHECK(!m.slots[0].optional);
                CHECK(m.slots[0].hardpoint == "hardpoint_a");
                CHECK_EQ(m.slots[0].options.size(), static_cast<size_t>(2));
                CHECK(m.slots[0].options[0].type == Crafting::IT_resourceClass);
                CHECK_EQ(m.slots[0].options[0].amountNeeded, 5);
                CHECK(narrow(m.slots[0].options[0].ingredient) == "iron");
                CHECK(m.slots[0].options[1].type == Crafting::IT_template);
                CHECK(m.slots[1].optional);
                CHECK(m.slots[1].options.empty());
                // the original unpacker reuses one temporary: a slot without the resource string on the wire keeps the one of the slot before it (ControllerPayloads.h)
                CHECK(m.slots[1].hardpoint == "hardpoint_a");
            }
        }

        const CraftGenericIntResponse r = CraftSessionBindings::convert(intResponse(0x107, -7, 9));
        CHECK_EQ(r.requestId, 0x107);
        CHECK_EQ(r.response, -7);
        CHECK_EQ(static_cast<int>(r.sequenceId), 9);
    }

    // ----------------------------------------------------------------------------------------------------------------------- the dispatch chain of the controller hook
    void testHookChain()
    {
        std::printf("-- the controller hook: chained in front of the previous consumer, other ids and foreign payloads\n");
        // before the install the hook is the default; the id is dropped without touching CuiCraftManager
        {
            Fixture f;
            CHECK(CraftSessionBindings::isInstalled());
            CHECK(!CraftSessionBindings::handleControllerMessage(0x127, nullptr));
            CHECK(!CraftSessionBindings::handleControllerMessage(0xcc, nullptr));
            // a payload of another class for a crafting id: consumed (the original's dynamic_cast fails: nothing happens)
            DraftSlotsData wrong;
            const std::shared_ptr<MessageQueueWirePayload> q = fromServer(wrong, 0x103);
            CHECK(CraftSessionBindings::handleControllerMessage(0x102, q.get()));
            CHECK(g_log.empty());
            CHECK(CraftSessionBindings::handleControllerMessage(0x102, nullptr));
            CHECK(CCM::getSchematics().empty());
        }
        CHECK(!CraftSessionBindings::isInstalled());
        {
            // a consumer that was installed before keeps the ids this binding does not handle (0x1bd fly text, 0xee ...)
            static int s_seen = 0;
            s_seen = 0;
            CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
            void (*const before)(ClientController &, int, const MessageQueue::Data *) = hooks.clientControllerMessage;
            hooks.clientControllerMessage = [](ClientController &, int message, const MessageQueue::Data *) { s_seen = message; };
            CraftSessionBindings::install();
            ClientObject *const owner = makeClientObject(2);
            ClientController *const controller = new ClientController(owner);
            hooks.clientControllerMessage(*controller, 0x1bd, nullptr);
            CHECK_EQ(s_seen, 0x1bd);
            s_seen = 0;
            hooks.clientControllerMessage(*controller, 0x1c2, nullptr);       // consumed here (no payload: nothing to do)
            CHECK_EQ(s_seen, 0);
            CraftSessionBindings::remove();
            CHECK(hooks.clientControllerMessage != nullptr);
            hooks.clientControllerMessage(*controller, 0x1bd, nullptr);
            CHECK_EQ(s_seen, 0x1bd);
            hooks.clientControllerMessage = before;
            delete controller;
            delete owner;
        }
    }

    // ------------------------------------------------------------------------------------------------------------------------ the whole session, server messages from the wire
    void testSessionScript()
    {
        std::printf("-- a session from the wire: draft list -> draft slots -> ingredient transfers -> assembly -> experiment -> customize -> prototype -> end\n");
        Fixture f;
        g_sentPayloads.clear();
        auto &clientHooks = ClientObjectExternals::hooks();
        Object *(*const previousPlayer)() = clientHooks.getPlayer;
        auto &networkHooks = CreatureBuildingExternals::hooks();
        void (*const previousSend)(const ControllerSendRequest &, bool) = networkHooks.sendControllerMessage;
        f.owner->setController(f.controller);
        f.craft.queueController = f.controller;
        g_playerForWire = f.owner;
        clientHooks.getPlayer = &playerForWire;
        ControllerWireBridge::install(&recordWire);
        makeTool(5000);
        const std::string crcStart = std::to_string(Crc::normalizeAndCalculate("requestCraftingSession"));
        const std::string crcSelect = std::to_string(Crc::normalizeAndCalculate("selectDraftSchematic"));
        const std::string crcNext = std::to_string(Crc::normalizeAndCalculate("nextCraftingStage"));
        const std::string crcProto = std::to_string(Crc::normalizeAndCalculate("createPrototype"));

        // the player starts a session with the tool
        CCM::startCrafting(NetworkId(5000));
        CHECK(has("toolStart:5000"));
        CHECK(has("cmd:" + crcStart + ":5000:"));
        CHECK(has("box:1:" + T("wait_start_crafting")));
        CHECK(CCM::Ids::craftingToolPending.getNetworkId() == NetworkId(5000));

        // 0x102: the draft schematics
        DraftSchematicsData schematics;
        schematics.tool = 5000;
        DraftSchematicsData::Schematic s0, s1;
        s0.serverCrc = 10; s0.sharedCrc = 20; s0.category = 4;
        s1.serverCrc = 11; s1.sharedCrc = 21; s1.category = 8;
        schematics.schematics.push_back(s0);
        schematics.schematics.push_back(s1);
        g_log.clear();
        f.craft.stage = 1;
        f.deliver(schematics, 0x102);
        CHECK(has("close:1"));                                   // the wait box of the start request
        CHECK(has("page:WS_CraftDraft"));
        CHECK(has("emit:DraftSchematics:2"));
        CHECK(CCM::Ids::craftingTool.getNetworkId() == NetworkId(5000));
        CHECK(!CCM::Ids::craftingToolPending.isValid());
        CHECK_EQ(CCM::getSchematics().size(), static_cast<size_t>(2));
        CHECK_EQ(CCM::getSchematics()[1].serverCrc, 11u);
        CHECK(CCM::isCrafting() == (f.craft.stage != 0));
        CHECK(CCM::findCurrentStage() == 1);

        // the player picks the second draft: selectDraftSchematic with its index
        g_log.clear();
        CCM::requestDraftSlots(1);
        CHECK(has("cmd:" + crcSelect + ":0:1"));
        CHECK_EQ(CCM::getCurrentDraftSchematicCrc().first, 11u);

        // 0x103: the slots of the draft, the manufacture schematic (an object that exists with two ingredient slots) and the prototype
        std::vector<std::pair<uint64_t, int> > ingredient(1, std::make_pair(static_cast<uint64_t>(11), 1));
        SlotFill a = { "slot_a", Crafting::IT_template, ingredient, 1.0f, 0, 0 };      // the slot holds one component of its option 0: ready to assemble
        std::vector<SlotFill> fills(1, a);
        ManufactureSchematicObject *const manf = makeSchematic(fills, 9000);
        makeClientObject(9001);
        DraftSlotsData slots;
        slots.tool = 5000;
        slots.manufactureSchematic = 9000;
        slots.prototype = 9001;
        slots.canManufacture = 1;
        std::vector<DraftSlotEntry::Option> options;
        options.push_back(wireOption("option_x", "x", 2, 1));
        slots.slots.push_back(wireSlot("slot_a", false, options, "hardpoint_a"));
        g_log.clear();
        f.craft.stage = 2;
        f.deliver(slots, 0x103);
        CHECK(has("close:2"));                                   // the draft slots wait box
        CHECK(has("emit:DraftSlots:1"));
        CHECK_EQ(CCM::getSlots().size(), static_cast<size_t>(1));
        CHECK(CCM::getManufactureSchematic() == manf);
        CHECK(CCM::getSchematicPrototype() != nullptr);
        CHECK(CCM::canManufacture());
        CHECK_EQ(CCM::getSlotTransferStatus(0), 0);

        // a slot answer for a transfer: 0x10c with the request id 0x107; first stale (nothing pending), then the real one
        g_log.clear();
        g_warnings.clear();
        f.deliver(intResponse(0x107, 0, 77), 0x10c);
        CHECK(warned("discarding stale transfer response"));
        CCM::transferToSlot(NetworkId(7001), 0, 0);
        f.controller->alter(0.0f); // begin the queued controller frame
        f.controller->conclude();
        CHECK_EQ(g_sentPayloads.size(), size_t(1));
        if (g_sentPayloads.size() == 1)
        {
            const CraftFillSlotData *const sent = dynamic_cast<const CraftFillSlotData *>(g_sentPayloads.back().get());
            CHECK(sent && sent->ingredient == 7001 && sent->slot == 0 && sent->option == 0 && sent->sequence == CCM::getSequence(4));
        }
        CHECK_EQ(CCM::getSlotTransferStatus(0), 1);
        CHECK(has("emit:SlotTransfer:1"));
        g_log.clear();
        f.deliver(intResponse(0x107, 0, CCM::getSequence(4)), 0x10c);
        CHECK_EQ(CCM::getSlotTransferStatus(0), 0);
        CHECK(has("emit:SlotTransfer:1"));
        // and an emptying of the slot answered with an error code of the server (0x13 bad target hopper)
        g_log.clear();
        CCM::removeFromSlot(0, NetworkId(555));
        f.controller->alter(0.0f);
        f.controller->conclude();
        CHECK_EQ(g_sentPayloads.size(), size_t(2));
        if (g_sentPayloads.size() == 2)
        {
            const CraftEmptySlotData *const sent = dynamic_cast<const CraftEmptySlotData *>(g_sentPayloads.back().get());
            CHECK(sent && sent->slot == 0 && sent->container == 555 && sent->sequence == CCM::getSequence(4));
        }
        CHECK(has("msg:264:slot=0:container=555:seq=" + std::to_string(CCM::getSequence(4))));
        CHECK_EQ(CCM::getSlotTransferStatus(0), -1);
        g_log.clear();
        f.deliver(intResponse(0x108, 0x13, CCM::getSequence(4)), 0x10c);
        CHECK(has("info:" + T("err_bad_target_hopper")));
        CHECK_EQ(CCM::getSlotTransferStatus(0), 0);

        // assembly: nextCraftingStage, then 0x1be with the sequence and the result code (success, 4)
        g_log.clear();
        f.craft.level = 2;
        CCM::assemble(true);
        CHECK(has("cmd:" + crcNext + ":0:" + std::to_string(CCM::getSequence(0))));
        g_log.clear();
        f.craft.stage = 3;
        f.deliver(intResponse(0x1be, 4, CCM::getSequence(0)), 0x1be);
        CHECK(has("emit:StageChange:3"));
        CHECK(narrow(CCM::getLocalizedAssemblyResult()) == T("success_ass"));

        // experimentation: the points go out in 0x106, the answer 0x113 comes back with the sequence
        std::vector<std::pair<int, int> > points;
        points.push_back(std::make_pair(1, 3));
        points.push_back(std::make_pair(4, 5));
        g_log.clear();
        CCM::experiment(points);
        f.controller->alter(0.0f);
        f.controller->conclude();
        CHECK_EQ(g_sentPayloads.size(), size_t(3));
        if (g_sentPayloads.size() == 3)
        {
            const CraftExperimentData *const sent = dynamic_cast<const CraftExperimentData *>(g_sentPayloads.back().get());
            CHECK(sent && sent->sequence == CCM::getSequence(7) && sent->attributes.size() == 2 && sent->attributes[0].attribute == 1 &&
                  sent->attributes[0].points == 3 && sent->attributes[1].attribute == 4 && sent->attributes[1].points == 5);
        }
        CHECK(has("msg:262:seq=" + std::to_string(CCM::getSequence(7)) + ":total=8:1/3;4/5;"));
        g_log.clear();
        f.deliver(intResponse(0x113, 5, CCM::getSequence(7)), 0x113);
        CHECK(has("emit:Experiment:0"));
        CHECK(!has("info:" + T("err_experiment")));

        // customization: the next stage request, 0x1be (success) announces the customization stage
        g_log.clear();
        f.craft.stage = 3;
        CCM::customize();
        CHECK(has("cmd:" + crcNext + ":0:" + std::to_string(CCM::getSequence(2))));
        g_log.clear();
        f.craft.stage = 4;
        f.deliver(intResponse(0x1be, 4, CCM::getSequence(2)), 0x1be);
        CHECK(has("emit:Customize:4"));

        // finish -> prototype: complete() sends the customization (0x15a), the server accepts, nextCraftingStage to the finish stage, then createPrototype
        CCM::setFinalState(CCM::FS_proto);
        g_log.clear();
        CCM::complete(true, false);
        f.controller->alter(0.0f);
        f.controller->conclude();
        CHECK_EQ(g_sentPayloads.size(), size_t(4));
        if (g_sentPayloads.size() == 4)
        {
            const CraftCustomizationData *const sent = dynamic_cast<const CraftCustomizationData *>(g_sentPayloads.back().get());
            CHECK(sent && sent->flag == 255 && sent->appearanceIndex == 0);
        }
        CHECK(has("msg:346:name=:appearance=-1:count=0:n=0") || has("msg:346"));
        g_log.clear();
        f.deliver(intResponse(0x15a, 0, 0), 0x10c);
        CHECK(has("cmd:" + crcNext + ":0:" + std::to_string(CCM::getSequence(6))));
        g_log.clear();
        f.craft.stage = 5;
        f.deliver(intResponse(0x1be, 4, CCM::getSequence(6)), 0x1be);
        CHECK(has("cmd:" + crcProto + ":0:" + std::to_string(CCM::getSequence(5)) + " 1"));
        g_log.clear();
        f.deliver(intResponse(0x10a, 1, CCM::getSequence(5)), 0x10c);
        CHECK(has("emit:Complete:1"));

        // 0x1c2: the server ends the session (a byte: false = not a normal exit)
        GenericByteValueData ended;
        ended.value = 1;
        g_log.clear();
        f.deliver(ended, 0x1c2);                                 // normal exit: the windows close themselves
        CHECK(g_log.empty());
        CHECK(CCM::Ids::craftingTool.isValid());
        ended.value = 0;
        f.deliver(ended, 0x1c2);
        CHECK(has("emit:SessionEnded:1"));
        CHECK(!CCM::Ids::craftingTool.isValid());
        CHECK(CCM::getSchematics().empty());
        CHECK(CCM::getSlots().empty());
        CHECK_EQ(ControllerWireBridge::getDroppedCount(), 0);
        ControllerWireBridge::install(nullptr);
        networkHooks.sendControllerMessage = previousSend;
        clientHooks.getPlayer = previousPlayer;
        g_playerForWire = nullptr;
        f.craft.queueController = nullptr;
        f.owner->setController(nullptr); // owns and deletes f.controller
        f.controller = nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------- the notifications forwarded to the pages
    void testForwarders()
    {
        std::printf("-- ManufactureSchematicObject::ChangeSignal and DraftSchematicManager::Changed reach the pages' tags\n");
        Fixture f;
        ManufactureSchematicObject *const manf = makeSchematic(std::vector<SlotFill>(), 9100);
        manf->onIngredientsChanged();                            // the ChangeSignal notification, then Ingredients
        CHECK(has("emit:ManufactureSchematicChanged:9100"));

        // DraftSchematicManager::refresh emits Changed for the player creature (an empty schematic list builds no info)
        struct Host : public DraftSchematicManager::Host
        {
            Host() : dummy(0) {}
            char dummy;
            DraftSchematicManager::PlayerDraftSchematics none;
            virtual const void *getPlayerCreature() { return &dummy; }
            virtual const void *getPlayerObject() { return &dummy; }
            virtual const DraftSchematicManager::PlayerDraftSchematics *getDraftSchematics(const void *) { return &none; }
            virtual void emitChanged(const void *) { g_log.push_back("host:changed"); }
            virtual void enqueueCommand(uint32_t, const std::string &) {}
        } host;
        DraftSchematicManager::setHost(&host);
        g_log.clear();
        DraftSchematicManager::refresh();
        CHECK(has("host:changed"));
        CHECK(has("emit:DraftSchematicsChanged"));
        DraftSchematicManager::setHost(nullptr);
        CraftSessionBindings::remove();
        g_log.clear();
        manf->onIngredientsChanged();
        CHECK(!has("emit:ManufactureSchematicChanged:9100"));
        CraftSessionBindings::install();
    }

    // -------------------------------------------------------------------------------------------------------------------------------------- the text builders
    const char *const kSlotIndent = "\\>012";
    const char *const kOptionIndent = "\\>024";
    const char *const kZero = "\\>000";

    void testSlotAndOptionText()
    {
        std::printf("-- createSlotDescription / createOptionDescription\n");
        DraftSlot slot;
        slot.name = StringId("craft_weapon_ingredients", "slot_a");
        slot.optional = false;
        slot.options.push_back(makeOption("option_x", Crafting::IT_item, "thing", 3));
        slot.options.push_back(makeOption("option_y", Crafting::IT_resourceType, "unknown resource", 2));

        Unicode::String name, desc, options;
        DraftSchematicText::createSlotDescription(slot, nullptr, name, desc, options);
        CHECK(narrow(name) == std::string("\\#ffff88Slot A\\#."));
        CHECK(narrow(desc) == "Describes A");
        const std::string expected =
            std::string(kSlotIndent) + "\\#ffffff-   Option X\\#.\n" + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n" +
            kSlotIndent + "\\#ffffff-   Option Y\\#.\n" + kOptionIndent + T("draft_slot_option_req_resclass_prose") + kZero + "\n";
        CHECK(narrow(options) == expected);
        if (narrow(options) != expected)
            std::printf("  got [%s]\n", narrow(options).c_str());

        // one option: no name line; an optional slot says so; a slot without a description table entry leaves the description empty
        DraftSlot single;
        single.name = StringId("craft_weapon_ingredients", "slot_b");
        single.optional = true;
        single.options.push_back(makeOption("option_x", Crafting::IT_item, "thing", 1));
        DraftSchematicText::createSlotDescription(single, nullptr, name, desc, options);
        CHECK(narrow(name) == std::string("\\#ffff88Slot B (optional)\\#."));
        CHECK(desc.empty());
        CHECK(narrow(options) == std::string(kSlotIndent) + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n");

        // no options at all
        DraftSlot empty;
        empty.name = StringId("craft_weapon_ingredients", "slot_a");
        DraftSchematicText::createSlotDescription(empty, nullptr, name, desc, options);
        CHECK(narrow(options) == std::string(kSlotIndent) + "\\#ff0000" + T("draft_slot_no_options") + "\\#." + kZero + "\n");

        // the option with its description, a templates with more than one needed uses the factory / generic prose (no template needed to look up: the strings are chosen by type)
        Unicode::String text;
        CHECK(DraftSchematicText::createOptionDescription(slot, nullptr, 0, text, false, true));
        CHECK(narrow(text) == std::string(kSlotIndent) + "    Describes X\n" + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n");
        text.clear();
        CHECK(!DraftSchematicText::createOptionDescription(slot, nullptr, -1, text, true, true));
        CHECK(!DraftSchematicText::createOptionDescription(slot, nullptr, 2, text, true, true));
        CHECK(text.empty());

        // a slot of the manufacture schematic that holds an ingredient of this option: the loaded prose follows the requirement
        std::vector<std::pair<uint64_t, int> > ing;
        ing.push_back(std::make_pair(static_cast<uint64_t>(7777), 2));
        ing.push_back(std::make_pair(static_cast<uint64_t>(7778), 3));
        SlotFill fill = { "slot_a", Crafting::IT_item, ing, 1.0f, 0, 0 };
        ManufactureSchematicObject *const manf = makeSchematic(std::vector<SlotFill>(1, fill), 9200);
        text.clear();
        CHECK(DraftSchematicText::createOptionDescription(slot, manf, 0, text, false, false));
        CHECK(narrow(text) == std::string(kSlotIndent) + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n" + kOptionIndent + T("draft_slot_option_loaded_item_prose") + kZero + "\n");
        // the other option of the slot is not the loaded one
        text.clear();
        CHECK(DraftSchematicText::createOptionDescription(slot, manf, 1, text, false, false));
        CHECK(narrow(text).find(T("draft_slot_option_loaded_item_prose")) == std::string::npos);
    }

    void testFormatAttribs()
    {
        std::printf("-- formatAttribs / the complexity bands\n");
        DraftSchematicInfo info(std::make_pair(1u, 2u));
        // no slots yet: the waiting text, then (not minimal) the weights waiting text after a new line
        Unicode::String attribs;
        DraftSchematicText::formatAttribs(info, attribs, true, nullptr);
        CHECK(narrow(attribs) == T("draft_slots_waiting_data"));
        attribs.clear();
        DraftSchematicText::formatAttribs(info, attribs, false, nullptr);
        CHECK(narrow(attribs) == T("draft_slots_waiting_data") + "\n" + T("draft_attribs_waiting_data"));

        DraftSchematicInfo::SlotVector slots;
        DraftSlot a;
        a.name = StringId("craft_weapon_ingredients", "slot_a");
        a.options.push_back(makeOption("option_x", Crafting::IT_item, "thing", 1));
        DraftSlot b;
        b.name = StringId("craft_weapon_ingredients", "slot_b");
        slots.push_back(a);
        slots.push_back(b);
        info.setSlots(slots);
        info.setComplexity(16);
        info.setManufactureSchematicVolume(4);
        attribs.clear();
        DraftSchematicText::formatAttribs(info, attribs, true, nullptr);
        const std::string head = std::string("\\#pcontrast1 Complexity:   \\>024\\#.16") + kZero + "\n" + T("complexity_level_1") + "\n" +
                                 "\\#pcontrast1 Volume:   \\>024\\#.4" + kZero + "\n";
        const std::string slotA = "\\#ffff88Slot A\\#.\n";
        const std::string slotB = "\\#ffff88Slot B\\#.\n";
        CHECK(narrow(attribs) == head + slotA + slotB);
        if (narrow(attribs) != head + slotA + slotB)
            std::printf("  got [%s]\n", narrow(attribs).c_str());

        // not minimal: the option descriptions follow each slot, then a new line and the weights text
        attribs.clear();
        DraftSchematicText::formatAttribs(info, attribs, false, nullptr);
        const std::string optionsA = std::string(kSlotIndent) + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n";
        const std::string optionsB = std::string(kSlotIndent) + "\\#ff0000" + T("draft_slot_no_options") + "\\#." + kZero + "\n";
        CHECK(narrow(attribs) == head + slotA + optionsA + slotB + optionsB + "\n" + T("draft_attribs_waiting_data"));

        // the complexity bands: <= 15 level 0, <= 20 level 1, above level 2
        const struct { int complexity; const char *level; } bands[] = { { 0, "complexity_level_0" }, { 15, "complexity_level_0" }, { 16, "complexity_level_1" },
                                                                         { 20, "complexity_level_1" }, { 21, "complexity_level_2" }, { 99, "complexity_level_2" } };
        for (size_t i = 0; i < sizeof(bands) / sizeof(bands[0]); ++i)
        {
            info.setComplexity(bands[i].complexity);
            attribs.clear();
            DraftSchematicText::formatAttribs(info, attribs, true, nullptr);
            CHECK(narrow(attribs).find(T(bands[i].level)) != std::string::npos);
        }
    }

    typedef DraftSchematicInfo::CachedAttribWeights Caw;

    void addCached(DraftSchematicInfo &info, const Unicode::String &experiment, const Unicode::String &attribute, int min, int max,
                   const std::vector<std::pair<const char *, std::pair<int, int> > > &weights)
    {
        DraftSchematicInfo::CachedExpAttribWeightMap &cache = const_cast<DraftSchematicInfo::CachedExpAttribWeightMap &>(info.getCachedExpAttribWeights());
        Caw caw;
        caw.attribMin = min;
        caw.attribMax = max;
        for (size_t i = 0; i < weights.size(); ++i)
            caw.weights[Unicode::narrowToWide(weights[i].first)] = weights[i].second;
        cache[experiment].insert(std::make_pair(attribute, caw));
    }

    void testWeightsAndMatch()
    {
        std::printf("-- formatDraftAttribWeights / calculateResourceMatch\n");
        DraftSchematicText::resetAttributeTableForTest();
        DraftSchematicInfo info(std::make_pair(3u, 4u));
        Unicode::String out;
        CHECK(!DraftSchematicText::formatDraftAttribWeights(info, out, Unicode::String(), true, nullptr));       // nothing received: the waiting text
        CHECK(narrow(out) == T("draft_attribs_waiting_data"));
        CHECK(DraftSchematicText::isAttributeTableBuiltForTest());                                                // built by the first call
        DraftSchematicText::resetAttributeTableForTest();
        CHECK(DraftSchematicText::calculateResourceMatch(info, NetworkId(6001)) == 0.0f);                          // no weights received

        // the weights arrive (the shared template of this crc pair is unknown: the call warns and caches nothing, the received flag is set)
        info.setResourceWeights(DraftSchematicInfo::AttribWeightVector(), DraftSchematicInfo::AttribWeightVector());
        CHECK(info.areWeightsReceived());
        typedef std::vector<std::pair<const char *, std::pair<int, int> > > Weights;
        Weights w1;
        w1.push_back(std::make_pair("Quality", std::make_pair(6, 60)));
        w1.push_back(std::make_pair("Toughness", std::make_pair(4, 40)));
        addCached(info, Unicode::narrowToWide("Exp1"), Unicode::narrowToWide("A1"), 0, 100, w1);
        Weights w2;
        w2.push_back(std::make_pair("Flavor", std::make_pair(1, 100)));
        addCached(info, Unicode::narrowToWide("Exp2"), Unicode::narrowToWide("A2"), 1, 5, w2);
        Weights fixed;
        fixed.push_back(std::make_pair("Quality", std::make_pair(1, 100)));
        addCached(info, Unicode::narrowToWide("Exp2"), Unicode::narrowToWide("Fixed"), 5, 5, fixed);                // min == max: not modifiable, never listed
        Weights misc;
        misc.push_back(std::make_pair("Decay", std::make_pair(2, 100)));
        addCached(info, Unicode::String(1, static_cast<Unicode::unicode_char_t>(0x4000)), Unicode::narrowToWide("M1"), 0, 10, misc);

        ObjectAttributeManager::AttributeVector attributes;
        attributes.push_back(std::make_pair(std::string("res_quality"), Unicode::narrowToWide("800")));
        attributes.push_back(std::make_pair(std::string("res_toughness"), Unicode::narrowToWide("500")));
        attributes.push_back(std::make_pair(std::string("res_flavor"), Unicode::narrowToWide("900")));
        ObjectAttributeManager::install();
        ObjectAttributeManager::updateAttributes(NetworkId(6001), attributes);

        // the attribute table of the original is only built by the first formatDraftAttribWeights: before it no localised name maps to a resource attribute id and nothing counts
        CHECK(DraftSchematicText::calculateResourceMatch(info, NetworkId(6001)) == 0.0f);

        // the weights text: the experiment names in map order (the 0x4000 marker sorts after the letters? no: it is a code unit above 'z'), the modifiable attributes, their percent lines
        out.clear();
        CHECK(DraftSchematicText::formatDraftAttribWeights(info, out, Unicode::String(), true, nullptr));
        CHECK(DraftSchematicText::isAttributeTableBuiltForTest());
        const std::string weightsText =
            std::string("\\#pcontrast3 Exp1") + kZero + "\n" +
            "\\>012\\#.\\#pcontrast1 A1" + kZero + "\n" +
            "\\>024\\#.Quality:   \\>128\\#.60%" + kZero + "\n" + "\\>024\\#.Toughness:   \\>128\\#.40%" + kZero + "\n" +
            "\\#pcontrast3 Exp2" + kZero + "\n" +
            "\\>012\\#.\\#pcontrast1 A2" + kZero + "\n" +
            "\\>024\\#.Flavor:   \\>128\\#.100%" + kZero + "\n" +
            "\\#pcontrast3 " + T("draft_attrib_misc") + kZero + "\n" +
            "\\>012\\#.\\#pcontrast1 M1" + kZero + "\n" +
            "\\>024\\#.Decay:   \\>128\\#.100%" + kZero + "\n";
        CHECK(narrow(out) == weightsText);
        if (narrow(out) != weightsText)
            std::printf("  got [%s]\n", narrow(out).c_str());

        // the experiment filter and the "no weights" mode (attribute names only)
        out.clear();
        CHECK(DraftSchematicText::formatDraftAttribWeights(info, out, Unicode::narrowToWide("Exp2"), false, nullptr));
        CHECK(narrow(out) == std::string("\\#pcontrast3 Exp2") + kZero + "\n" + "\\>012\\#.\\#pcontrast1 A2" + kZero + "\n");

        // the rating: sum(percent * value * 1e-5) / sum(percent * 0.01) over the modifiable attributes the resource has a value for
        //   Exp1: 60 * 800 + 40 * 500 = 68000 -> 0.68 over 1.0;  Exp2/A2: 100 * 900 -> 0.9 over 1.0;  misc: Decay is not an attribute of this resource (not counted)
        const float match = DraftSchematicText::calculateResourceMatch(info, NetworkId(6001));
        CHECK(match > 0.789f && match < 0.791f);
        // bit exact: the original does fild / fmul by the FLOAT constants 1e-05f and 0.01f / fadd / fstp float, accumulated in map order
        // (Quality 48000, Toughness 20000, Flavor 90000): the sums are 1.58f and 1.9999999f, the quotient 0x3f4a3d72 (with double constants: 2.0f and 0x3f4a3d71)
        {
            uint32_t bits = 0;
            std::memcpy(&bits, &match, sizeof(bits));
            CHECK_EQ(bits, static_cast<uint32_t>(0x3f4a3d72u));
        }
        // an unknown resource id has no attribute list: nothing counts
        CHECK(DraftSchematicText::calculateResourceMatch(info, NetworkId(6002)) == 0.0f);
        // a resource that has only one of the attributes
        ObjectAttributeManager::AttributeVector partial;
        partial.push_back(std::make_pair(std::string("res_flavor"), Unicode::narrowToWide("250")));
        ObjectAttributeManager::updateAttributes(NetworkId(6003), partial);
        const float partialMatch = DraftSchematicText::calculateResourceMatch(info, NetworkId(6003));
        CHECK(partialMatch > 0.249f && partialMatch < 0.251f);

        // the considerResource rows of formatDraftAttribWeights: a resource container whose type has attributes, one without attributes ("Loading..."), a weight the
        // resource has no value for ("-- x --% = ----"); the colour bands (<= 332 red, < 666 yellow) and the printf arguments of the original:
        // value, percent, (double)(percent * value) * 0.01f -> 5 x 70% = 3.4999999 prints "   3", 335 x 30% = 100.49999 prints " 100"
        {
            DraftSchematicInfo rated(std::make_pair(7u, 8u));
            rated.setResourceWeights(DraftSchematicInfo::AttribWeightVector(), DraftSchematicInfo::AttribWeightVector());
            Weights w3;
            w3.push_back(std::make_pair("Flavor", std::make_pair(1, 100)));
            w3.push_back(std::make_pair("Quality", std::make_pair(7, 70)));
            w3.push_back(std::make_pair("Toughness", std::make_pair(3, 30)));
            addCached(rated, Unicode::narrowToWide("Exp3"), Unicode::narrowToWide("A3"), 0, 100, w3);
            ObjectAttributeManager::AttributeVector low;
            low.push_back(std::make_pair(std::string("res_quality"), Unicode::narrowToWide("5")));
            low.push_back(std::make_pair(std::string("res_toughness"), Unicode::narrowToWide("335")));
            ObjectAttributeManager::updateAttributes(NetworkId(6004), low);

            ClientTangibleObjectTemplate *const rcTemplate = new ClientTangibleObjectTemplate("object/resource_container/test/shared_unit.iff");
            ResourceContainerObject *const rc = new ResourceContainerObject(rcTemplate);
            {
                Archive::ByteStream d;                                       // shared package: 12 = resource type
                Archive::put(d, static_cast<uint16_t>(1));
                Archive::put(d, static_cast<uint16_t>(12));
                Archive::put(d, static_cast<int64_t>(6004));
                Archive::ReadIterator dr = d.begin();
                rc->applyDeltas(ClientObject::PI_shared, dr);
                Archive::ByteStream n;                                       // shared_np package: 4 = resource name
                Archive::put(n, static_cast<uint16_t>(1));
                Archive::put(n, static_cast<uint16_t>(4));
                Archive::put(n, Unicode::narrowToWide("Iron"));
                Archive::ReadIterator nr = n.begin();
                rc->applyDeltas(ClientObject::PI_sharedNp, nr);
            }
            CHECK(rc->getResourceType() == NetworkId(6004));
            CHECK(narrow(rc->getResourceName()) == "Iron");

            const std::string row = std::string("\\>024\\#.Iron:   \\>128\\#.");
            out.clear();
            CHECK(DraftSchematicText::formatDraftAttribWeights(rated, out, Unicode::narrowToWide("Exp3"), true, rc));
            const std::string ratedText =
                std::string("\\#pcontrast3 Exp3") + kZero + "\n" +
                "\\>012\\#.\\#pcontrast1 A3" + kZero + "\n" +
                "\\>024\\#.Flavor:   \\>128\\#.100%" + kZero + "\n" + row + "-- x --% = ----" + kZero + "\n" +
                "\\>024\\#.Quality:   \\>128\\#.70%" + kZero + "\n" + row + "\\#ff0000" + "5 x 70% =    3" + kZero + "\n" +
                "\\>024\\#.Toughness:   \\>128\\#.30%" + kZero + "\n" + row + "\\#ffff00" + "335 x 30% =  100" + kZero + "\n";
            CHECK(narrow(out) == ratedText);
            if (narrow(out) != ratedText)
                std::printf("  got [%s]\n", narrow(out).c_str());

            // a resource type without an attribute list: every weight row says "Loading..."
            {
                Archive::ByteStream d;
                Archive::put(d, static_cast<uint16_t>(1));
                Archive::put(d, static_cast<uint16_t>(12));
                Archive::put(d, static_cast<int64_t>(6005));
                Archive::ReadIterator dr = d.begin();
                rc->applyDeltas(ClientObject::PI_shared, dr);
            }
            out.clear();
            CHECK(DraftSchematicText::formatDraftAttribWeights(rated, out, Unicode::narrowToWide("Exp3"), true, rc));
            const std::string loadingText =
                std::string("\\#pcontrast3 Exp3") + kZero + "\n" +
                "\\>012\\#.\\#pcontrast1 A3" + kZero + "\n" +
                "\\>024\\#.Flavor:   \\>128\\#.100%" + kZero + "\n" + row + "Loading..." + kZero + "\n" +
                "\\>024\\#.Quality:   \\>128\\#.70%" + kZero + "\n" + row + "Loading..." + kZero + "\n" +
                "\\>024\\#.Toughness:   \\>128\\#.30%" + kZero + "\n" + row + "Loading..." + kZero + "\n";
            CHECK(narrow(out) == loadingText);
            if (narrow(out) != loadingText)
                std::printf("  got [%s]\n", narrow(out).c_str());
            delete rc;
            delete rcTemplate;
        }
        ObjectAttributeManager::remove();
    }

    // --------------------------------------------------------------------------------------------------------------------------------- the production host
    void testProductionHost()
    {
        std::printf("-- the production CraftingHost: the session state, the text seams, no UNIMPLEMENTED for the bound seams\n");
        Fixture f;
        CraftingHost::resetUnimplementedReports();
        CraftSessionBindings::remove();
        ScreenHostsInternal::installCraftingHosts();
        CHECK(ScreenHostsInternal::isCraftingHostsInstalled());
        CHECK(CraftSessionBindings::isInstalled());                          // installed with the hosts

        CraftingHost &host = CraftingHost::get();
        f.craft.stage = 2;
        CHECK_EQ(host.findCurrentStage(), 2);
        CHECK(&host.getSlots() == &CCM::getSlots());
        CHECK(&host.getSchematics() == &CCM::getSchematics());
        CHECK(&host.getCurrentDraftSchematicCrc() == &CCM::getCurrentDraftSchematicCrc());
        CHECK(host.getCraftingTool() == nullptr);

        DraftSlot slot;
        slot.name = StringId("craft_weapon_ingredients", "slot_a");
        slot.options.push_back(makeOption("option_x", Crafting::IT_item, "thing", 1));
        ManufactureSchematicObject *const manf = makeSchematic(std::vector<SlotFill>(), 9300);
        Unicode::String one, two, three;
        host.createSlotDescription(slot, *manf, one, two, three);
        CHECK(narrow(one) == "\\#ffff88Slot A\\#.");
        CHECK(narrow(two) == "Describes A");
        CHECK(narrow(three) == std::string(kSlotIndent) + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n");
        Unicode::String desc;
        CHECK(host.createOptionDescription(slot, manf, 0, desc));
        CHECK(narrow(desc) == std::string(kSlotIndent) + "\\#ffffff-   Option X\\#.\n" + "    Describes X\n" + kOptionIndent + T("draft_slot_option_req_item_prose") + kZero + "\n");
        CHECK(!host.createOptionDescription(slot, manf, 5, desc));

        DraftSchematicInfo info(std::make_pair(5u, 6u));
        CHECK(host.calculateResourceMatch(info, NetworkId(1)) == 0.0f);      // no weights received
        ClientObject *const draftObject = makeClientObject(9400);
        Unicode::String header, d, attribs;
        CHECK(!host.formatDraftDescription(*draftObject, header, d, attribs, nullptr));   // an object that is no draft schematic's client object

        // the experiment attribute / summary tooltip seam of the production CraftResultHost: formatDraftAttribWeights(info, out, name, false, 0); weights not received yet
        Unicode::String tooltip;
        CraftResultHost::host().formatDraftAttribWeights(info, tooltip, Unicode::narrowToWide("Exp1"));
        CHECK(narrow(tooltip) == T("draft_attribs_waiting_data"));

        CHECK(!CraftingHost::wasReported("CraftingHost::createSlotDescription (DraftSchematicInfo)"));
        CHECK(!CraftingHost::wasReported("CraftingHost::createOptionDescription (DraftSchematicInfo)"));
        CHECK(!CraftingHost::wasReported("CraftingHost::calculateResourceMatch (DraftSchematicInfo)"));
        CHECK(!CraftingHost::wasReported("CraftingHost::formatDraftDescription (DraftSchematicManager::formatDescriptionIfNewer)"));
        CHECK(!CraftingHost::wasReported("CraftingHost::findCurrentStage (CuiCraftManager)"));
        CHECK(!CraftingHost::wasReported("CraftingHost::getSlots (CuiCraftManager)"));

        ScreenHostsInternal::removeCraftingHosts();
        CHECK(!CraftSessionBindings::isInstalled());
        CHECK(!ScreenHostsInternal::isCraftingHostsInstalled());
        CraftSessionBindings::install();     // the fixture removes it again
    }

    // the other consumers
    // The icon tooltip (CuiIconManager) and the item info panel (SwgCuiInventoryInfo) reach the draft builder through the
    // production CuiIconHost / ExamineHost::Host; the icon host keeps the 3D widget package's viewer factory of the host it replaces.
    class SentinelIconHost : public CuiIconHost
    {
    public:
        CuiIconViewer *createObjectListViewer() override { ++created; return reinterpret_cast<CuiIconViewer *>(static_cast<uintptr_t>(0x1234)); }
        int created = 0;
    };

    void testOtherDraftConsumers()
    {
        std::printf("-- W14 final: the production icon / examine hosts reach DraftSchematicManager::formatDescriptionIfNewer\n");
        Fixture f;
        SentinelIconHost widgets;
        CuiIconHost::setHost(&widgets);
        ScreenHostsInternal::installIconHost();
        CHECK(ScreenHostsInternal::isIconHostInstalled());
        CHECK(&CuiIconHost::get() != &widgets);
        CHECK(CuiIconHost::get().createObjectListViewer() == reinterpret_cast<CuiIconViewer *>(static_cast<uintptr_t>(0x1234)));
        CHECK_EQ(widgets.created, 1);                                       // the replaced host's factory, not the logging default

        ClientObject *const notADraft = makeClientObject(9500);
        Unicode::String header, d, attribs;
        int frame = 77;
        CHECK(!CuiIconHost::get().formatDraftSchematicDescriptionIfNewer(*notADraft, header, d, attribs, true, frame));
        CHECK_EQ(frame, 77);                                                // found no info: nothing touched
        CHECK(!CuiIconHost::get().hasSpriteAppearance(*notADraft));         // no appearance at all

        ScreenHostsInternal::installExamineHost();
        CHECK(ScreenHostsInternal::isExamineHostInstalled());
        frame = 0;
        header = Unicode::narrowToWide("keep");
        CHECK(!ExamineHost::host().formatDraftSchematic(*notADraft, header, d, attribs, frame));
        CHECK(narrow(header) == "keep");
        CHECK_EQ(frame, 0);
        ScreenHostsInternal::removeExamineHost();

        ScreenHostsInternal::removeIconHost();
        CHECK(!ScreenHostsInternal::isIconHostInstalled());
        CHECK(&CuiIconHost::get() == &widgets);                             // the replaced host is back
        CuiIconHost::setHost(nullptr);
    }

    // Real production host lookup for a local object, which cannot be resolved via NetworkIdManager.
    void testLocalPreviewPaletteHost()
    {
        std::printf("-- production dialogs host: palette on an id-less crafting preview\n");
        CustomizationData::install();
        BasicRangedIntCustomizationVariable::install();
        PaletteColorCustomizationVariable::install();
        PaletteArgb palette(8);
        Object *const preview = new Object;
        CHECK(preview->getNetworkId().getValue() == 0);
        CustomizationDataProperty *const property = new CustomizationDataProperty(*preview);
        preview->addProperty(*property);
        CustomizationData *const data = property->getCustomizationData();
        CHECK(data != nullptr);
        if (data)
        {
            data->addVariableTakeOwnership("/private/color", new PaletteColorCustomizationVariable(&palette, 1));
            data->addVariableTakeOwnership("color", new BasicRangedIntCustomizationVariable(0, 3, 8));
            data->addVariableTakeOwnership("/private/secondary", new PaletteColorCustomizationVariable(&palette, 2));
            data->addVariableTakeOwnership("/shared_owner/mixed", new BasicRangedIntCustomizationVariable(0, 3, 8));
            data->addVariableTakeOwnership("/private/mixed", new PaletteColorCustomizationVariable(&palette, 2));
            data->release();
            ScreenHostsInternal::installDialogsHost();
            CuiPaletteVariable *const variable = CuiDialogsHost::get().findPaletteVariable(*preview, "/private/color");
            CHECK(variable != nullptr);
            if (variable)
            {
                CHECK_EQ(variable->getValue(), 1);
                variable->setValue(5);
                CHECK_EQ(variable->getValue(), 5);
                delete variable;
            }
            // stops at the first existing variable; the palette cast is
            // made afterward. An incompatible direct match must not
            // fall through to a palette variable in /private.
            preview->setNetworkId(NetworkId(90999));
            CuiPaletteVariable *const incompatible = CuiColorPicker::findVariable(preview->getNetworkId(), "color", 2);
            CHECK(incompatible == nullptr);
            delete incompatible;
            CuiPaletteVariable *const objectIncompatible = CuiColorPicker::findVariable(*preview, "color", 2);
            CHECK(objectIncompatible == nullptr);
            delete objectIncompatible;
            CuiPaletteVariable *const fallback = CuiColorPicker::findVariable(preview->getNetworkId(), "secondary", 2);
            CHECK(fallback && fallback->getValue() == 2);
            delete fallback;
            CuiPaletteVariable *const objectFallback = CuiColorPicker::findVariable(*preview, "secondary", 2);
            CHECK(objectFallback && objectFallback->getValue() == 2);
            delete objectFallback;
            CuiPaletteVariable *const sharedBlocksPrivate = CuiColorPicker::findVariable(preview->getNetworkId(), "mixed", 3);
            CHECK(sharedBlocksPrivate == nullptr);
            delete sharedBlocksPrivate;
            CuiPaletteVariable *const objectSharedBlocksPrivate = CuiColorPicker::findVariable(*preview, "mixed", 3);
            CHECK(objectSharedBlocksPrivate == nullptr);
            delete objectSharedBlocksPrivate;
            ScreenHostsInternal::removeDialogsHost();
        }
        delete preview;
        CustomizationData::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&reportSink);
    PerThreadData::install();
    ObjectTemplateList::install(false);
    PerThreadData::threadInstall();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };       // objects are found by id (CachedNetworkId::getObject)
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    installTables();
    CCM::install();                                   // the message box listener (the boxes of the wait states are closed through it)
    testConversion();
    testOutboundCraftWire();
    testHookChain();
    testSessionScript();
    testForwarders();
    testSlotAndOptionText();
    testFormatAttribs();
    testWeightsAndMatch();
    testProductionHost();
    testOtherDraftConsumers();
    testLocalPreviewPaletteHost();
    std::printf("w14_01_crafting_session_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
