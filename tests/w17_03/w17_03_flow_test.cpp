// w17_03_flow_test -- the links of the crafting and resource flow, driven through the real receivers and dispatchers of the
// client with the bytes the Core3 server writes.  No client install needed.
//
//   1. the command table functions of the resource flow (CommandCppFuncs::install registers them, the forwarders are bound):
//        "split" -> CuiInventoryManager::splitContainer; "survey" / "getSample" -> CuiActionManager::performAction
//   2. the radial SPLIT (48) of a resource container: Cui::MenuInfoTypes::executeCommandForMenu -> radial_menu.iff "split" (target) -> the command queue ->
//      ClientCommandQueue::executeClientCommands (the lookups are done by the CuiManagersHost default) -> "ResourceSplitter" + SplitContainer
//   3. "sample" (cppHook "getSample") -> the HUD router "getSample" (routed by SwgCuiResourceSetup) -> CuiSurveyManager::doGetSample ->
//      "requestCoreSample" (the tool, the resource name) as Core3's RequestCoreSampleCommand reads it; "survey" -> the action "survey"
//   4. Core3's ResourceListForSurveyMessage / SurveyMessage through the client's message classes
//   5. a whole Core3 crafting session: PLAY 9 deltas, the controller messages 0x102 / 0x103 / 0x10c / 0x1be / 0x113 / 0x1c2 through ObjControllerMessage, the bridge
//      and ClientController::handleMessage, MSCO 3 / 6 / 7 baselines and deltas (with Core3's miscounted delta 7), the outgoing 0x107 / 0x106 / 0x15a parsed the
//      way Core3's callbacks parse them and the commands tokenized the way Core3's commands tokenize them
//   6. a Core3 resource container (RCNO 3 / 6) and its icon hook
#include "TestHarness.h"
#include "W1703Support.h"

#include "ResourceTestSupport.h"
#include "StubGraphicsApi.h"

#include "BaselineMessages.h"
#include "Callback.h"
#include "CellProperty.h"
#include "ClientController.h"
#include "ClientFactoryObjectTemplate.h"
#include "ClientManufactureSchematicObjectTemplate.h"
#include "ClientManufactureSchematicSynchronizedUi.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientPlayerObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CommandTable.h"
#include "ContainedByProperty.h"
#include "ControllerWireBridge.h"
#include "ControllerWirePayload.h"
#include "CraftMessages.h"
#include "CraftSessionBindings.h"
#include "CreatureBuildingExternals.h"
#include "CuiActionManager.h"
#include "CuiCraftManager.h"
#include "CuiCraftManagerHost.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMenuInfoTypes.h"
#include "CuiSurveyManager.h"
#include "DataTableManager.h"
#include "FactoryObject.h"
#include "Fatal.h"
#include "IffSource.h"
#include "ManufactureSchematicObject.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "RadialMenuRanges.h"
#include "ResourceContainerObject.h"
#include "ScreenHostsInternal.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiResourceSetup.h"
#include "SwgCuiToolbarHost.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "Transform.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace W1703;

namespace
{
    // ---- a data table image (FORM DTII/0001), as the client's .iff files hold them --------------------------------------------------------------------------------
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
        typedef std::vector<std::string> Row;
        std::string table(const Row &cols, const Row &types, const std::vector<Row> &rows)
        {
            std::string colsP;
            le32(colsP, static_cast<uint32_t>(cols.size()));
            for (size_t i = 0; i < cols.size(); ++i)
                cstr(colsP, cols[i]);
            std::string typeP;
            for (size_t i = 0; i < types.size(); ++i)
                cstr(typeP, types[i]);
            std::string rowsP;
            le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < cols.size(); ++c)
                {
                    const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                    if (types[c][0] == 's')
                        cstr(rowsP, v);
                    else if (types[c][0] == 'f')
                    {
                        const float f = static_cast<float>(std::atof(v.c_str()));
                        uint32_t bits;
                        std::memcpy(&bits, &f, sizeof(bits));
                        le32(rowsP, bits);
                    }
                    else
                        le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
                }
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
        }
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // datatables/player/radial_menu.iff with the rows of the client's table this test reaches (caption, range, command, useRadialTarget): row 48 SPLIT = (1.0, "split", 1)
    std::string radialTable()
    {
        std::vector<iffw::Row> rows;
        for (int i = 0; i <= Cui::MenuInfoTypes::SPLIT; ++i)
        {
            iffw::Row r;
            r.push_back(i == Cui::MenuInfoTypes::SPLIT ? "SPLIT" : "ROW");
            r.push_back(i == Cui::MenuInfoTypes::SPLIT ? "1.0" : "6.0");
            r.push_back(i == Cui::MenuInfoTypes::SPLIT ? "split" : "");
            r.push_back("1");
            rows.push_back(r);
        }
        iffw::Row cols; cols.push_back("caption"); cols.push_back("range"); cols.push_back("command"); cols.push_back("useRadialTarget");
        iffw::Row types; types.push_back("s"); types.push_back("f"); types.push_back("s"); types.push_back("i");
        return iffw::table(cols, types, rows);
    }

    // a command of the client's command tables: name, the cppHook column (resolved through the CommandTable function map as loadCommandRow does), visible 3
    void registerCommand(const char *name, const char *cppHook = nullptr)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 3;
        c.m_targetType = 0;
        c.m_cppHook = cppHook ? CommandTable::lookupCppFunc(cppHook) : nullptr;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    // ---- what the managers reach: the command queue (as ClientGameHosts' host does) and the page activation of CuiManager (recorded) ------------------------------------
    class ManagersHost : public CuiManagersHost
    {
    public:
        std::vector<std::string> pages;
        virtual bool hasPlayer() { return true; }
        virtual bool playerHasController() { return true; }
        virtual NetworkId getPlayerNetworkId() { return NetworkId(4242); }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(hash, target, params); }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(name, target, params); }
        virtual void activatePage(const std::string &page) { pages.push_back(page); }
        virtual void createInfoBox(const Unicode::String &) {}
        // getSplittableContainer stays the library default (the fix)
    };

    // the CuiAction adapter of the HUD actions (GroundHudToolbar binds SwgCuiToolbarHost::Services::addAction the same way: with a CuiAction that calls the action)
    struct ToolbarActionAdapter : public CuiAction
    {
        explicit ToolbarActionAdapter(SwgCuiToolbarHost::Action *a) : action(a) {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { return action->performAction(id, params); }
        SwgCuiToolbarHost::Action *action;
    };
    std::vector<std::unique_ptr<ToolbarActionAdapter>> g_adapters;

    void bindToolbarActions()
    {
        SwgCuiToolbarHost::Services &t = SwgCuiToolbarHost::services();
        t.addAction = [](const std::string &id, SwgCuiToolbarHost::Action *action, bool) {
            g_adapters.emplace_back(new ToolbarActionAdapter(action));
            CuiActionManager::addAction(id, g_adapters.back().get(), false);
        };
        t.removeAction = [](SwgCuiToolbarHost::Action *action) {
            for (size_t i = 0; i < g_adapters.size(); ++i)
                if (g_adapters[i]->action == action)
                    CuiActionManager::removeAction(g_adapters[i].get());
        };
        t.performAction = [](const std::string &id, const Unicode::String &params) { CuiActionManager::performAction(id, params); };
    }

    // a recording CuiAction
    struct RecordingAction : public CuiAction
    {
        mutable std::vector<std::string> calls;
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { calls.push_back(id + ":" + narrow(params)); return true; }
    };

    // the SplitContainer message of CuiInventoryManager
    struct SplitLog
    {
        std::vector<std::pair<int64_t, int64_t> > payloads;
        void onSplit(const CuiInventoryManager::Messages::SplitContainer::Payload &p) { payloads.push_back(std::make_pair(p.first.getValue(), p.second.getValue())); }
    };

    ClientObject *makeClientObject(int64_t id)
    {
        ClientObject *const o = new ClientObject(new ClientObjectTemplate("object/test/shared_w17_03.iff"));
        o->setNetworkId(NetworkId(id));
        return o;
    }

    void containIn(Object &item, Object *container)
    {
        if (!item.getContainedByProperty())
            item.addProperty(*new ContainedByProperty(item, nullptr));
        item.getContainedByProperty()->setContainedBy(container ? container->getNetworkId() : NetworkId::cms_invalid, true);
    }

    // =========================================================================================================================================================== 1
    void testCommandFunctionBindings()
    {
        std::printf("-- the command table functions split / survey / getSample: unbound forwarders before the install, bound by installResourceCommands\n");
        ScreenHostsInternal::removeResourceCommands();
        CHECK(CommandCppFuncs::getHandler(0x00489de0) == nullptr);
        CHECK(CommandCppFuncs::getHandler(0x00489420) == nullptr);
        CHECK(CommandCppFuncs::getHandler(0x004894b0) == nullptr);
        CHECK(!ScreenHostsInternal::isResourceCommandsInstalled());
        ScreenHostsInternal::installResourceCommands();
        CHECK(ScreenHostsInternal::isResourceCommandsInstalled());
        CHECK(CommandCppFuncs::getHandler(0x00489de0) != nullptr);
        CHECK(CommandCppFuncs::getHandler(0x00489420) != nullptr);
        CHECK(CommandCppFuncs::getHandler(0x004894b0) != nullptr);
        // the other forwarders are left alone (attack belongs to the combat bindings)
        CHECK(CommandCppFuncs::getHandler(0x00489a50) == nullptr);
        // remove gives back what was bound before
        ScreenHostsInternal::removeResourceCommands();
        CHECK(CommandCppFuncs::getHandler(0x00489de0) == nullptr);
        CommandCppFuncs::Func sentinel = [](const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) {};
        CommandCppFuncs::setHandler(0x00489420, sentinel);
        ScreenHostsInternal::installResourceCommands();
        CHECK(CommandCppFuncs::getHandler(0x00489420) != sentinel);
        ScreenHostsInternal::removeResourceCommands();
        CHECK(CommandCppFuncs::getHandler(0x00489420) == sentinel);
        CommandCppFuncs::setHandler(0x00489420, nullptr);
        // the names of the client's tables resolve to the forwarders CommandCppFuncs::install registered
        CHECK(CommandTable::lookupCppFunc("split") != nullptr);
        CHECK(CommandTable::lookupCppFunc("survey") != nullptr);
        CHECK(CommandTable::lookupCppFunc("getSample") != nullptr);
        ScreenHostsInternal::installResourceCommands();
    }

    // =========================================================================================================================================================== 2
    void testSplitFromTheRadialMenu(MapProvider &provider, RecordingQueueHost &queue, ManagersHost &managers)
    {
        std::printf("-- the radial SPLIT of a resource container: radial_menu.iff \"split\" -> the queue -> -> -> ResourceSplitter + SplitContainer(container, item)\n");
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        registerCommand("split", "split");

        ClientObject *const inventory = makeClientObject(7100);
        ResourceContainerObject *const minerals = new ResourceContainerObject(new ClientTangibleObjectTemplate("object/resource_container/test/shared_w17_03.iff"));
        minerals->setNetworkId(NetworkId(7101));
        containIn(*minerals, inventory);
        FactoryObject *const crate = new FactoryObject(new ClientFactoryObjectTemplate("object/factory/test/shared_w17_03.iff"));
        crate->setNetworkId(NetworkId(7102));
        containIn(*crate, inventory);
        TangibleObject *const plain = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_w17_03.iff"));
        plain->setNetworkId(NetworkId(7103));
        containIn(*plain, inventory);
        ResourceContainerObject *const loose = new ResourceContainerObject(new ClientTangibleObjectTemplate("object/resource_container/test/shared_w17_03b.iff"));
        loose->setNetworkId(NetworkId(7104));

        SplitLog log;
        MessageDispatch::Callback callback;
        callback.connect(log, &SplitLog::onSplit, static_cast<CuiInventoryManager::Messages::SplitContainer *>(nullptr));

        // the default of CuiManagersHost (the application's host does not override it) now answers with the lookups
        NetworkId container;
        CHECK(managers.getSplittableContainer(NetworkId(7101), container) && container == NetworkId(7100));
        CHECK(managers.getSplittableContainer(NetworkId(7102), container) && container == NetworkId(7100));
        CHECK(!managers.getSplittableContainer(NetworkId(7103), container));            // neither a resource container nor a factory crate
        CHECK(!managers.getSplittableContainer(NetworkId(7104), container));            // not contained
        CHECK(!managers.getSplittableContainer(NetworkId(9999), container));            // no such object

        // the radial menu's SPLIT: the data driven command of the menu type with the target (performMenuAction)
        queue.sent.clear();
        managers.pages.clear();
        CHECK(ScreenHostsInternal::executeCommandForMenu(Cui::MenuInfoTypes::SPLIT, NetworkId(7101), 0));
        // "split" is not of the "client_only" group: the queue keeps it for the client function AND sends it
        CHECK(queue.hasCommand("split", 7101, ""));
        CHECK(log.payloads.empty());                                                    // the client function runs from the queue's update
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(log.payloads.size(), static_cast<size_t>(1));
        if (!log.payloads.empty())
            CHECK(log.payloads[0].first == 7100 && log.payloads[0].second == 7101);    // (where the split part goes, what is split)
        CHECK(managers.pages.size() == 1 && managers.pages[0] == "ResourceSplitter");

        // a factory crate splits the same way; a plain item and an uncontained container do not
        log.payloads.clear();
        managers.pages.clear();
        CHECK(ScreenHostsInternal::executeCommandForMenu(Cui::MenuInfoTypes::SPLIT, NetworkId(7102), 0));
        CHECK(ScreenHostsInternal::executeCommandForMenu(Cui::MenuInfoTypes::SPLIT, NetworkId(7103), 0));
        CHECK(ScreenHostsInternal::executeCommandForMenu(Cui::MenuInfoTypes::SPLIT, NetworkId(7104), 0));
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(log.payloads.size(), static_cast<size_t>(1));
        if (!log.payloads.empty())
            CHECK(log.payloads[0].first == 7100 && log.payloads[0].second == 7102);
        CHECK_EQ(managers.pages.size(), static_cast<size_t>(1));

        // without the binding the queue reaches the forwarder only (the state of main): nothing opens
        ScreenHostsInternal::removeResourceCommands();
        log.payloads.clear();
        CHECK(ScreenHostsInternal::executeCommandForMenu(Cui::MenuInfoTypes::SPLIT, NetworkId(7101), 0));
        ClientCommandQueue::executeClientCommands();
        CHECK(log.payloads.empty());
        ScreenHostsInternal::installResourceCommands();

        callback.disconnect(log, &SplitLog::onSplit, static_cast<CuiInventoryManager::Messages::SplitContainer *>(nullptr));
        delete loose;
        delete plain;
        delete crate;
        delete minerals;
        delete inventory;
        provider.files.erase("datatables/player/radial_menu.iff");
        RadialMenuRanges::reset();
    }

    // =========================================================================================================================================================== 3
    void testSurveyAndSampleCommands(RecordingQueueHost &queue)
    {
        std::printf("-- \"sample\" (cppHook getSample) -> -> HUD \"getSample\" -> CuiSurveyManager::doGetSample -> requestCoreSample; \"survey\" -> -> the action \"survey\"\n");
        registerCommand("sample", "getSample");
        registerCommand("survey", "survey");
        registerCommand("requestCoreSample");
        registerCommand("requestSurvey");
        CuiActionManager::install();
        SwgCuiToolbarHost::reset();
        bindToolbarActions();
        SwgCuiToolbarHost::clearUnimplementedReports();
        CuiSurveyManager::install();

        RecordingAction surveyAction;                                                   // the ground HUD's "survey" (SwgCuiHudActionGround) stands behind this id
        CHECK(CuiActionManager::addAction("survey", &surveyAction, false));
        SwgCuiHudAction *const hudAction = new SwgCuiHudAction(nullptr, nullptr);     // registers "getSample" among its ids
        CHECK(CuiActionManager::hasAction("getSample"));

        // the HUD route of "getSample" before SwgCuiResourceSetup chains it (main): logged, nothing sent
        SwgCuiResourceSetup::resetHudHooksForTests();
        queue.sent.clear();
        CuiSurveyManager::setCurrentTool(NetworkId(4242));                             // Core3 hands the player's id as the tool id (ResourceSpawner::sendResourceListForSurvey)
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(4242), Unicode::narrowToWide("Kakatsi"));
        ClientCommandQueue::enqueueCommand(std::string("sample"), NetworkId::cms_invalid, Unicode::String());
        ClientCommandQueue::executeClientCommands();
        CHECK(queue.find("requestCoreSample") == nullptr);
        bool reported = false;
        for (std::set<std::string>::const_iterator i = SwgCuiToolbarHost::unimplementedReports().begin(); i != SwgCuiToolbarHost::unimplementedReports().end(); ++i)
            reported = reported || i->find("\"getSample\" action is registered but its route is not reconstructed") != std::string::npos;
        CHECK(reported);

        // with the route (installHudHooks, run by SwgCuiResourceSetup::installMediators in the client)
        SwgCuiResourceSetup::installHudHooks();
        CHECK(SwgCuiResourceSetup::routeHudAction("getSample") == true);              // (doGetSample ran once more here: one more requestCoreSample below)
        CHECK(!SwgCuiResourceSetup::routeHudAction("survey"));
        queue.sent.clear();
        ClientCommandQueue::enqueueCommand(std::string("sample"), NetworkId::cms_invalid, Unicode::String());
        CHECK(queue.hasCommand("sample", 0, ""));                                      // the command itself also goes to the server (its group is not client_only)
        ClientCommandQueue::executeClientCommands();
        const SentCommand *const sample = queue.find("requestCoreSample");
        CHECK(sample != nullptr);
        if (sample)
        {
            CHECK_EQ(sample->target, static_cast<int64_t>(4242));
            CHECK(sample->params == "Kakatsi");                                       // RequestCoreSampleCommand: session->startSample(arguments.toString())
        }
        // a tool id that is not the player's: the target is the current tool, the parameter that tool's remembered resource (lookup)
        CuiSurveyManager::setCurrentTool(NetworkId(5150));
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(5150), Unicode::narrowToWide("Bria"));
        queue.sent.clear();
        CHECK(SwgCuiResourceSetup::routeHudAction("getSample"));
        {
            const SentCommand *const other = queue.find("requestCoreSample");
            CHECK(other && other->target == 5150 && other->params == "Bria");
        }
        CuiSurveyManager::setCurrentTool(NetworkId(4242));

        // "survey": performs the action "survey" with an empty parameter
        queue.sent.clear();
        ClientCommandQueue::enqueueCommand(std::string("survey"), NetworkId::cms_invalid, Unicode::String());
        ClientCommandQueue::executeClientCommands();
        CHECK(surveyAction.calls.size() == 1 && surveyAction.calls[0] == "survey:");
        // and what the ground action does with it: the tool's remembered resource goes to the server as RequestSurveyCommand reads it
        CuiSurveyManager::doSurvey();
        const SentCommand *const survey = queue.find("requestSurvey");
        CHECK(survey && survey->target == 4242 && survey->params == "Kakatsi");

        // no tool: the survey_notool system message, no command
        CuiSurveyManager::remove();
        CuiSurveyManager::install();
        queue.sent.clear();
        CHECK(SwgCuiResourceSetup::routeHudAction("getSample"));
        CHECK(queue.find("requestCoreSample") == nullptr);

        delete hudAction;
        CuiActionManager::removeAction(&surveyAction);
        CuiSurveyManager::remove();
        CuiActionManager::remove();
        SwgCuiToolbarHost::reset();
        SwgCuiResourceSetup::resetHudHooksForTests();
        g_adapters.clear();
    }

    // =========================================================================================================================================================== 4
    void testCore3SurveyMessages()
    {
        std::printf("-- Core3 ResourceListForSurveyMessage / SurveyMessage through the client's message classes\n");
        // server/zone/packets/resource/ResourceListForSurveyMessage.h (+ ResourceSpawner::sendResourceListForSurvey: name, id, type per resource; then the type and the player id)
        Core3Writer list;
        list.insertShort(4);
        list.insertInt(0x8A64B1D5);
        list.insertInt(0);
        list.insertAscii("Kakatsi"); list.insertLong(0x0000000500000001ull); list.insertAscii("aluminum_agrinium");
        list.insertAscii("Bria"); list.insertLong(0x0000000500000002ull); list.insertAscii("iron_bria");
        list.insertAscii("mineral");
        list.insertLong(4242);
        list.putIntAt(10, 2);                                                           // finish(): insertInt(10, listSize)
        {
            const Archive::ByteStream bytes = list.stream();
            Archive::ReadIterator ri = bytes.begin();
            const ResourceListForSurveyMessage m(ri);
            CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
            CHECK_EQ(m.getData().size(), static_cast<size_t>(2));
            if (m.getData().size() == 2)
            {
                CHECK(m.getData()[0].resourceName == "Kakatsi" && m.getData()[0].resourceId == 0x0000000500000001ll && m.getData()[0].parentClassName == "aluminum_agrinium");
                CHECK(m.getData()[1].resourceName == "Bria" && m.getData()[1].parentClassName == "iron_bria");
            }
            CHECK(m.getType() == "mineral");
            CHECK_EQ(m.getSurveyToolId(), static_cast<int64_t>(4242));               // the client's "survey tool" member holds what Core3 writes there: the player's id
        }
        // server/zone/packets/resource/SurveyMessage.h: x, 0, y, percentage per point
        Core3Writer survey;
        survey.insertShort(2);
        survey.insertInt(0x877F79AC);
        survey.insertInt(0);
        survey.insertFloat(-1200.0f); survey.insertFloat(0.0f); survey.insertFloat(3400.0f); survey.insertFloat(0.42f);
        survey.putIntAt(10, 1);                                                         // updateSize(): insertInt(10, ++listSize)
        survey.insertFloat(-1100.0f); survey.insertFloat(0.0f); survey.insertFloat(3500.0f); survey.insertFloat(0.9f);
        survey.putIntAt(10, 2);
        {
            const Archive::ByteStream bytes = survey.stream();
            Archive::ReadIterator ri = bytes.begin();
            const SurveyMessage m(ri);
            CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
            CHECK_EQ(m.getData().size(), static_cast<size_t>(2));
            if (m.getData().size() == 2)
            {
                // the client's point is (x, y, z): Core3's "y" (the map's north) lands in z, its 0 in y (the window draws x / z)
                CHECK(m.getData()[0].x == -1200.0f && m.getData()[0].y == 0.0f && m.getData()[0].z == 3400.0f && m.getData()[0].efficiency == 0.42f);
                CHECK(m.getData()[1].z == 3500.0f && m.getData()[1].efficiency == 0.9f);
            }
        }
    }

    // =========================================================================================================================================================== 5
    // what CuiCraftManager reaches: the crafting stage / level / points come from the REAL PlayerObject the Core3 PLAY 9 deltas fill, the
    // controller messages go to the player's controller, the message boxes are handles
    class CraftHost : public CuiCraftManagerHost
    {
    public:
        CraftHost() : player(nullptr), controller(nullptr), next(1) {}
        PlayerObject *player;
        Controller *controller;
        int next;
        std::vector<std::string> log;
        virtual bool isSinglePlayer() { return false; }
        virtual bool hasController() { return controller != nullptr; }
        virtual void appendControllerMessage(int message, MessageQueue::Data *data) { controller->appendMessage(message, 0.0f, data, 0x83); }
        virtual int getPlayerCraftingStage() { return player ? player->getCraftingStage() : 0; }
        virtual int getPlayerCraftingLevel() { return player ? player->getExperimentFlag() : 0; }
        virtual int getPlayerExperimentPoints() { return player ? player->getExperimentationPoints() : 0; }
        virtual ClientObject *getCraftingStation() { return nullptr; }
        virtual bool getConfirmCrafting() { return false; }
        virtual void examineLookAtTarget() {}
        virtual void toolStartCrafting(TangibleObject &t) { log.push_back("toolStart:" + std::to_string(t.getNetworkId().getValue())); }
        virtual void toolStopCrafting(TangibleObject &t) { log.push_back("toolStop:" + std::to_string(t.getNetworkId().getValue())); }
        virtual ClientObject *findHopperOutputContent(ClientObject &) { return nullptr; }
        virtual void createInfoBox(const Unicode::String &text) { log.push_back("info:" + narrow(text)); }
        virtual BoxHandle createMessageBox(const Unicode::String &) { return reinterpret_cast<BoxHandle>(static_cast<uintptr_t>(next++)); }
        virtual BoxHandle createYesNoBox(const Unicode::String &) { return reinterpret_cast<BoxHandle>(static_cast<uintptr_t>(next++)); }
        virtual void setBoxRunner(BoxHandle) {}
        virtual void connectBox(BoxHandle) {}
        virtual void closeBox(BoxHandle) {}
        bool logged(const std::string &prefix) const
        {
            for (size_t i = 0; i < log.size(); ++i)
                if (log[i].compare(0, prefix.size(), prefix) == 0)
                    return true;
            return false;
        }
    };

    // the emits the crafting pages listen to
    struct CraftEmits
    {
        CraftEmits()
        {
            cb.connect(*this, &CraftEmits::onSchematics, static_cast<CraftMessages::DraftSchematicsReceived *>(nullptr));
            cb.connect(*this, &CraftEmits::onSlots, static_cast<CraftMessages::DraftSlotsReceived *>(nullptr));
            cb.connect(*this, &CraftEmits::onStage, static_cast<CraftMessages::StageChange *>(nullptr));
            cb.connect(*this, &CraftEmits::onTransfer, static_cast<CraftMessages::SlotTransferStatusChanged *>(nullptr));
            cb.connect(*this, &CraftEmits::onManf, static_cast<CraftMessages::ManufactureSchematicChanged *>(nullptr));
            cb.connect(*this, &CraftEmits::onExperiment, static_cast<CuiCraftManager::Messages::Experiment *>(nullptr));
            cb.connect(*this, &CraftEmits::onCustomize, static_cast<CuiCraftManager::Messages::Customize *>(nullptr));
            cb.connect(*this, &CraftEmits::onComplete, static_cast<CuiCraftManager::Messages::Complete *>(nullptr));
            cb.connect(*this, &CraftEmits::onEnded, static_cast<CuiCraftManager::Messages::SessionEnded *>(nullptr));
        }
        void onSchematics(const std::vector<CraftDraftEntry> &v) { log.push_back("schematics:" + std::to_string(v.size())); }
        void onSlots(const std::vector<DraftSlot> &v) { log.push_back("slots:" + std::to_string(v.size())); }
        void onStage(const int &s) { log.push_back("stage:" + std::to_string(s)); }
        void onTransfer(const bool &) { log.push_back("transfer"); }
        void onManf(const ManufactureSchematicObject &m) { log.push_back("manf:" + std::to_string(m.getNetworkId().getValue())); }
        void onExperiment(const int &v) { log.push_back("experiment:" + std::to_string(v)); }
        void onCustomize(const int &v) { log.push_back("customize:" + std::to_string(v)); }
        void onComplete(const bool &v) { log.push_back(std::string("complete:") + (v ? "1" : "0")); }
        void onEnded(const bool &v) { log.push_back(std::string("ended:") + (v ? "1" : "0")); }
        int count(const std::string &e) const { int n = 0; for (size_t i = 0; i < log.size(); ++i) n += log[i] == e ? 1 : 0; return n; }
        bool has(const std::string &e) const { return count(e) != 0; }
        std::vector<std::string> log;
        MessageDispatch::Callback cb;
    };

    // the outgoing controller messages (the sink of ControllerWireBridge: GameNetwork::send), packed as they leave the client
    std::vector<std::vector<uint8_t> > g_outgoing;
    void recordOutgoing(const ObjControllerMessage &message, bool)
    {
        Archive::ByteStream bytes;
        message.pack(bytes);
        g_outgoing.push_back(std::vector<uint8_t>(bytes.getBuffer(), bytes.getBuffer() + bytes.getSize()));
    }

    // GameNetwork::receiveObjControllerMessage: the ObjControllerMessage unpacked from the bytes, its payload as the controller's queue data (the bridge), then the controller
    void receiveController(ClientController &controller, const Core3Writer &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const ObjControllerMessage message(ri);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        CHECK(data != nullptr);
        controller.handleMessage(message.getMessageId(), message.getValue(), data.get(), message.getFlags());
    }

    // the baselines / deltas receivers of GameNetwork: the package goes to the object
    void receiveBaseline(ClientObject &object, const Core3Baseline &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const BaselinesMessage message(ri);
        CHECK(message.getObjectId() == object.getNetworkId().getValue());
        object.applyBaselines(message.getPackageId(), message.getPayload());
    }
    void receiveDelta(ClientObject &object, const Core3Delta &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const DeltasMessage message(ri);
        CHECK(message.getObjectId() == object.getNetworkId().getValue());
        object.applyDeltas(message.getPackageId(), message.getPayload());
    }

    // the generic int responses of Core3 (sendSlotMessage / the 0x1be / 0x113 / 0x10c messages): request id, value, client counter
    Core3Writer intResponse(uint32_t messageId, uint32_t requestId, uint32_t value, uint8_t counter)
    {
        Core3Writer w = objectControllerMessage(4242, 0x1B, messageId);
        w.insertInt(requestId);
        w.insertInt(value);
        w.insertByte(counter);
        return w;
    }

    // the head of an outgoing ObjControllerMessage as Core3's ObjectControllerMessageCallback reads it (u16, crc, priority, type, object id), then the value the
    // sub-callback's first parseInt() consumes
    bool readControllerHead(Core3Reader &r, uint32_t expectedType)
    {
        r.parseShort();
        const uint32_t crc = r.parseInt();
        r.parseInt();                                                                   // priority (the flags)
        const uint32_t type = r.parseInt();
        const uint64_t object = r.parseLong();
        r.parseInt();                                                                   // the first parseInt() of every crafting callback
        return crc == 0x80CE5E46 && type == expectedType && object == 4242 && !r.overrun;
    }

    const uint64_t kTool = 0x0000000700000010ull, kManf = 0x0000000700000020ull, kProto = 0x0000000700000030ull, kResource = 0x0000000700000040ull;

    // PlayerObjectDeltaMessage9 as CraftingSessionImplementation writes it: the setters in the order of the call site
    struct Play9 : public Core3Delta
    {
        Play9() : Core3Delta(4243, kPLAY, 9) {}
        Play9 &experimentationEnabled(bool e) { startUpdate(1); insertInt(e ? 3 : 1); return *this; }
        Play9 &craftingState(int s) { startUpdate(2); insertInt(static_cast<uint32_t>(s)); return *this; }
        Play9 &closestStation(uint64_t id) { startUpdate(3); insertLong(id); return *this; }
        Play9 &experimentationPoints(uint32_t p) { startUpdate(5); insertInt(p); return *this; }
        Play9 &done() { close(); return *this; }
    };

    void testCore3CraftingSession()
    {
        std::printf("-- a Core3 crafting session through the receivers: PLAY 9, 0x102, MSCO 3/6/7, 0x103, transfer 0x107/0x10c + delta 7, assembly 0x1be, experiment 0x106/0x113, customize, 0x15a, prototype, 0x1c2\n");
        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        const char *const commands[] = { "requestCraftingSession", "cancelCraftingSession", "selectDraftSchematic", "nextCraftingStage", "createPrototype", "createManfSchematic",
                                         "synchronizedUiListen" };
        for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
            registerCommand(commands[i]);
        ManagersHost managers;
        CuiManagersHost::setHost(&managers);

        // the player: a client object with its controller, its PlayerObject, the tool and the prototype
        ClientObject *const playerCreature = makeClientObject(4242);
        ClientController *const controller = new ClientController(playerCreature);
        playerCreature->setController(controller);
        static ClientObject *s_player = nullptr;
        s_player = playerCreature;
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return s_player; };
        ClientObjectExternals::hooks().enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); };
        ClientPlayerObjectTemplate *const playerTemplate = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        PlayerObject *const ghost = new PlayerObject(playerTemplate);
        ghost->setNetworkId(NetworkId(4243));
        TangibleObject *const tool = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/crafting/station/test/shared_w17_03_tool.iff"));
        tool->setNetworkId(NetworkId(static_cast<int64_t>(kTool)));
        TangibleObject *const prototype = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/food/test/shared_w17_03_proto.iff"));
        prototype->setNetworkId(NetworkId(static_cast<int64_t>(kProto)));

        CraftHost craft;
        craft.player = ghost;
        craft.controller = controller;
        CuiCraftManagerHost::setHost(&craft);
        CuiCraftManager::resetStateForTest();
        CuiCraftManager::install();
        CraftSessionBindings::install();
        g_outgoing.clear();
        ControllerWireBridge::install(&recordOutgoing);
        CraftEmits emits;

        // ---- the tool: requestCraftingSession at the tool (RequestCraftingSessionCommand: "the target is either the crafting tool ...", no arguments)
        CuiCraftManager::startCrafting(NetworkId(static_cast<int64_t>(kTool)));
        CHECK(craft.logged("toolStart:"));
        CHECK(queue.hasCommand("requestCraftingSession", static_cast<int64_t>(kTool), ""));

        // ---- CraftingSessionImplementation::startSession: PLAY 9 (experimentation enabled -- a station is near, state 1, the station, 0 points), then 0x102
        receiveDelta(*ghost, Play9().experimentationEnabled(true).craftingState(1).closestStation(0).experimentationPoints(0).done());
        CHECK_EQ(ghost->getCraftingStage(), 1);
        CHECK_EQ(ghost->getExperimentFlag(), 3);
        CHECK_EQ(ghost->getExperimentationPoints(), 0);
        CHECK_EQ(CuiCraftManager::findCurrentStage(), 1);
        {
            Core3Writer w = objectControllerMessage(4242, 0x0B, 0x102);
            w.insertLong(kTool);
            w.insertLong(0);                                                           // no station
            w.insertInt(2);
            w.insertInt(0x11111111); w.insertInt(0x11111111); w.insertInt(4);          // getClientObjectCRC twice, the tool tab
            w.insertInt(0x22222222); w.insertInt(0x22222222); w.insertInt(4);
            receiveController(*controller, w);
        }
        CHECK(managers.pages.size() == 1 && managers.pages[0] == "WS_CraftDraft");
        CHECK(emits.has("schematics:2"));
        CHECK_EQ(CuiCraftManager::getSchematics().size(), static_cast<size_t>(2));
        if (CuiCraftManager::getSchematics().size() == 2)
        {
            CHECK(CuiCraftManager::getSchematics()[1].serverCrc == 0x22222222u && CuiCraftManager::getSchematics()[1].sharedCrc == 0x22222222u);
            CHECK_EQ(CuiCraftManager::getSchematics()[1].categories, 4u);
        }
        CHECK(CuiCraftManager::Ids::craftingTool.getNetworkId() == NetworkId(static_cast<int64_t>(kTool)));

        // ---- the player picks the second schematic: "selectDraftSchematic" "1" (SelectDraftSchematicCommand: index = tokenizer.getIntToken())
        queue.sent.clear();
        CuiCraftManager::requestDraftSlots(1);
        {
            const SentCommand *const select = queue.find("selectDraftSchematic");
            CHECK(select != nullptr);
            if (select)
            {
                Core3Tokenizer t(select->params);
                CHECK(t.hasMoreTokens() && t.getIntToken() == 1);
            }
        }

        // ---- createSessionObjects: the manufacture schematic in the tool, ManufactureSchematicImplementation::sendBaselinesTo (MSCO 3 prototype form, 6 active, 8, 9), PLAY 9
        ManufactureSchematicObject *const manf = new ManufactureSchematicObject(new ClientManufactureSchematicObjectTemplate("object/manufacture_schematic/shared_generic_schematic.iff"));
        manf->setNetworkId(NetworkId(static_cast<int64_t>(kManf)));
        manf->beginBaselines();
        {
            Core3Baseline b(kManf, kMSCO, 3, 0x09);                                   // ManufactureSchematicObjectMessage3(manufactureSchematic, playerName)
            b.insertFloat(12.0f);                                                      // complexity
            b.insertStringId("food_name", "bofa_treat");                               // getObjectNameStringIdFile / Name
            b.insertUnicode("");                                                       // custom name
            b.insertInt(1);                                                            // data size
            b.insertInt(0);                                                            // manufacture limit
            b.insertInt(0x01); b.insertInt(0x01); b.insertByte(0);                     // the attribute map: one ADD
            b.insertStringId("crafting", "complexity");
            b.insertFloat(12.0f);
            b.insertUnicode("Crafter");
            b.insertInt(25);
            b.insertFloat(8.0f);
            b.setSize();
            receiveBaseline(*manf, b);
        }
        {
            Core3Baseline b(kManf, kMSCO, 6, 0x07);                                   // ManufactureSchematicObjectMessage6(oid, schematicCRC, activeCraft)
            b.insertInt(0x76);
            b.insertInt(0);
            b.insertInt(0x22222222);
            b.insertShort(0x01);
            b.setSize();
            receiveBaseline(*manf, b);
        }
        {
            Core3Baseline b8(kManf, kMSCO, 8, 0x00);
            b8.setSize();
            receiveBaseline(*manf, b8);
            Core3Baseline b9(kManf, kMSCO, 9, 0x00);
            b9.setSize();
            receiveBaseline(*manf, b9);
        }
        queue.sent.clear();
        manf->endBaselines();                                                          // SceneEndBaselines
        CHECK(manf->getComplexity() == 12.0f);
        CHECK(manf->getObjectNameStringId() == StringId("food_name", "bofa_treat"));
        CHECK(narrow(manf->getCreatorName()) == "Crafter");
        CHECK_EQ(manf->getItemsPerContainer(), 25);
        CHECK(manf->getManufactureTime() == 8.0f);
        CHECK(manf->getAttributes().size() == 1 && manf->getAttributes().begin()->first == StringId("crafting", "complexity") && manf->getAttributes().begin()->second == 12.0f);
        CHECK_EQ(manf->getDraftSchematicSharedTemplate(), 0x22222222u);
        CHECK(manf->isCrafting());
        CHECK(manf->getClientSynchronizedUi() != nullptr);                             // the session ui is made because Core3 marked the schematic active
        CHECK(queue.hasCommand("synchronizedUiListen", static_cast<int64_t>(kManf), "")); // SynchronizedUiListenCommand at the schematic -> synchronizedUIListen
        receiveDelta(*ghost, Play9().experimentationPoints(0xFFFFFFFF).craftingState(2).done());
        CHECK_EQ(CuiCraftManager::findCurrentStage(), 2);

        // ---- ManufactureSchematicImplementation::synchronizedUIListen: sendMsco7 (two slots, nothing loaded, no groups yet, ready), then the 0x103 of sendIngredientForUIListen
        {
            Core3Baseline b(kManf, kMSCO, 7, 0x15);
            b.insertInt(2); b.insertInt(3);                                            // ingredientNames
            b.insertStringId("craft_food_ingredients_n", "dried_fruit");
            b.insertStringId("craft_food_ingredients_n", "additive");
            b.insertInt(2); b.insertInt(3); b.insertInt(0); b.insertInt(0);            // ingredientTypes
            b.insertInt(2); b.insertInt(3); b.insertInt(0); b.insertInt(0);            // slotOIDs (empty Vector<uint64> each)
            b.insertInt(2); b.insertInt(3); b.insertInt(0); b.insertInt(0);            // slotQuantities
            b.insertInt(2); b.insertInt(3); b.insertFloat(0.0f); b.insertFloat(0.0f);  // slotQualities
            b.insertInt(2); b.insertInt(3); b.insertInt(0xFFFFFFFF); b.insertInt(0xFFFFFFFF);   // slotClean
            b.insertInt(2); b.insertInt(3); b.insertInt(0); b.insertInt(1);            // slotIndexes
            b.insertByte(8);                                                           // ingredient counter (slots * 4)
            for (int i = 0; i < 4; ++i) { b.insertInt(0); b.insertInt(0); }            // experimenting names / values / offsets / max (no group yet)
            for (int i = 0; i < 5; ++i) { b.insertInt(0); b.insertInt(0); }            // customization name / palette / start / end / palette
            b.insertByte(0);                                                           // customization counter
            b.insertFloat(0.0f);                                                       // risk factor
            b.insertInt(0); b.insertInt(0);                                            // template list
            b.insertByte(1);                                                           // ready
            b.setSize();
            receiveBaseline(*manf, b);
        }
        CHECK_EQ(manf->getIngredientCount(), 2);
        {
            Crafting::IngredientSlot slot;
            CHECK(manf->getIngredient(StringId("craft_food_ingredients_n", "dried_fruit"), slot));
            CHECK(slot.ingredients.empty() && slot.draftSlotIndex == 0 && slot.draftSlotOption == -1);
        }
        {
            Core3Writer w = objectControllerMessage(4242, 0x1B, 0x103);
            w.insertLong(kTool); w.insertLong(kManf); w.insertLong(kProto);
            w.insertInt(2);
            w.insertByte(1);                                                           // allowFactory
            w.insertInt(2);
            // DraftSlot::insertToMessage of a RESOURCESLOT (3 x "organic")
            w.insertAscii("craft_food_ingredients_n"); w.insertInt(0); w.insertAscii("dried_fruit");
            w.insertByte(0);
            w.insertInt(1);
            w.insertAscii("craft_food_ingredients_n"); w.insertInt(0); w.insertAscii("dried_fruit");
            w.insertUnicode("organic");
            w.insertByte(4); w.insertInt(3);
            // an OPTIONALIDENTICALSLOT (1 component)
            w.insertAscii("craft_food_ingredients_n"); w.insertInt(0); w.insertAscii("additive");
            w.insertByte(1);
            w.insertInt(1);
            w.insertAscii("craft_food_ingredients_n"); w.insertInt(0); w.insertAscii("additive");
            w.insertUnicode("object/tangible/component/food/shared_additive_light.iff");
            w.insertByte(2); w.insertInt(1); w.insertShort(0);
            w.insertShort(0);                                                          // the trailing short of sendIngredientForUIListen
            receiveController(*controller, w);
        }
        CHECK_EQ(CuiCraftManager::getSlots().size(), static_cast<size_t>(2));
        if (CuiCraftManager::getSlots().size() == 2)
        {
            const DraftSlot &a = CuiCraftManager::getSlots()[0];
            const DraftSlot &b = CuiCraftManager::getSlots()[1];
            CHECK(a.name == StringId("craft_food_ingredients_n", "dried_fruit") && !a.optional);
            CHECK(a.options.size() == 1 && a.options[0].type == Crafting::IT_resourceClass && a.options[0].amountNeeded == 3 && narrow(a.options[0].ingredient) == "organic");
            CHECK(b.optional && b.options.size() == 1 && b.options[0].type == Crafting::IT_template && b.options[0].amountNeeded == 1);
        }
        CHECK(CuiCraftManager::getManufactureSchematic() == manf);
        CHECK(CuiCraftManager::getSchematicPrototype() == prototype);
        CHECK(CuiCraftManager::canManufacture());
        CHECK(emits.has("slots:2"));                                                   // the schematic was ready (MSCO 7 first): the page gets its slots

        // the player puts 3 units of a resource into slot 0: 0x107 from ManufactureSchematicObject::transferToSlot through the player's controller
        CuiCraftManager::transferToSlot(NetworkId(static_cast<int64_t>(kResource)), 0, 0);
        controller->alter(0.0f);
        controller->conclude();
        CHECK_EQ(g_outgoing.size(), static_cast<size_t>(1));
        uint8_t transferCounter = 0;
        if (g_outgoing.size() == 1)
        {
            // CraftingAddIngredientCallback::parse: parseInt, objectID = parseLong, slot = parseInt, parseInt, counter = parseByte
            Core3Reader r(&g_outgoing[0][0], g_outgoing[0].size());
            CHECK(readControllerHead(r, 0x107));
            CHECK(r.parseLong() == kResource);
            CHECK_EQ(r.parseInt(), 0u);
            CHECK_EQ(r.parseInt(), 0u);
            transferCounter = static_cast<uint8_t>(r.parseByte());
            CHECK(transferCounter == CuiCraftManager::getSequence(4));
            CHECK(!r.overrun && r.remaining() == 0);
        }
        CHECK_EQ(CuiCraftManager::getSlotTransferStatus(0), 1);
        // addIngredientToSlot -> DMSCO6 (the change signal, byte 5), sendDelta7 (Core3 writes ONE as the update count and four more updates: the 2005 client reads to the end of the
        // package, AutoDeltaByteStream::unpackDeltas), DMSCO3 (complexity), then sendSlotMessage(counter, OK)
        emits.log.clear();
        {
            Core3Delta d(kManf, kMSCO, 6);
            d.startUpdate(5); d.insertByte(0);                                        // insertToResourceSlot(slot): Core3 writes the slot number into the change signal
            d.close();
            receiveDelta(*manf, d);
        }
        // the signal of slot 0 is the value the byte already had: the callback of runs only for a changed value, nothing is emitted (Core3 quirk; the counter below does it)
        CHECK(!emits.has("manf:" + std::to_string(static_cast<int64_t>(kManf))));
        {
            Core3Delta d(kManf, kMSCO, 7);
            d.insertShort(1); d.startList(1, 4); d.insertByte(2); d.insertShort(0); d.insertInt(4);                                   // ingredientTypes.set(0, 4)
            d.insertShort(2); d.startList(1, 4); d.insertByte(2); d.insertShort(0); d.insertInt(1); d.insertLong(kResource);        // slotOIDs.set(0, {resource})
            d.insertShort(3); d.startList(1, 4); d.insertByte(2); d.insertShort(0); d.insertInt(1); d.insertInt(3);                 // slotQuantities.set(0, {3})
            d.insertShort(5); d.startList(1, 4); d.insertByte(2); d.insertShort(0); d.insertInt(0);                                   // slotClean.set(0, 0)
            d.startUpdate(7); d.insertByte(9);                                                                                       // the ingredient counter
            d.close();
            CHECK_EQ(d.updateCount, 1);
            receiveDelta(*manf, d);
        }
        // the changed ingredient counter (8 -> 9): Ingredients -> onIngredientsChanged -> ChangeSignal -> the assembly page's tag (CraftSessionBindings)
        CHECK(emits.has("manf:" + std::to_string(static_cast<int64_t>(kManf))));
        {
            Crafting::IngredientSlot slot;
            CHECK(manf->getIngredient(StringId("craft_food_ingredients_n", "dried_fruit"), slot));
            CHECK(slot.ingredientType == Crafting::IT_resourceClass && slot.draftSlotOption == 0);
            CHECK(slot.ingredients.size() == 1 && slot.ingredients[0]->ingredient == NetworkId(static_cast<int64_t>(kResource)) && slot.ingredients[0]->count == 3);
        }
        {
            Core3Delta d(kManf, kMSCO, 3);
            d.startUpdate(0); d.insertFloat(15.0f);
            d.close();
            receiveDelta(*manf, d);
        }
        CHECK(manf->getComplexity() == 15.0f);
        receiveController(*controller, intResponse(0x10C, 0x107, 0, transferCounter));
        CHECK_EQ(CuiCraftManager::getSlotTransferStatus(0), 0);
        CHECK(CuiCraftManager::isReadyToAssemble());

        // ---- assembly: "nextCraftingStage" "<counter>" (NextCraftingStageCommand: clientCounter = getIntToken); Core3 initialAssembly with a station: PLAY 9 (state 3, 10 points),
        //      DMSCO3 (crafting values, complexity), DMSCO7 updateForAssembly (one group "exp_filling" at 40 %, max 85 %), 0x1be (0x109, AMAZINGSUCCESS 0? -> GOODSUCCESS 3)
        queue.sent.clear();
        CuiCraftManager::assemble(true);
        uint8_t assembleCounter = 0;
        {
            const SentCommand *const next = queue.find("nextCraftingStage");
            CHECK(next != nullptr);
            if (next)
            {
                Core3Tokenizer t(next->params);
                CHECK(t.hasMoreTokens());
                assembleCounter = static_cast<uint8_t>(t.getIntToken());
                CHECK(assembleCounter == CuiCraftManager::getSequence(0));
            }
        }
        receiveDelta(*ghost, Play9().craftingState(3).experimentationPoints(10).done());
        {
            Core3Delta d(kManf, kMSCO, 3);
            // updateCraftingValues: startList(count, count) -- Core3 writes the value count as the map's baseline command counter
            d.startUpdate(5); d.startList(2, 2);
            d.insertByte(0); d.insertStringId("crafting", "filling"); d.insertFloat(42.0f);
            d.insertByte(0); d.insertStringId("crafting", "quality"); d.insertFloat(7.0f);
            d.startUpdate(0); d.insertFloat(16.0f);
            d.close();
            receiveDelta(*manf, d);
        }
        {
            Core3Delta d(kManf, kMSCO, 7);
            d.startUpdate(0x08); d.insertInt(1); d.insertInt(1); d.insertByte(1); d.insertShort(0); d.insertStringId("crafting", "exp_filling");
            d.startUpdate(0x09); d.startList(1, 1); d.addListFloatElement(0, 0.0f);
            d.startUpdate(0x0A); d.startList(1, 1); d.addListFloatElement(0, 0.0f);
            d.startUpdate(0x0B); d.startList(1, 1); d.addListFloatElement(0, 0.0f);
            d.startUpdate(0x0C); d.startList(1, 1); d.addListFloatElement(0, 0.0f);
            d.startUpdate(0x09); d.startList(1, 2); d.removeListFloatElement(0, 0.40f);   // update9(initial)
            d.startUpdate(0x0B); d.startList(1, 2); d.removeListFloatElement(0, 1.0f);    // update0B
            d.startUpdate(0x0C); d.startList(1, 2); d.removeListFloatElement(0, 0.85f);   // update0C
            d.startUpdate(0x12); d.insertFloat(0.05f);                                     // update12: the failure rate
            d.startUpdate(0x13); d.startList(1, 1); d.insertByte(1); d.insertShort(0); d.insertAscii("object/tangible/food/crafted/shared_dessert_bofa_treat.iff");
            d.close();
            receiveDelta(*manf, d);
        }
        receiveController(*controller, intResponse(0x1BE, 0x109, 3, assembleCounter));
        CHECK_EQ(CuiCraftManager::findCurrentStage(), 3);
        CHECK(emits.has("stage:3"));                                                   // receiveNextCraftingStageResult: the experiment page follows
        // AutoDeltaMap::unpackDelta skips (baseline counter - target) + count commands: the MSCO 3 baseline left the counter at 1 (Core3 writes 1, 1), the delta
        // says target 2 with 2 commands, so the original client drops the FIRST crafting value Core3 sends and keeps the rest (a Core3 counter quirk)
        CHECK(manf->getAttributes().count(StringId("crafting", "filling")) == 0);
        CHECK(manf->getAttributes().count(StringId("crafting", "quality")) == 1);
        CHECK(manf->getAttributes().count(StringId("crafting", "complexity")) == 1);
        CHECK_EQ(manf->getComplexity(), 16.0f);
        CHECK_EQ(manf->getExperimentAttribCount(), 1);
        {
            StringId name;
            float minValue = -1.0f, maxValue = -1.0f, resourceMax = -1.0f, current = -1.0f;
            CHECK(manf->getExperimentAttribData(0, name, minValue, maxValue, resourceMax, current));
            CHECK(name == StringId("crafting", "exp_filling"));
            CHECK(current == 0.40f && minValue == 0.0f && maxValue == 1.0f && resourceMax == 0.85f);
        }
        CHECK(manf->getExperimentMod() == 0.05f);
        CHECK(manf->getCustomAppearanceCount() == 1);
        CHECK(CuiCraftManager::canExperiment());
        CHECK_EQ(CuiCraftManager::findPlayerCurrentExperimentPoints(), 10);

        // ---- experimentation: 2 points into row 0 -> 0x106 (CraftingExperimentCallback: parseInt, counter = parseByte, rows = parseInt, (row, points) per row)
        CuiCraftManager::IntPairVector points;
        points.push_back(std::make_pair(0, 2));
        CuiCraftManager::experiment(points);
        controller->alter(0.0f);
        controller->conclude();
        CHECK_EQ(g_outgoing.size(), static_cast<size_t>(2));
        uint8_t experimentCounter = 0;
        if (g_outgoing.size() == 2)
        {
            Core3Reader r(&g_outgoing[1][0], g_outgoing[1].size());
            CHECK(readControllerHead(r, 0x106));
            experimentCounter = static_cast<uint8_t>(r.parseByte());
            CHECK(experimentCounter == CuiCraftManager::getSequence(7));
            CHECK_EQ(r.parseInt(), 1u);
            CHECK_EQ(r.parseInt(), 0u);
            CHECK_EQ(r.parseInt(), 2u);
            CHECK(!r.overrun && r.remaining() == 0);
        }
        receiveDelta(*ghost, Play9().experimentationPoints(8).done());
        {
            Core3Delta d(kManf, kMSCO, 7);
            d.startUpdate(0x09); d.startList(1, 3); d.removeListFloatElement(0, 0.55f);   // update9(false)
            d.close();
            receiveDelta(*manf, d);
        }
        emits.log.clear();
        receiveController(*controller, intResponse(0x113, 0x105, 3, experimentCounter));
        CHECK(emits.has("experiment:0"));
        CHECK(craft.logged("info:"));                                                  // reportExperimentationResult: the result box
        {
            StringId name;
            float a = 0, b = 0, c = 0, current = 0;
            CHECK(manf->getExperimentAttribData(0, name, a, b, c, current) && current == 0.55f);
        }

        // ---- customization: nextCraftingStage (finishAssembly: PLAY 9 state 4, 0x1be (0x109, 4))
        queue.sent.clear();
        CuiCraftManager::customize();
        uint8_t customizeCounter = 0;
        {
            const SentCommand *const next = queue.find("nextCraftingStage");
            CHECK(next != nullptr);
            if (next)
            {
                Core3Tokenizer t(next->params);
                customizeCounter = static_cast<uint8_t>(t.getIntToken());
            }
        }
        receiveDelta(*ghost, Play9().craftingState(4).done());
        emits.log.clear();
        receiveController(*controller, intResponse(0x1BE, 0x109, 4, customizeCounter));
        CHECK(emits.has("customize:4"));

        // ---- the prototype: 0x15a (CraftingCustomizationCallback: parseInt, name = parseUnicode, templateChoice = parseByte, schematicCount = parseInt, counter = parseByte, pairs)
        CuiCraftManager::setFinalState(CuiCraftManager::FS_proto);
        CuiCraftManager::complete(true, false);
        controller->alter(0.0f);
        controller->conclude();
        CHECK_EQ(g_outgoing.size(), static_cast<size_t>(3));
        if (g_outgoing.size() == 3)
        {
            Core3Reader r(&g_outgoing[2][0], g_outgoing[2].size());
            CHECK(readControllerHead(r, 0x15A));
            CHECK(r.parseUnicode() == narrow(manf->getObjectName()));
            CHECK_EQ(r.parseByte(), 0xFFu);                                           // no appearance chosen: templateChoice 0xff keeps the prototype's template
            CHECK_EQ(r.parseInt(), static_cast<uint32_t>(manf->getCount()));
            CHECK_EQ(r.parseByte(), 0u);                                               // no customization pairs
            CHECK(!r.overrun && r.remaining() == 0);
        }
        // Core3's answer (0x10c 0x15a 0 0) -> nextCraftingStage to the finish stage -> finishStage1 (PLAY 9 state 5, 0x1be 0x109 4) -> "createPrototype" "<counter> 1"
        queue.sent.clear();
        receiveController(*controller, intResponse(0x10C, 0x15A, 0, 0));
        uint8_t finishCounter = 0;
        {
            const SentCommand *const next = queue.find("nextCraftingStage");
            CHECK(next != nullptr);
            if (next)
            {
                Core3Tokenizer t(next->params);
                finishCounter = static_cast<uint8_t>(t.getIntToken());
            }
        }
        receiveDelta(*ghost, Play9().craftingState(5).done());
        queue.sent.clear();
        receiveController(*controller, intResponse(0x1BE, 0x109, 4, finishCounter));
        uint8_t completeCounter = 0;
        {
            const SentCommand *const proto = queue.find("createPrototype");
            CHECK(proto != nullptr);
            if (proto)
            {
                // CreatePrototypeCommand: clientCounter = getIntToken, createItem = getIntToken
                Core3Tokenizer t(proto->params);
                completeCounter = static_cast<uint8_t>(t.getIntToken());
                CHECK(completeCounter == CuiCraftManager::getSequence(5));
                CHECK(t.hasMoreTokens() && t.getIntToken() == 1);
            }
        }
        // createPrototype -> closeCraftingWindow(counter, true): 0x10c (0x10a, 1), 0x10c (0x10a, 0), 0x1c2 (counter); cancelSession: PLAY 9 state 0
        emits.log.clear();
        receiveController(*controller, intResponse(0x10C, 0x10A, 1, completeCounter));
        receiveController(*controller, intResponse(0x10C, 0x10A, 0, completeCounter));
        CHECK_EQ(emits.count("complete:1"), 1);                                        // the second answer finds the request's sequence moved on and is dropped
        // 0x1c2: the 2005 client reads its byte as "normal exit"; Core3 writes the client counter there.  The counter of the first prototype of a session is 0 (the
        // sequence of createPrototype starts at 0), so the client takes Core3's close for an abnormal end: the session_ended line and SessionEnded (the windows close)
        {
            Core3Writer w = objectControllerMessage(4242, 0x1B, 0x1C2);
            w.insertByte(completeCounter);
            receiveController(*controller, w);
        }
        CHECK(completeCounter == 0);
        CHECK(emits.has("ended:1"));
        CHECK(!CuiCraftManager::Ids::craftingTool.isValid());
        receiveDelta(*ghost, Play9().craftingState(0).done());
        CHECK(!CuiCraftManager::isCrafting());
        // a non-zero byte (a later prototype's counter) is the normal end: nothing more happens
        emits.log.clear();
        {
            Core3Writer w = objectControllerMessage(4242, 0x1B, 0x1C2);
            w.insertByte(3);
            receiveController(*controller, w);
        }
        CHECK(emits.log.empty());
        CHECK_EQ(ControllerWireBridge::getDroppedCount(), 0);

        ControllerWireBridge::install(nullptr);
        CraftSessionBindings::remove();
        CuiCraftManager::remove();
        CuiCraftManager::resetStateForTest();
        CuiCraftManagerHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        delete manf;
        delete prototype;
        delete tool;
        delete ghost;
        playerCreature->setController(nullptr);
        s_player = nullptr;
        delete playerCreature;
    }

    // =========================================================================================================================================================== 6
    void testCore3ResourceContainer()
    {
        std::printf("-- a Core3 resource container: RCNO 3 (TANO 3 + quantity + resource id) and RCNO 6 (max, type, name) -> ResourceContainerObject; the icon hook gets the type\n");
        static std::vector<int64_t> s_icons;
        s_icons.clear();
        void (*const previous)(ClientObject &, const NetworkId &) = ClientObjectExternals::hooks().resourceContainerApplyIcon;
        ClientObjectExternals::hooks().resourceContainerApplyIcon = [](ClientObject &, const NetworkId &type) { s_icons.push_back(type.getValue()); };
        ResourceContainerObject *const rc = new ResourceContainerObject(new ClientTangibleObjectTemplate("object/resource_container/test/shared_w17_03c.iff"));
        rc->setNetworkId(NetworkId(7200));
        rc->beginBaselines();
        {
            Core3Baseline b(7200, kRCNO, 3, 0x0F);                                    // ResourceContainerObjectMessage3: TangibleObjectMessage3 + quantity + spawn id
            b.insertFloat(1.0f);
            b.insertStringId("resource_container_n", "inorganic_minerals_small");
            b.insertUnicode("");
            b.insertInt(1);
            b.insertAscii("");                                                         // customization
            b.insertInt(0); b.insertInt(0);                                            // visible components
            b.insertInt(0);                                                            // options bitmask
            b.insertInt(0);                                                            // use count
            b.insertInt(0); b.insertInt(1000);                                         // damage, max condition
            b.insertByte(1);                                                           // visible
            b.insertInt(375);
            b.insertLong(0x0000000500000001ull);
            b.setSize();
            receiveBaseline(*rc, b);
        }
        {
            Core3Baseline b(7200, kRCNO, 6, 0x05);                                    // ResourceContainerObjectMessage6
            b.insertAscii(""); b.insertInt(0); b.insertAscii("");
            b.insertUnicode("");
            b.insertInt(100000);
            b.insertAscii("aluminum_agrinium");
            b.insertUnicode("Kakatsi");
            b.setSize();
            receiveBaseline(*rc, b);
        }
        rc->endBaselines();
        CHECK_EQ(rc->getQuantity(), 375);
        CHECK(rc->getResourceType() == NetworkId(static_cast<int64_t>(0x0000000500000001ull)));
        CHECK_EQ(rc->getMaxQuantity(), 100000);
        CHECK(rc->getParentName() == "aluminum_agrinium");
        CHECK(narrow(rc->getResourceName()) == "Kakatsi");
        CHECK(rc->getComplexity() == 1.0f);
        rc->alter(0.0f);                                                               // the icon follows the type once the object is initialized
        CHECK(s_icons.size() == 1 && s_icons[0] == static_cast<int64_t>(0x0000000500000001ull));
        // ResourceContainerObjectDeltaMessage3::updateQuantity (index 0x0b)
        {
            Core3Delta d(7200, kRCNO, 3);
            d.addIntUpdate(0x0B, 120);
            d.close();
            receiveDelta(*rc, d);
        }
        CHECK_EQ(rc->getQuantity(), 120);
        delete rc;
        ClientObjectExternals::hooks().resourceContainerApplyIcon = previous;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    CellProperty::install();
    StubGraphicsApi::install();
    ResTest::installLocalization();
    ClientObjectExternals::resetHooks();
    ResTest::installIdHooks();
    Callback::install();
    struct NullNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object * { return NetworkIdManager::getObjectById(p->getContainedByNetworkId()); };
    CommandTable::clear();
    CommandCppFuncs::install();

    DataTableManager::install(false);
    MapProvider provider;
    IffSource::setProvider(&provider);

    RecordingQueueHost queue;
    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&queue);
    ClientCommandQueue::install();
    ManagersHost managers;
    CuiManagersHost::setHost(&managers);

    // a Fatal / ReadException inside one section fails it and lets the others run
    const auto guarded = [](const char *name, const std::function<void()> &section) {
        try
        {
            section();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    };
    guarded("command bindings", []() { testCommandFunctionBindings(); });
    guarded("split", [&]() { testSplitFromTheRadialMenu(provider, queue, managers); });
    guarded("survey / sample", [&]() { testSurveyAndSampleCommands(queue); });
    guarded("Core3 survey messages", []() { testCore3SurveyMessages(); });

    CuiManagersHost::setHost(nullptr);
    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();

    guarded("Core3 crafting session", []() { testCore3CraftingSession(); });
    guarded("Core3 resource container", []() { testCore3ResourceContainer(); });

    ScreenHostsInternal::removeResourceCommands();
    IffSource::setProvider(nullptr);
    std::printf("\nw17_03_flow_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
