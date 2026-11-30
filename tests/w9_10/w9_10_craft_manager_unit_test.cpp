// w9_10_craft_manager_unit_test -- behaviour of CuiCraftManager with expectations derived by hand from the original's behaviour
// (see src/client/cuiGame/managers/CuiCraftManager.h).  No game installation is needed: the neighbours (the player, the
// message boxes, the command queue, the tool's session switch) are scripted through CuiCraftManagerHost / CuiManagersHost; the manufacture schematic is the real
// ManufactureSchematicObject with a synchronized ui; the string tables are in memory (every id of "ui_craft" reads "T:<name>").
#include "TestHarness.h"
#include "CraftingTestSupport.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "Controller.h"
#include "CraftResultManagerHost.h"
#include "CraftingManagerHost.h"
#include "ResourceTypeManager.h"
#include "Crc.h"
#include "CuiCraftManager.h"
#include "CuiCraftManagerHost.h"
#include "CuiManagersHost.h"
#include "CuiStringIdsCraft.h"
#include "Fatal.h"
#include "IntangibleObject.h"
#include "MessageQueueCraftFillSlot.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ObjectTemplateList.h"
#include "PerThreadData.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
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
        std::printf("  [report] %s\n", text);
    }

    std::vector<std::string> g_log;     // every observable call, in order

    std::string narrow(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    std::string T(const char *name) { return std::string("T:") + name; }

    int countOf(const std::string &entry)
    {
        int n = 0;
        for (size_t i = 0; i < g_log.size(); ++i)
            if (g_log[i] == entry)
                ++n;
        return n;
    }
    bool has(const std::string &entry) { return countOf(entry) != 0; }
    bool warned(const char *fragment)
    {
        for (size_t i = 0; i < g_warnings.size(); ++i)
            if (g_warnings[i].find(fragment) != std::string::npos)
                return true;
        return false;
    }
    void clearLogs()
    {
        g_log.clear();
        g_warnings.clear();
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------- the scripted neighbours
    class ScriptManagersHost : public CuiManagersHost
    {
    public:
        ScriptManagersHost() : offline(false), controller(true) {}
        bool offline, controller;
        virtual bool isOfflineMode() { return offline; }
        virtual bool playerHasController() { return controller; }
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
        ScriptCraftHost() : single(false), controller(true), stage(0), level(0), points(8), station(nullptr), confirm(false), nextBox(1) {}
        bool single, controller;
        int stage, level, points;
        ClientObject *station;
        bool confirm;
        int nextBox;

        virtual bool isSinglePlayer() { return single; }
        virtual bool hasController() { return controller; }
        virtual int getPlayerCraftingStage() { return stage; }
        virtual int getPlayerCraftingLevel() { return level; }
        virtual int getPlayerExperimentPoints() { return points; }
        virtual ClientObject *getCraftingStation() { return station; }
        virtual bool getConfirmCrafting() { return confirm; }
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
        virtual void simulatorStartCrafting() { g_log.push_back("sim:start"); }
        virtual void simulatorRequestDraftSlots() { g_log.push_back("sim:slots"); }
        virtual void simulatorStopCrafting() { g_log.push_back("sim:stop"); }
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
            else if (const MessageQueueCraftCustomization *c = dynamic_cast<const MessageQueueCraftCustomization *>(data))
            {
                s += ":name=" + narrow(c->getName()) + ":appearance=" + std::to_string(c->getAppearance()) + ":count=" + std::to_string(c->getItemCount()) + ":n=" +
                     std::to_string(c->getCustomizations().size());
            }
            g_log.push_back(s);
            delete data;
        }
    };

    // the emitted CuiCraftManager::Messages
    struct EmitLog
    {
        EmitLog()
        {
            cb.connect(*this, &EmitLog::onStage, static_cast<CCM::Messages::StageChange *>(nullptr));
            cb.connect(*this, &EmitLog::onAssembling, static_cast<CCM::Messages::Assembling *>(nullptr));
            cb.connect(*this, &EmitLog::onDone, static_cast<CCM::Messages::DoneAssembling *>(nullptr));
            cb.connect(*this, &EmitLog::onComplete, static_cast<CCM::Messages::Complete *>(nullptr));
            cb.connect(*this, &EmitLog::onCustomize, static_cast<CCM::Messages::Customize *>(nullptr));
            cb.connect(*this, &EmitLog::onExperiment, static_cast<CCM::Messages::Experiment *>(nullptr));
            cb.connect(*this, &EmitLog::onEnded, static_cast<CCM::Messages::SessionEnded *>(nullptr));
            cb.connect(*this, &EmitLog::onTransfer, static_cast<CCM::Messages::SlotTransferStatusChanged *>(nullptr));
            cb.connect(*this, &EmitLog::onSlots, static_cast<CCM::Messages::DraftSlotsReceived *>(nullptr));
            cb.connect(*this, &EmitLog::onSchematics, static_cast<CCM::Messages::DraftSchematicsReceived *>(nullptr));
        }
        void onStage(const int &v) { g_log.push_back("emit:StageChange:" + std::to_string(v)); }
        void onAssembling(const int &v) { g_log.push_back("emit:Assembling:" + std::to_string(v)); }
        void onDone(const int &v) { g_log.push_back("emit:DoneAssembling:" + std::to_string(v)); }
        void onComplete(const bool &v) { g_log.push_back(std::string("emit:Complete:") + (v ? "1" : "0")); }
        void onCustomize(const int &v) { g_log.push_back("emit:Customize:" + std::to_string(v)); }
        void onExperiment(const int &v) { g_log.push_back("emit:Experiment:" + std::to_string(v)); }
        void onEnded(const bool &v) { g_log.push_back(std::string("emit:SessionEnded:") + (v ? "1" : "0")); }
        void onTransfer(const bool &v) { g_log.push_back(std::string("emit:SlotTransfer:") + (v ? "1" : "0")); }
        void onSlots(const std::vector<DraftSlot> &v) { g_log.push_back("emit:DraftSlots:" + std::to_string(v.size())); }
        void onSchematics(const std::vector<CraftDraftEntry> &v) { g_log.push_back("emit:DraftSchematics:" + std::to_string(v.size())); }
        MessageDispatch::Callback cb;
    };

    void installTables()
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        std::vector<StfEntry> ui;
        unsigned int id = 1;
        const char *const craftNames[] = {
#define W9_NAME(n) #n,
#include "CraftStringNames.inc"
#undef W9_NAME
        };
        for (size_t i = 0; i < sizeof(craftNames) / sizeof(craftNames[0]); ++i)
        {
            StfEntry e;
            e.id = id++;
            e.name = craftNames[i];
            e.text = std::string("T:") + craftNames[i];
            ui.push_back(e);
        }
        f->add("string/en/ui_craft.stf", makeStf(ui));
        std::vector<StfEntry> results;
        id = 1;
        const char *const resultNames[] = { "internal_failure", "critical_success", "great_success", "good_success", "moderate_success", "success", "failure", "moderate_failure", "big_failure", "critical_failure" };
        for (size_t i = 0; i < sizeof(resultNames) / sizeof(resultNames[0]); ++i)
        {
            const char *const suffixes[] = { "_ass", "_exp" };
            for (int s = 0; s < 2; ++s)
            {
                StfEntry e;
                e.id = id++;
                e.name = std::string(resultNames[i]) + suffixes[s];
                e.text = "T:" + e.name;
                results.push_back(e);
            }
        }
        f->add("string/en/craft_results.stf", makeStf(results));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------------- the world
    Object *g_player = nullptr;
    Controller *g_controller = nullptr;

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

    struct Fixture
    {
        Fixture()
        {
            clearLogs();
            NetworkIdManager::clearForTesting();
            CCM::resetStateForTest();
            managers.offline = false;
            craft.nextBox = 1;
            CuiManagersHost::setHost(&managers);
            CuiCraftManagerHost::setHost(&craft);
        }
        ~Fixture()
        {
            CuiCraftManagerHost::setHost(nullptr);
            CuiManagersHost::setHost(nullptr);
            CCM::resetStateForTest();
        }
        ScriptManagersHost managers;
        ScriptCraftHost craft;
        EmitLog emits;
    };

    // a session in the assembly stage: the tool is known, the draft slots are received (two slots), the manufacture schematic holds the given fills
    ManufactureSchematicObject *beginSession(Fixture &f, const std::vector<SlotFill> &fills, int64_t manfId, int64_t protoId, bool ready)
    {
        (void)ready;
        TangibleObject *tool = makeTool(5000);
        (void)tool;
        ManufactureSchematicObject *manf = makeSchematic(fills, manfId);
        if (protoId)
            makeClientObject(protoId);
        CraftDraftSchematicsMessage s;
        s.tool = NetworkId(5000);
        s.schematics.push_back(CraftDraftEntry(1, 2, 4));
        s.schematics.push_back(CraftDraftEntry(5, 6, 8));
        f.craft.stage = 1;
        CCM::receiveDraftSchematics(s);
        f.craft.stage = 2;
        CraftDraftSlotsMessage m;
        m.tool = NetworkId(5000);
        m.manufactureSchematic = NetworkId(manfId);
        m.prototype = NetworkId(protoId);
        m.slots.push_back(makeSlot("slot_a", false));
        m.slots.push_back(makeSlot("slot_b", true));
        CCM::receiveDraftSlots(m);
        return manf;
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------------- the tests
    void testTables()
    {
        std::printf("-- the error map, the command crcs, the sequence counter\n");
        CCM::install();
        CHECK_EQ(CCM::getErrorCodeCount(), static_cast<size_t>(27));
        struct Row { int code; const StringId &(*id)(); };
        const Row rows[] = {
            { 0x01, &CuiStringIdsCraft::err_no_owner }, { 0x02, &CuiStringIdsCraft::err_not_assembly_stage }, { 0x03, &CuiStringIdsCraft::err_not_customize_stage },
            { 0x04, &CuiStringIdsCraft::err_no_draft_schematic }, { 0x05, &CuiStringIdsCraft::err_no_crafting_tool }, { 0x06, &CuiStringIdsCraft::err_no_manf_schematic },
            { 0x07, &CuiStringIdsCraft::err_invalid_slot }, { 0x08, &CuiStringIdsCraft::err_invalid_slot_option }, { 0x09, &CuiStringIdsCraft::err_invalid_ingredient_size },
            { 0x0a, &CuiStringIdsCraft::err_slot_full }, { 0x0b, &CuiStringIdsCraft::err_invalid_ingredient }, { 0x0c, &CuiStringIdsCraft::err_ingredient_not_in_inventory },
            { 0x0d, &CuiStringIdsCraft::err_cant_remove_resource }, { 0x0e, &CuiStringIdsCraft::err_wrong_resource }, { 0x0f, &CuiStringIdsCraft::err_damaged_component },
            { 0x10, &CuiStringIdsCraft::err_cant_transfer_component }, { 0x11, &CuiStringIdsCraft::err_wrong_component }, { 0x12, &CuiStringIdsCraft::err_no_inventory },
            { 0x13, &CuiStringIdsCraft::err_bad_target_hopper }, { 0x14, &CuiStringIdsCraft::err_bad_target_container }, { 0x15, &CuiStringIdsCraft::err_empty_slot },
            { 0x16, &CuiStringIdsCraft::err_cant_create_resource_crate }, { 0x17, &CuiStringIdsCraft::err_empty_slot_assembly }, { 0x18, &CuiStringIdsCraft::err_partial_slot_assembly },
            { 0x19, &CuiStringIdsCraft::err_no_prototype }, { 0x1a, &CuiStringIdsCraft::err_invalid_crafted_name }, { 0x1b, &CuiStringIdsCraft::err_read_only_draft_schematic } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
            CHECK(CCM::findErrorStringId(rows[i].code) == &rows[i].id());
        CHECK(CCM::findErrorStringId(0) == nullptr);
        CHECK(CCM::findErrorStringId(0x1c) == nullptr);
        CHECK(CCM::findErrorStringId(-1) == nullptr);

        const char *const names[] = { "requestCraftingSession", "cancelCraftingSession", "restartCraftingSession", "selectDraftSchematic", "nextCraftingStage", "createPrototype", "createManfSchematic" };
        for (int i = 0; i < 7; ++i)
            CHECK_EQ(CCM::getCommandCrc(i), Crc::normalizeAndCalculate(names[i]));

        uint8_t v = 0;
        CCM::incrementSequence(v);
        CHECK_EQ(static_cast<int>(v), 1);
        v = 254;
        CCM::incrementSequence(v);
        CHECK_EQ(static_cast<int>(v), 255);
        CCM::incrementSequence(v);
        CHECK_EQ(static_cast<int>(v), 1);        // skips zero
    }

    void testStartStop()
    {
        std::printf("-- startCrafting / stopCrafting / restartCraftingBROKEN\n");
        {
            Fixture f;
            CCM::startCrafting(NetworkId(424242));                      // no such object
            CHECK(warned("CuiCraftManager::startCrafting no crafting tool"));
            CHECK(g_log.empty());
        }
        {
            Fixture f;
            makeTool(5001);
            f.craft.controller = false;
            CCM::startCrafting(NetworkId(5001));                        // no controller: nothing at all
            CHECK(g_log.empty() || (g_log.size() == 0));
            CHECK(!CCM::Ids::craftingToolPending.isValid());
        }
        {
            Fixture f;
            makeTool(5002);
            CCM::startCrafting(NetworkId(5002));
            CHECK(CCM::Ids::craftingToolPending.getNetworkId() == NetworkId(5002));
            CHECK(!CCM::Ids::craftingTool.isValid());
            CHECK(g_log.size() >= 5);
            CHECK(has("toolStart:5002"));
            CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("requestCraftingSession")) + ":5002:"));
            CHECK(has("box:1:" + T("wait_start_crafting")));
            CHECK(has("runner:1"));
            CHECK(has("connect:1"));
            // the order: the session switch, the command, then the wait box
            size_t a = 0, b = 0, c = 0;
            for (size_t i = 0; i < g_log.size(); ++i)
            {
                if (g_log[i] == "toolStart:5002") a = i;
                if (g_log[i].compare(0, 4, "cmd:") == 0) b = i;
                if (g_log[i] == "box:1:" + T("wait_start_crafting")) c = i;
            }
            CHECK(a < b && b < c);

            // single player: the simulator starts the session instead of the command
            Fixture g;
            makeTool(5003);
            g.craft.single = true;
            CCM::startCrafting(NetworkId(5003));
            CHECK(has("sim:start"));
            CHECK(!has("toolStart:5003"));
        }
        {
            // stopCrafting: nothing to stop; unconfirmed asks; confirmed cancels the session
            Fixture f;
            CCM::stopCrafting(true, true);
            CHECK(g_log.empty());
            CCM::Ids::craftingTool = NetworkId(5004);
            CCM::stopCrafting(false, true);
            CHECK(has("yesno:1:" + T("confirm_cancel")));
            CHECK(has("connect:1"));
            g_log.clear();
            CCM::onMessageBoxCompleted(reinterpret_cast<void *>(static_cast<uintptr_t>(1)), true);      // the answer "yes": stopCrafting(true, true)
            CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("cancelCraftingSession")) + ":0:"));
            CHECK(has("emit:SessionEnded:1"));
            CHECK(!CCM::Ids::craftingTool.isValid());
            // the answer "no" invalidates nothing (confirmCancel has no sequence)
            CCM::Ids::craftingTool = NetworkId(5004);
            g_log.clear();
            CCM::stopCrafting(false, false);
            CCM::onMessageBoxCompleted(reinterpret_cast<void *>(static_cast<uintptr_t>(2)), false);
            CHECK(CCM::Ids::craftingTool.isValid());
            // without a controller the session is cleared but neither the command nor the ended message goes out
            g_log.clear();
            f.craft.controller = false;
            CCM::stopCrafting(true, true);
            CHECK(!CCM::Ids::craftingTool.isValid());
            CHECK(g_log.empty());
        }
        {
            Fixture f;
            CCM::restartCraftingBROKEN(true);
            CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("restartCraftingSession")) + ":0:1"));   // cancelRequest first invalidates the sequence: 0 -> 1
            CHECK(has("box:1:" + T("wait_restart_crafting")));
            g_log.clear();
            f.craft.confirm = true;
            CCM::restartCraftingBROKEN(false);             // confirmation preference on and not confirmed: nothing
            CHECK(g_log.empty());
            f.craft.single = true;
            f.craft.confirm = false;
            CCM::restartCraftingBROKEN(true);              // single player: nothing
            CHECK(g_log.empty());
        }
    }

    void testDraftSchematics()
    {
        std::printf("-- receiveDraftSchematics\n");
        {
            // the first answer of a session that was started elsewhere: the tool exists and is told to start crafting
            Fixture f;
            makeTool(5100);
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(5100);
            s.schematics.push_back(CraftDraftEntry(10, 20, 4));
            s.schematics.push_back(CraftDraftEntry(11, 21, 8));
            s.schematics.push_back(CraftDraftEntry(12, 22, 2));
            CCM::receiveDraftSchematics(s);
            CHECK(has("toolStart:5100"));
            CHECK(has("page:WS_CraftDraft"));
            CHECK(has("emit:DraftSchematics:3"));
            CHECK(CCM::Ids::craftingTool.getNetworkId() == NetworkId(5100));
            CHECK(!CCM::Ids::craftingToolPending.isValid());
            CHECK(!CCM::Ids::manufactureSchematic.isValid());
            CHECK(!CCM::Ids::schematicPrototype.isValid());
            CHECK_EQ(static_cast<int>(CCM::getFinalState()), 0);
            CHECK_EQ(CCM::getSchematics().size(), static_cast<size_t>(3));
            CHECK_EQ(CCM::getSchematics()[1].serverCrc, 11u);
            CHECK_EQ(CCM::getSchematics()[1].sharedCrc, 21u);
            CHECK_EQ(CCM::getSchematics()[2].categories, 2u);
            CCM::setFinalState(CCM::FS_proto);
            CHECK_EQ(static_cast<int>(CCM::getFinalState()), 1);
        }
        {
            // a stale answer while another tool is pending
            Fixture f;
            makeTool(5101);
            CCM::startCrafting(NetworkId(5101));
            g_log.clear();
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(6666);
            s.schematics.push_back(CraftDraftEntry(1, 1, 1));
            CCM::receiveDraftSchematics(s);
            CHECK(warned("receiveDraftSchematics got tool 6666 but expected tool 5101"));
            CHECK(warned("discarding stale MessageQueueDraftSchematics response"));
            CHECK(g_log.empty());
            CHECK(CCM::getSchematics().empty());
            // the right answer closes the wait box of the start request (and invalidates its sequence) and activates the draft window
            const uint8_t before = CCM::getSequence(1);
            s.tool = NetworkId(5101);
            CCM::receiveDraftSchematics(s);
            CHECK(has("close:1"));
            CHECK_EQ(static_cast<int>(CCM::getSequence(1)), static_cast<int>(before) + 1);
            CHECK(has("page:WS_CraftDraft"));
            CHECK(CCM::Ids::craftingTool.getNetworkId() == NetworkId(5101));
        }
        {
            // an empty list: the session is stopped (nothing to stop here) and the player is told
            Fixture f;
            makeTool(5102);
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(5102);
            CCM::receiveDraftSchematics(s);
            CHECK(has("info:" + T("err_no_draft_schematics")));
            CHECK(!has("page:WS_CraftDraft"));
            CHECK(!CCM::Ids::craftingTool.isValid());
        }
        std::printf("-- requestDraftSlots\n");
        {
            Fixture f;
            makeTool(5103);
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(5103);
            s.schematics.push_back(CraftDraftEntry(10, 20, 4));
            s.schematics.push_back(CraftDraftEntry(11, 21, 8));
            CCM::receiveDraftSchematics(s);
            g_log.clear();
            CCM::requestDraftSlots(-1);
            CCM::requestDraftSlots(2);
            CHECK(g_log.empty());
            CCM::requestDraftSlots(1);
            CHECK_EQ(CCM::getCurrentDraftSchematicCrc().first, 11u);
            CHECK_EQ(CCM::getCurrentDraftSchematicCrc().second, 21u);
            CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("selectDraftSchematic")) + ":0:1"));
            CHECK(has("box:1:" + T("wait_draft_slots")));
            CHECK(has("runner:1"));
            CHECK(has("connect:1"));
            g_log.clear();
            f.craft.controller = false;
            CCM::requestDraftSlots(0);
            CHECK(g_log.empty());
            f.craft.controller = true;
            f.craft.single = true;
            CCM::requestDraftSlots(0);
            CHECK(has("sim:slots"));
            CHECK_EQ(CCM::getCurrentDraftSchematicCrc().first, 10u);
        }
    }

    void testDraftSlots()
    {
        std::printf("-- receiveDraftSlots / onManufactureSchematicReady\n");
        {
            Fixture f;
            makeTool(5200);
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(5200);
            s.schematics.push_back(CraftDraftEntry(10, 20, 4));
            CCM::receiveDraftSchematics(s);
            CCM::requestDraftSlots(0);
            g_log.clear();

            CraftDraftSlotsMessage m;
            m.tool = NetworkId(6000);                           // another tool: stale
            m.slots.push_back(makeSlot("slot_a", false));
            CCM::receiveDraftSlots(m);
            CHECK(warned("discarding stale requestDraftSlots response"));
            CHECK(g_log.empty());
            CHECK(CCM::getSlots().empty());

            // the answer: the manufacture schematic does not exist yet -> the wait box
            m.tool = NetworkId(5200);
            m.manufactureSchematic = NetworkId(9100);
            m.prototype = NetworkId(9101);
            m.canManufacture = false;
            m.slots.push_back(makeSlot("slot_b", true));
            CCM::receiveDraftSlots(m);
            CHECK(has("close:1"));                              // the draft slots wait box of requestDraftSlots
            CHECK_EQ(CCM::getSlots().size(), static_cast<size_t>(2));
            CHECK(CCM::Ids::manufactureSchematic.getNetworkId() == NetworkId(9100));
            CHECK(CCM::Ids::schematicPrototype.getNetworkId() == NetworkId(9101));
            CHECK(!CCM::canManufacture());
            CHECK_EQ(CCM::getSlotTransferStatus(0), 0);
            CHECK_EQ(CCM::getSlotTransferStatus(1), 0);
            CHECK_EQ(CCM::getSlotTransferStatus(2), 0);
            CHECK_EQ(CCM::getSlotTransferStatus(-1), 0);
            CHECK(has("box:2:" + T("wait_manf_schem")));
            CHECK(has("runner:2"));
            CHECK(has("connect:2"));
            CHECK(!has("emit:DraftSlots:2"));

            // the schematic arrives: the callback closes the box and the slots go out
            g_log.clear();
            ManufactureSchematicObject *manf = makeSchematic(std::vector<SlotFill>(), 9100);
            CCM::onManufactureSchematicReady(*manf);
            CHECK(has("close:2"));
            CHECK(has("emit:DraftSlots:2"));
            g_log.clear();
            ManufactureSchematicObject *other = makeSchematic(std::vector<SlotFill>(), 9200);
            CCM::onManufactureSchematicReady(*other);           // not the schematic of the session: nothing
            CHECK(g_log.empty());
        }
        {
            // the schematic exists and is ready (it has slots): the slots go out immediately
            Fixture f;
            makeTool(5201);
            CraftDraftSchematicsMessage s;
            s.tool = NetworkId(5201);
            s.schematics.push_back(CraftDraftEntry(10, 20, 4));
            CCM::receiveDraftSchematics(s);
            SlotFill fill = { "slot_a", 2, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 0 };
            makeSchematic(std::vector<SlotFill>(1, fill), 9300);
            g_log.clear();
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5201);
            m.manufactureSchematic = NetworkId(9300);
            m.slots.push_back(makeSlot("slot_a", false));
            CCM::receiveDraftSlots(m);
            CHECK(has("emit:DraftSlots:1"));
            CHECK(!has("box:1:" + T("wait_manf_schem")));
            CHECK(CCM::canManufacture());
            CHECK(CCM::getManufactureSchematic() != nullptr);
            CHECK(CCM::getSchematicPrototype() == nullptr);
        }
    }

    void testTransfers()
    {
        std::printf("-- transferToSlot / removeFromSlot / receiveGenericResponse (0x107, 0x108)\n");
        Fixture f;
        SlotFill a = { "slot_a", 2, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 0 };
        SlotFill b = { "slot_b", 3, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 1 };
        std::vector<SlotFill> fills;
        fills.push_back(a);
        fills.push_back(b);
        beginSession(f, fills, 9400, 0, true);
        g_log.clear();

        // the player's controller receives the CM_fillSchematicSlotMessage of ManufactureSchematicObject::transferToSlot
        ClientObjectExternals::resetHooks();
        g_player = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        g_controller = new Controller(g_player);
        g_player->setController(g_controller);
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return g_player; };

        const uint8_t seq0 = CCM::getSequence(4);
        CCM::transferToSlot(NetworkId(777), 1, 3);
        CHECK_EQ(static_cast<int>(CCM::getSequence(4)), static_cast<int>(seq0) + 1);
        CHECK_EQ(CCM::getSlotTransferStatus(1), 1);
        CHECK(has("emit:SlotTransfer:1"));
        CHECK_EQ(CCM::getPendingTransferCountForTest(true), static_cast<size_t>(1));
        g_controller->getMessageQueue()->beginFrame();
        CHECK_EQ(g_controller->getNumberOfMessages(), 1);
        int message = 0; float value = -1; uint32_t flags = 0; MessageQueue::Data *data = nullptr;
        g_controller->getMessage(0, &message, &value, &data, &flags);
        CHECK_EQ(message, 0x107);
        const MessageQueueCraftFillSlot *fill = dynamic_cast<const MessageQueueCraftFillSlot *>(data);
        CHECK(fill != nullptr);
        if (fill)
        {
            CHECK(fill->getIngredient() == NetworkId(777));
            CHECK_EQ(fill->getSlot(), 1);
            CHECK_EQ(fill->getOption(), 3);
            CHECK_EQ(static_cast<int>(fill->getSequence()), static_cast<int>(CCM::getSequence(4)));
        }

        // a second transfer on the busy slot is refused
        g_log.clear();
        CCM::transferToSlot(NetworkId(778), 1, 0);
        CHECK(warned("CuiCraftManager::transferToSlot cannot be called on slot [1] with transferstatus [1]"));
        CHECK(g_log.empty());
        CHECK_EQ(CCM::getPendingTransferCountForTest(true), static_cast<size_t>(1));

        // the answers: a stale sequence, then an error, then the unknown error code path, then the success
        const uint8_t seq = CCM::getSequence(4);
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x107, 0, static_cast<uint8_t>(seq + 5)));
        CHECK(warned("discarding stale transfer response"));
        CHECK_EQ(CCM::getSlotTransferStatus(1), 1);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x107, 0x0c, seq));
        CHECK(has("info:" + T("err_ingredient_not_in_inventory")));
        CHECK(has("emit:SlotTransfer:1"));
        CHECK_EQ(CCM::getSlotTransferStatus(1), 0);
        CHECK_EQ(CCM::getPendingTransferCountForTest(true), static_cast<size_t>(0));
        g_log.clear();
        CCM::transferToSlot(NetworkId(779), 0, 0);
        const uint8_t seq2 = CCM::getSequence(4);
        CHECK_EQ(CCM::getSlotTransferStatus(0), 1);
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x107, 99, seq2));
        CHECK(has("info:" + T("err_transfer")));
        g_log.clear();
        CCM::transferToSlot(NetworkId(780), 0, 0);
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x107, 0, CCM::getSequence(4)));
        CHECK(!g_log.empty() && !has("info:" + T("err_transfer")));
        CHECK_EQ(CCM::getSlotTransferStatus(0), 0);

        // removeFromSlot
        g_log.clear();
        CCM::removeFromSlot(0, NetworkId(555));
        const uint8_t seq3 = CCM::getSequence(4);
        CHECK(has("msg:264:slot=0:container=555:seq=" + std::to_string(seq3)));      // 0x108
        CHECK_EQ(CCM::getSlotTransferStatus(0), -1);
        CHECK_EQ(CCM::getPendingTransferCountForTest(false), static_cast<size_t>(1));
        g_log.clear();
        CCM::removeFromSlot(0, NetworkId(556));
        CHECK(warned("cannot be called on slot [0] with transferstatus [-1]"));
        CHECK(g_log.empty());
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x108, 0, static_cast<uint8_t>(seq3 + 9)));
        CHECK(warned("discarding stale remove response"));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x108, 0x13, seq3));
        CHECK(has("info:" + T("err_bad_target_hopper")));
        CHECK(has("emit:SlotTransfer:1"));
        CHECK_EQ(CCM::getSlotTransferStatus(0), 0);
        // a fill answer while the slot is in the emptying state (status -1) is refused with the warning
        CCM::removeFromSlot(1, NetworkId(1));
        g_log.clear();
        CCM::transferToSlot(NetworkId(1), 1, 0);
        CHECK(warned("cannot be called on slot [1] with transferstatus [-1]"));
        // no controller: removeFromSlot does nothing
        f.craft.controller = false;
        g_log.clear();
        CCM::removeFromSlot(0, NetworkId(3));
        CHECK(g_log.empty());
        ClientObjectExternals::resetHooks();
    }

    void testReadyToAssemble()
    {
        std::printf("-- isReadyToAssemble / assemble\n");
        Fixture f;
        // slot_a: a resource of 5 units (option 0, type resourceType = 3); slot_b optional
        std::vector<std::pair<uint64_t, int> > ing;
        ing.push_back(std::make_pair(static_cast<uint64_t>(11), 2));
        ing.push_back(std::make_pair(static_cast<uint64_t>(12), 3));
        SlotFill a = { "slot_a", 3, ing, 1.0f, 0, 0 };
        std::vector<SlotFill> fills(1, a);
        beginSession(f, fills, 9500, 0, true);
        f.craft.stage = 2;
        DraftSlotOption o = makeOption("option_x", Crafting::IT_resourceType, "iron", 5);
        {
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9500);
            DraftSlot s = makeSlot("slot_a", false);
            s.options.push_back(o);
            m.slots.push_back(s);
            m.slots.push_back(makeSlot("slot_b", true));
            CCM::receiveDraftSlots(m);
        }
        CHECK(CCM::isReadyToAssemble());                       // 2 + 3 == 5
        f.craft.stage = 3;
        CHECK(!CCM::isReadyToAssemble());                      // only in the assembly stage
        f.craft.stage = 2;
        {
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9500);
            DraftSlot s = makeSlot("slot_a", false);
            DraftSlotOption o6 = o;
            o6.amountNeeded = 6;
            s.options.push_back(o6);
            m.slots.push_back(s);
            CCM::receiveDraftSlots(m);
        }
        CHECK(!CCM::isReadyToAssemble());                      // 6 needed, 5 loaded
        {
            // a template option counts the ingredients, not their quantity
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9500);
            DraftSlot s = makeSlot("slot_a", false);
            DraftSlotOption t = makeOption("option_x", Crafting::IT_template, "object/foo", 2);
            s.options.push_back(t);
            m.slots.push_back(s);
            CCM::receiveDraftSlots(m);
            CHECK(CCM::isReadyToAssemble());                   // 2 ingredients
            m.slots[0].options[0].amountNeeded = 3;
            CCM::receiveDraftSlots(m);
            CHECK(!CCM::isReadyToAssemble());
            // an item option accepts any loaded slot
            m.slots[0].options[0].type = Crafting::IT_item;
            m.slots[0].options[0].amountNeeded = 77;
            CCM::receiveDraftSlots(m);
            CHECK(CCM::isReadyToAssemble());
            // a required slot the schematic has no ingredient record for
            m.slots.push_back(makeSlot("slot_c", false));
            CCM::receiveDraftSlots(m);
            CHECK(!CCM::isReadyToAssemble());
        }

        // assemble
        {
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9500);
            DraftSlot s = makeSlot("slot_a", false);
            s.options.push_back(o);
            m.slots.push_back(s);
            CCM::receiveDraftSlots(m);
        }
        g_log.clear();
        f.craft.confirm = true;
        CCM::assemble(false);                                  // the confirmation preference is on: the yes / no box
        CHECK(has("yesno:" + std::to_string(f.craft.nextBox - 1) + ":" + T("confirm_assemble")));
        const int confirmBox = f.craft.nextBox - 1;
        CHECK(!has("emit:Assembling:0"));
        g_log.clear();
        const uint8_t seqBefore = CCM::getSequence(0);
        CCM::onMessageBoxCompleted(reinterpret_cast<void *>(static_cast<uintptr_t>(confirmBox)), true);   // yes -> assemble(true)
        // every request first cancels the previous one of its kind, which invalidates (increments) the sequence: the command carries the NEW value
        CHECK_EQ(static_cast<int>(CCM::getSequence(0)), static_cast<int>(seqBefore) + 1);
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("nextCraftingStage")) + ":0:" + std::to_string(seqBefore + 1)));
        CHECK(has("box:" + std::to_string(confirmBox + 1) + ":" + T("wait_assemble")));
        CHECK(has("emit:Assembling:0"));
        CHECK_EQ(CCM::getLastStageForTest(), 2);
        // a second assemble closes the first wait box and invalidates its sequence
        g_log.clear();
        CCM::assemble(true);
        CHECK(has("close:" + std::to_string(confirmBox + 1)));
        CHECK_EQ(static_cast<int>(CCM::getSequence(0)), static_cast<int>(seqBefore) + 2);
        // not ready: the player is told and nothing is sent
        f.craft.stage = 3;
        g_log.clear();
        CCM::assemble(true);
        CHECK(has("info:" + T("err_assembly_slots")));
        CHECK(g_log.size() == 1);
        // a negative answer to a request box invalidates the sequence of the box (cancel / close semantic)
        f.craft.stage = 2;
        f.craft.confirm = false;
        g_log.clear();
        CCM::assemble(true);
        const int waitBox = f.craft.nextBox - 1;
        const uint8_t s0 = CCM::getSequence(0);
        CCM::onMessageBoxCompleted(reinterpret_cast<void *>(static_cast<uintptr_t>(waitBox)), false);
        CHECK_EQ(static_cast<int>(CCM::getSequence(0)), static_cast<int>(s0) + 1);
        CCM::onMessageBoxClosed(reinterpret_cast<void *>(static_cast<uintptr_t>(waitBox)));
        g_log.clear();
        CCM::assemble(true);                                   // the variable was cleared by the Closed message: no close of the old box
        CHECK(!has("close:" + std::to_string(waitBox)));
    }

    void testStageResults()
    {
        std::printf("-- receiveNextCraftingStageResult / reportAssemblyResult\n");
        Fixture f;
        std::vector<std::pair<uint64_t, int> > ing(1, std::make_pair(static_cast<uint64_t>(11), 1));
        SlotFill a = { "slot_a", 2, ing, 1.0f, 0, 0 };
        beginSession(f, std::vector<SlotFill>(1, a), 9600, 9601, true);
        {
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9600);
            m.prototype = NetworkId(9601);
            DraftSlot s = makeSlot("slot_a", false);
            s.options.push_back(makeOption("option_x", Crafting::IT_template, "x", 1));
            m.slots.push_back(s);
            CCM::receiveDraftSlots(m);
        }
        f.craft.stage = 2;
        f.craft.level = 2;
        CCM::assemble(true);
        g_log.clear();
        const uint8_t seq = CCM::getSequence(0);

        // a stale sequence
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, static_cast<uint8_t>(seq + 3)));
        CHECK(warned("discarding stale assemble response"));
        CHECK(g_log.empty());

        // success: the stage moved to the experimentation stage (3) -> the stage change is announced and the result text is kept
        f.craft.stage = 3;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, seq));
        CHECK(has("emit:StageChange:3"));
        CHECK(narrow(CCM::getLocalizedAssemblyResult()) == T("success_ass"));
        CHECK(!has("info:" + T("success_ass")));

        // a wrong stage only warns
        CCM::assemble(true);
        g_log.clear();
        g_warnings.clear();
        f.craft.stage = 4;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, CCM::getSequence(0)));
        CHECK(warned("expected stage experiment 3, got 4"));
        CHECK(has("emit:StageChange:4"));
        // level below 2: the customization stage (4) is expected
        f.craft.level = 1;
        CCM::assemble(true);
        g_warnings.clear();
        f.craft.stage = 3;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, CCM::getSequence(0)));
        CHECK(warned("expected stage customize 4, got 3"));

        // the critical failure (8): the report shows the text and ends the assembly, the handler ends it again
        CCM::assemble(true);
        g_log.clear();
        f.craft.stage = 2;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 8, CCM::getSequence(0)));
        CHECK(has("info:" + T("critical_failure_ass")));
        CHECK_EQ(countOf("emit:DoneAssembling:0"), 2);
        CHECK(!has("emit:StageChange:2"));

        // an error code (negative): the mapped text, or the generic assembly error
        CCM::assemble(true);
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, -7, CCM::getSequence(0)));
        CHECK(has("info:" + T("err_invalid_slot")));
        CCM::assemble(true);
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, -99, CCM::getSequence(0)));
        CHECK(has("info:" + T("err_assembly")));
        // a success without a prototype object is an error too
        CCM::Ids::schematicPrototype = NetworkId::cms_invalid;
        CCM::assemble(true);
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, CCM::getSequence(0)));
        CHECK(has("info:" + T("err_assembly")));
        CHECK(!has("emit:StageChange:2"));
    }

    void testCustomizeAndFinish()
    {
        std::printf("-- customize / transitionToFinished / complete / the customization and completion answers\n");
        Fixture f;
        beginSession(f, std::vector<SlotFill>(), 9700, 9701, true);
        {
            CraftDraftSlotsMessage m;
            m.tool = NetworkId(5000);
            m.manufactureSchematic = NetworkId(9700);
            m.prototype = NetworkId(9701);
            m.slots.push_back(makeSlot("slot_a", true));
            CCM::receiveDraftSlots(m);
        }
        // customize from the customization stage only announces; from any other stage than experimentation it warns
        f.craft.stage = 4;
        g_log.clear();
        CCM::customize();
        CHECK(has("emit:Customize:0"));
        f.craft.stage = 2;
        g_log.clear();
        CCM::customize();
        CHECK(warned("bad stage"));
        CHECK(g_log.empty());
        // experimentation stage: the next stage request
        f.craft.stage = 3;
        CCM::customize();
        const uint8_t cseq = CCM::getSequence(2);
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("nextCraftingStage")) + ":0:" + std::to_string(cseq)));
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_customize")));
        CHECK_EQ(CCM::getLastStageForTest(), 3);
        // the answers (lastStage 3): stale, wrong stage, failure, success
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, static_cast<uint8_t>(cseq + 2)));
        CHECK(warned("discarding stale customize response"));
        g_warnings.clear();
        f.craft.stage = 3;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, cseq));
        CHECK(warned("expected stage customize 4, got 3"));
        f.craft.stage = 3;
        CCM::customize();
        f.craft.stage = 4;
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 5, CCM::getSequence(2)));
        CHECK(has("info:" + T("err_customize")));
        f.craft.stage = 3;
        CCM::customize();
        f.craft.stage = 4;
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, CCM::getSequence(2)));
        CHECK(has("emit:Customize:4"));

        // complete: no final state is a "bad type"
        g_log.clear();
        CCM::complete(true, false);
        CHECK(warned("bad type"));
        CCM::setFinalState(CCM::FS_proto);
        // stage 4, customization not sent yet: the customization data goes to the server
        g_log.clear();
        CCM::complete(true, true);
        CHECK(has("msg:346:name=:appearance=-1:count=0:n=0"));          // 0x15A, MessageQueueCraftCustomization; the schematic has no customization and no count
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_send_customization_data")));
        CHECK(!has("runner:" + std::to_string(f.craft.nextBox - 1)));   // this box has no runner
        CHECK(CCM::getPracticeForTest());
        // the answer: an error text, then the success completes (-> transition to the finish stage)
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x15a, 0x19, 0));
        CHECK(has("info:" + T("err_no_prototype")));
        CHECK(!CCM::getCustomizationSentForTest());
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x15a, 77, 0));
        CHECK(has("info:" + T("err_customize")));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x15a, 0, 0));
        const uint8_t fseq = CCM::getSequence(6);
        CHECK(CCM::getCustomizationSentForTest());
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("nextCraftingStage")) + ":0:" + std::to_string(fseq)));
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_finish")));
        CHECK_EQ(CCM::getLastStageForTest(), 4);
        // the finish answers (lastStage 4)
        g_log.clear();
        f.craft.stage = 5;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, static_cast<uint8_t>(fseq + 4)));
        CHECK(warned("discarding stale finish response"));
        g_log.clear();
        f.craft.stage = 4;
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, fseq));
        CHECK(warned("expected stage finish 5, got 4"));
        f.craft.stage = 4;
        CCM::complete(true, false);                                       // customization already sent: finish request again
        f.craft.stage = 5;
        g_log.clear();
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 3, CCM::getSequence(6)));
        CHECK(has("info:" + T("err_finish")));
        // success of the finish stage completes the item: a prototype, "<sequence> 1" (practice flag was cleared by the last complete(true, false))
        f.craft.stage = 4;
        CCM::complete(true, false);
        f.craft.stage = 5;
        g_log.clear();
        const uint8_t cs = CCM::getSequence(5);
        CCM::receiveNextCraftingStageResult(CraftGenericIntResponse(0x1be, 4, CCM::getSequence(6)));
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("createPrototype")) + ":0:" + std::to_string(cs) + " 1"));
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_complete_prototype")));
        CHECK(has("runner:" + std::to_string(f.craft.nextBox - 1)));
        // a practice prototype ends with "0"; a manufacture schematic sends the sequence only
        g_log.clear();
        CCM::complete(true, true);
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("createPrototype")) + ":0:" + std::to_string(CCM::getSequence(5)) + " 0"));
        CCM::setFinalState(CCM::FS_schem);
        g_log.clear();
        CCM::complete(true, false);
        CHECK(has("cmd:" + std::to_string(Crc::normalizeAndCalculate("createManfSchematic")) + ":0:" + std::to_string(CCM::getSequence(5))));
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_complete_manf_schem")));

        // other stages go through the transition (and only the customization stage may finish)
        f.craft.stage = 2;
        g_log.clear();
        CCM::complete(true, false);
        CHECK(warned("Can't finish from here."));
        // the confirmation box
        f.craft.stage = 5;
        f.craft.confirm = true;
        g_log.clear();
        CCM::complete(false, false);
        CHECK(has("yesno:" + std::to_string(f.craft.nextBox - 1) + ":" + T("confirm_complete")));
        CHECK(!has("cmd:" + std::to_string(Crc::normalizeAndCalculate("createManfSchematic")) + ":0:" + std::to_string(CCM::getSequence(5))));
        g_log.clear();
        CCM::onMessageBoxCompleted(reinterpret_cast<void *>(static_cast<uintptr_t>(f.craft.nextBox - 1)), true);
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_complete_manf_schem")));

        // the completion answers
        f.craft.confirm = false;
        CCM::complete(true, false);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10b, 1, static_cast<uint8_t>(CCM::getSequence(5) + 1)));
        CHECK(warned("discarding stale complete response"));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10b, 0, CCM::getSequence(5)));
        CHECK(has("info:" + T("err_complete")));
        CCM::complete(true, false);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10b, 1, CCM::getSequence(5)));
        CHECK(has("emit:Complete:0"));
        CCM::setFinalState(CCM::FS_proto);
        CCM::complete(true, false);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10a, 1, CCM::getSequence(5)));
        CHECK(has("emit:Complete:1"));
    }

    void testExperiment()
    {
        std::printf("-- experiment / receiveExperimentResult / reportExperimentationResult\n");
        Fixture f;
        f.craft.stage = 3;
        std::vector<std::pair<int, int> > v;
        v.push_back(std::make_pair(1, 3));
        v.push_back(std::make_pair(2, 0));
        v.push_back(std::make_pair(4, 5));
        v.push_back(std::make_pair(5, -2));
        CCM::experiment(v);
        const uint8_t seq = CCM::getSequence(7);
        CHECK(has("msg:262:seq=" + std::to_string(seq) + ":total=8:1/3;4/5;"));       // 0x106: only the positive point counts
        CHECK(has("box:1:" + T("wait_experiment")));
        CHECK(has("runner:1"));
        CHECK(has("connect:1"));
        // a second request first closes the wait box of the first one
        g_log.clear();
        CCM::experiment(v);
        CHECK(has("close:1"));
        CHECK_EQ(static_cast<int>(CCM::getSequence(7)), static_cast<int>(seq) + 1);
        // the wrong stage: the cancel happened, the message did not
        f.craft.stage = 4;
        g_log.clear();
        CCM::experiment(v);
        CHECK(warned("bad stage"));
        CHECK(!has("msg:262:seq=" + std::to_string(CCM::getSequence(7)) + ":total=8:1/3;4/5;"));
        f.craft.controller = false;
        g_log.clear();
        CCM::experiment(v);
        CHECK(g_log.empty());
        f.craft.controller = true;

        // the answers
        g_log.clear();
        CCM::receiveExperimentResult(CraftGenericIntResponse(0x113, 3, static_cast<uint8_t>(CCM::getSequence(7) + 1)));
        CHECK(warned("discarding stale experiment response"));
        CHECK(has("emit:Experiment:0"));
        g_log.clear();
        g_warnings.clear();
        CCM::receiveExperimentResult(CraftGenericIntResponse(0x113, 9, CCM::getSequence(7)));
        CHECK(warned("discarding invalid experiment result [9]"));
        CHECK(!has("emit:Experiment:0") && !has("info:" + T("err_experiment")));
        g_warnings.clear();
        CCM::receiveExperimentResult(CraftGenericIntResponse(0x113, -2, CCM::getSequence(7)));
        CHECK(warned("discarding invalid experiment result [-2]"));
        g_log.clear();
        CCM::receiveExperimentResult(CraftGenericIntResponse(0x113, -1, CCM::getSequence(7)));
        CHECK(has("info:" + T("err_experiment")));
        CHECK(has("emit:Experiment:0"));
        g_log.clear();
        CCM::receiveExperimentResult(CraftGenericIntResponse(0x113, 5, CCM::getSequence(7)));
        CHECK(!has("info:" + T("err_experiment")));
        CHECK(has("emit:Experiment:0"));
    }

    void testRestartAndRequestSession()
    {
        std::printf("-- receiveGenericResponse (0x10F request session, 0x111 restart)\n");
        Fixture f;
        // 0x10F with a pending tool: the wait box is closed; a refusal says so
        makeTool(5300);
        CCM::startCrafting(NetworkId(5300));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10f, 0, 0));
        CHECK(has("close:1"));
        CHECK(has("info:" + T("err_start")));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10f, 1, 0));
        CHECK(!has("info:" + T("err_start")));
        // without a pending tool: a refused request made on a station (sequence set) examines the look-at target
        CCM::resetStateForTest();
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10f, 0, 1));
        CHECK(has("examine"));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10f, 0, 0));
        CHECK(g_log.empty());
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x10f, 1, 1));
        CHECK(g_log.empty());

        // 0x111: restart
        makeTool(5301);
        CraftDraftSchematicsMessage s;
        s.tool = NetworkId(5301);
        s.schematics.push_back(CraftDraftEntry(1, 2, 3));
        CCM::receiveDraftSchematics(s);
        f.craft.stage = 1;
        CCM::restartCraftingBROKEN(true);
        const uint8_t seq = CCM::getSequence(3);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x111, 1, static_cast<uint8_t>(seq + 2)));
        CHECK(warned("discarding stale CM_restartCraftingSession response"));
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x111, 0, seq));
        CHECK(has("info:" + T("err_restart")));
        CCM::restartCraftingBROKEN(true);
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x111, 1, CCM::getSequence(3)));
        CHECK(has("emit:StageChange:1"));
        CHECK(has("emit:DraftSchematics:1"));
        CCM::restartCraftingBROKEN(true);
        f.craft.stage = 2;
        g_log.clear();
        g_warnings.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x111, 1, CCM::getSequence(3)));
        CHECK(warned("bad stage in restart: 2"));
        CHECK(has("emit:StageChange:1"));
        CHECK(has("emit:DraftSchematics:1"));
        // unknown request ids do nothing
        g_log.clear();
        CCM::receiveGenericResponse(CraftGenericIntResponse(0x2222, 1, 1));
        CHECK(g_log.empty());
    }

    void testSessionEnded()
    {
        std::printf("-- receiveSessionEnded\n");
        Fixture f;
        makeTool(5400);
        CraftDraftSchematicsMessage s;
        s.tool = NetworkId(5400);
        s.schematics.push_back(CraftDraftEntry(1, 2, 3));
        CCM::receiveDraftSchematics(s);
        CCM::requestDraftSlots(0);
        CCM::setFinalState(CCM::FS_proto);
        CHECK(CCM::Ids::craftingTool.isValid());
        g_log.clear();
        CCM::receiveSessionEnded(true);                // a normal end changes nothing here (the windows close themselves)
        CHECK(g_log.empty());
        CHECK(CCM::Ids::craftingTool.isValid());
        CCM::receiveSessionEnded(false);
        CHECK(has("emit:SessionEnded:1"));
        CHECK(!CCM::Ids::craftingTool.isValid());
        CHECK(!CCM::Ids::craftingToolPending.isValid());
        CHECK(CCM::getSchematics().empty());
        CHECK(CCM::getSlots().empty());
        CHECK_EQ(static_cast<int>(CCM::getFinalState()), 0);
        CHECK_EQ(CCM::getCurrentDraftSchematicCrc().first, 0u);
        CHECK(!CCM::getCustomizationSentForTest());
    }

    void testHostBindings()
    {
        std::printf("-- CraftingManagerHost and CraftResultManagerHost over the manager\n");
        Fixture f;
        f.craft.stage = 3;
        f.craft.level = 2;
        f.craft.points = 9;
        CraftingManagerHost::install();
        CHECK(&CraftingHost::get() == &CraftingManagerHost::get());
        CHECK_EQ(CraftingHost::get().findCurrentStage(), 3);
        CHECK(CraftingHost::get().isCrafting());
        CHECK(&CraftingHost::get().getSlots() == &CCM::getSlots());
        CHECK(&CraftingHost::get().getSchematics() == &CCM::getSchematics());
        CHECK(&CraftingHost::get().getCurrentDraftSchematicCrc() == &CCM::getCurrentDraftSchematicCrc());
        CHECK_EQ(CraftingHost::get().getSlotTransferStatus(0), 0);
        makeTool(5500);
        CraftingHost::get().startCrafting(NetworkId(5500));
        CHECK(has("toolStart:5500"));
        CHECK(CCM::Ids::craftingToolPending.getNetworkId() == NetworkId(5500));
        CraftingHost::get().stopCrafting(true, true);
        CHECK(has("emit:SessionEnded:1"));
        ResourceTypeManager::clear();
        ResourceTypeManager::setTypeInfo(NetworkId(77), Unicode::narrowToWide("Kashyyyk Tuber"), "flora_tuber");
        CHECK(CraftingHost::get().findResourceTypeByName(Unicode::narrowToWide("Kashyyyk Tuber")) == NetworkId(77));
        ResourceTypeManager::clear();
        CraftingHost::setHost(nullptr);

        CraftResultManagerHost::install();
        CraftResultHost::Host &h = CraftResultHost::host();
        CHECK(&h == &CraftResultManagerHost::get());
        CHECK_EQ(h.findCurrentStage(), 3);
        CHECK_EQ(h.findCraftingLevel(), 2);
        CHECK_EQ(h.findPlayerCurrentExperimentPoints(false), 9);
        CHECK_EQ(h.getFinalState(), 0);
        h.setFinalState(1);
        CHECK_EQ(h.getFinalState(), 1);
        CHECK_EQ(static_cast<int>(CCM::getFinalState()), 1);
        CHECK(h.canManufacture());
        CHECK(&h.getCurrentDraftSchematicCrc() == &CCM::getCurrentDraftSchematicCrc());
        CHECK(&h.getLocalizedAssemblyResult() == &CCM::getLocalizedAssemblyResult());
        CHECK(h.getManufactureSchematic() == nullptr);
        g_log.clear();
        h.customize();                                  // stage 3: the next stage request
        CHECK(has("box:" + std::to_string(f.craft.nextBox - 1) + ":" + T("wait_customize")));
        std::vector<std::pair<int, int> > v(1, std::make_pair(2, 3));
        h.experiment(v);
        CHECK(has("msg:262:seq=" + std::to_string(CCM::getSequence(7)) + ":total=3:2/3;"));
        CraftResultHost::setHost(nullptr);
    }

    void testQueries()
    {
        std::printf("-- the queries\n");
        Fixture f;
        CHECK(!CCM::isCrafting());
        f.craft.stage = 3;
        CHECK(CCM::isCrafting());
        CHECK_EQ(CCM::findCurrentStage(), 3);
        f.craft.level = 2;
        CHECK_EQ(CCM::findCraftingLevel(), 2);
        f.craft.points = 11;
        CHECK_EQ(CCM::findPlayerCurrentExperimentPoints(), 11);
        f.craft.single = true;
        CHECK_EQ(CCM::findPlayerCurrentExperimentPoints(true), 0);       // the simulator's answer (the simulator is not implemented)
        f.craft.single = false;
        CHECK(!CCM::canExperiment());                                    // no schematic
        float mn, mx, cur, rmax;
        StringId id;
        CHECK(!CCM::findManufactureSchematicAttributeValues(0, id, mn, mx, cur, rmax));
        CHECK(CCM::getHopperOutputSlotName() == "anythingCanMod1");
        CHECK(!CCM::canStartCrafting(NetworkId(31337)));
        f.craft.station = makeClientObject(8000);
        CHECK(CCM::getCraftingStation() == f.craft.station);
        CHECK(CCM::getCraftingTool() == nullptr);
        CCM::Ids::craftingTool = NetworkId(8001);
        ClientObject *t = makeClientObject(8001);
        CHECK(CCM::getCraftingTool() == t);
        CHECK(CCM::getSchematicPrototype() == nullptr);
        CHECK(CCM::getSlots().empty());
        CHECK(CCM::getSchematics().empty());
        CHECK(CCM::getLocalizedAssemblyResult().empty());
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
    testTables();
    testStartStop();
    testDraftSchematics();
    testDraftSlots();
    testTransfers();
    testReadyToAssemble();
    testStageResults();
    testCustomizeAndFinish();
    testExperiment();
    testRestartAndRequestSession();
    testSessionEnded();
    testHostBindings();
    testQueries();
    std::printf("w9_10_craft_manager_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
