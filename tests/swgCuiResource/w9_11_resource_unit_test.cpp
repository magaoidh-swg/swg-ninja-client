// w9_11_resource_unit_test.cpp -- behaviour tests of the survey, sampling and harvester screens with hand-derived expectations (no game data).  The groups are:
//   * CuiSurveyManager  * CuiResourceManager  * the survey geometry
//   * SwgCuiSurvey  * SwgCuiResourceExtraction_Quantity  * ..._Hopper and its table model
//   * ..._SetResource and its table model  * SwgCuiResourceExtraction  * SwgCuiResourceSetup
#include "TestHarness.h"
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86; the x64 software control word)

#include "ResourceTestSupport.h"

#include "Archive.h"
#include "ClientCommandQueue.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CuiMediatorFactory.h"
#include "CuiResourceManager.h"
#include "CuiStringIdsDialogs.h"
#include "CuiSurveyManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWidgetGroundRadarHost.h"
#include "Fatal.h"
#include "Game.h"
#include "MemoryBlockManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "CellProperty.h"
#include "PerThreadData.h"
#include "StubGraphicsApi.h"
#include "Transform.h"
#include "ResourceTypeManager.h"
#include "StructureInstall.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiResourceExtraction.h"
#include "SwgCuiResourceExtraction_Hopper.h"
#include "SwgCuiResourceExtraction_Quantity.h"
#include "SwgCuiResourceExtraction_SetResource.h"
#include "SwgCuiResourceSetup.h"
#include "SwgCuiResourceStringIds.h"
#include "SwgCuiSurvey.h"
#include "SwgCuiToolbarHost.h"
#include "Transceiver.h"
#include "Universe.h"
#include "ResourceClassObject.h"
#include <float.h>
#include "UIMessage.h"
#include "UITable.h"

#include <cmath>
#include <cstdio>

using namespace ResTest;

namespace
{
    // ---- command table: the commands of the library -----------------------------------------------------------------------------------------------------
    std::map<uint32_t, std::string> g_commandNames;

    void registerCommand(const char *name)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        c.m_targetType = 0;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
        g_commandNames[c.m_commandHash] = name;
    }

    std::string commandName(const SentCommand &c)
    {
        std::map<uint32_t, std::string>::const_iterator it = g_commandNames.find(c.hash);
        return it == g_commandNames.end() ? "?" : it->second;
    }

    // ---- recording receivers ----------------------------------------------------------------------------------------------------------------------------------
    struct SystemMessages
    {
        std::vector<std::string> texts;
        void onReceived(const CuiSystemMessageManager::Messages::Received::Payload &data) { texts.push_back(N(data.translated)); }
    };

    struct Counters
    {
        Counters() : pools(0), emptyCompleted(0), lastEmpty(false) {}
        int pools, emptyCompleted;
        bool lastEmpty;
        void onPools(const int &) { ++pools; }
        void onEmpty(const bool &success) { ++emptyCompleted; lastEmpty = success; }
    };

    // ---- the harvester world ----------------------------------------------------------------------------------------------------------------------------------
    struct World
    {
        World() : scene("w9_11"), harvester(nullptr), template_(nullptr)
        {
            player.setNetworkId(NetworkId(4242));
            scene.setPlayer(&player);
            Game::setScene(&scene);
        }
        ~World()
        {
            Game::setScene(nullptr);
        }

        InstallationObject *makeHarvester(int64_t id)
        {
            template_ = new ClientInstallationObjectTemplate("object/installation/test/shared_unit.iff");
            harvester = new InstallationObject(template_);
            harvester->setNetworkId(NetworkId(id));
            return harvester;
        }
        ClientInstallationSynchronizedUi *ui() { return harvester ? dynamic_cast<ClientInstallationSynchronizedUi *>(harvester->getClientSynchronizedUi()) : nullptr; }
        void feed(const Package &p)
        {
            const std::vector<uint8_t> bytes = makeBaseline(p);
            Archive::ByteStream package(bytes.data(), bytes.size());
            harvester->applyBaselines(ClientObject::PI_ui, package);
        }

        NetworkScene scene;
        Object player;
        InstallationObject *harvester;
        ClientInstallationObjectTemplate *template_;
    };

    // ---- 1. CuiSurveyManager ---------------------------------------------------------------------------------------------------------------------------------
    void testSurveyManager()
    {
        std::printf("-- CuiSurveyManager: install, doSurvey, doGetSample, setDefaultResourceForTool, getDefaultResourceForTool\n");
        RecordingQueueHost host;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&host);
        ClientCommandQueue::install();
        CuiSystemMessageManager::install();
        SystemMessages messages;
        MessageDispatch::Callback callback;
        callback.connect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));

        CuiSurveyManager::install();
        CHECK(CuiSurveyManager::getCurrentTool() == NetworkId::cms_invalid);
        CHECK_EQ(CuiSurveyManager::getToolCount(), static_cast<size_t>(0));

        // no tool: the notool message and no command
        CuiSurveyManager::doSurvey();
        CuiSurveyManager::doGetSample();
        CHECK_EQ(messages.texts.size(), static_cast<size_t>(2));
        CHECK(messages.texts[0] == N(StringId("ui", "survey_notool").localize()));
        CHECK(messages.texts[1] == messages.texts[0]);
        CHECK(host.sent.empty());

        // a tool without a remembered resource: the noresource message
        CuiSurveyManager::setCurrentTool(NetworkId(77));
        CHECK(CuiSurveyManager::getCurrentTool() == NetworkId(77));
        CuiSurveyManager::doSurvey();
        CuiSurveyManager::doGetSample();
        CHECK_EQ(messages.texts.size(), static_cast<size_t>(4));
        CHECK(messages.texts[2] == N(StringId("ui", "survey_noresource").localize()));
        CHECK(messages.texts[3] == messages.texts[2]);
        CHECK(host.sent.empty());

        // the remembered resource per tool
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(77), W("Iron"));
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(78), W("Copper"));
        CHECK_EQ(CuiSurveyManager::getToolCount(), static_cast<size_t>(2));
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(77)) == W("Iron"));
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(78)) == W("Copper"));
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(79)).empty());
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(77), W("Steel"));      // operator[] assigns
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(77)) == W("Steel"));
        CHECK_EQ(CuiSurveyManager::getToolCount(), static_cast<size_t>(2));

        // the two requests: the command of the tool with the resource as the parameter
        registerCommand("requestSurvey");
        registerCommand("requestCoreSample");
        CuiSurveyManager::doSurvey();
        CuiSurveyManager::doGetSample();
        CHECK_EQ(host.sent.size(), static_cast<size_t>(2));
        CHECK(commandName(host.sent[0]) == "requestSurvey" && host.sent[0].target == 77 && host.sent[0].params == "Steel");
        CHECK(commandName(host.sent[1]) == "requestCoreSample" && host.sent[1].target == 77 && host.sent[1].params == "Steel");
        CHECK_EQ(messages.texts.size(), static_cast<size_t>(4));

        // install and remove forget everything
        CuiSurveyManager::remove();
        CHECK(CuiSurveyManager::getCurrentTool() == NetworkId::cms_invalid);
        CHECK_EQ(CuiSurveyManager::getToolCount(), static_cast<size_t>(0));
        CuiSurveyManager::setCurrentTool(NetworkId(5));
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(5), W("x"));
        CuiSurveyManager::install();
        CHECK(CuiSurveyManager::getCurrentTool() == NetworkId::cms_invalid);
        CHECK_EQ(CuiSurveyManager::getToolCount(), static_cast<size_t>(0));

        CuiSystemMessageManager::remove();
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(nullptr);
    }

    // ---- 2. CuiResourceManager -------------------------------------------------------------------------------------------------------------------------------
    void testResourceManager()
    {
        std::printf("-- CuiResourceManager: harvester state, pool data, emptyHopper, dumpAll, generic response\n");
        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        RecordingResourceHost resourceHost;
        SwgCuiResourceHost::setHost(&resourceHost);
        registerCommand("harvesterDiscardHopper");
        registerCommand("synchronizedUiListen");
        registerCommand("synchronizedUiStopListening");
        registerCommand("harvesterGetResourceData");

        World world;
        InstallationObject *harvester = world.makeHarvester(9001);
        CuiResourceManager::resetForTests();
        CuiResourceManager::install();
        CHECK(CuiResourceManager::isInstalled());
        CHECK(!CuiResourceManager::getHarvesterId().isValid());
        CHECK(CuiResourceManager::getHarvester() == nullptr);
        CHECK(CuiResourceManager::getSynchronized() == nullptr);

        Counters counters;
        MessageDispatch::Callback callback;
        callback.connect(counters, &Counters::onPools, static_cast<CuiResourceManager::Messages::PoolsChanged *>(nullptr));
        callback.connect(counters, &Counters::onEmpty, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));

        // the harvester by id
        CuiResourceManager::setHarvester(NetworkId(9001));
        CHECK_EQ(CuiResourceManager::getHarvesterId().getValue(), static_cast<NetworkId::NetworkIdType>(9001));
        CHECK(CuiResourceManager::getHarvester() == harvester);
        CHECK(CuiResourceManager::getHarvesterInstallation() == harvester);
        CHECK(CuiResourceManager::getSynchronized() == world.ui());
        CHECK(world.ui() != nullptr);

        // the requests that go through the harvester object
        CuiResourceManager::startListening();
        CuiResourceManager::requestResourceData();
        CuiResourceManager::stopListening();
        CHECK_EQ(queue.sent.size(), static_cast<size_t>(3));
        CHECK(commandName(queue.sent[0]) == "synchronizedUiListen" && queue.sent[0].target == 9001);
        CHECK(commandName(queue.sent[1]) == "harvesterGetResourceData" && queue.sent[1].target == 9001);
        CHECK(commandName(queue.sent[2]) == "synchronizedUiStopListening" && queue.sent[2].target == 9001);
        queue.sent.clear();

        // the resource pool data of another harvester is ignored
        HarvesterResourceDataData data;
        data.harvester = 9002;
        HarvesterResourceDataData::Resource r1;
        r1.resourceId = 2001; r1.name = "Bria Iron"; r1.resourceClass = "iron_bria"; r1.flag = 73;
        HarvesterResourceDataData::Resource r2;
        r2.resourceId = 2002; r2.name = "Duranium"; r2.resourceClass = "steel_duranium"; r2.flag = 100;
        data.resources.push_back(r1);
        data.resources.push_back(r2);
        CuiResourceManager::receiveResourcePoolData(data);
        CHECK(CuiResourceManager::findResourceInfo(NetworkId(2001)) == nullptr);
        CHECK_EQ(counters.pools, 0);

        // ours: the info map, the type manager and the PoolsChanged message
        data.harvester = 9001;
        CuiResourceManager::receiveResourcePoolData(data);
        CHECK_EQ(counters.pools, 1);
        const CuiResourceManager::ResourceInfo *info = CuiResourceManager::findResourceInfo(NetworkId(2001));
        CHECK(info != nullptr && info->name == W("Bria Iron") && info->efficiency == 73);
        info = CuiResourceManager::findResourceInfo(NetworkId(2002));
        CHECK(info != nullptr && info->name == W("Duranium") && info->efficiency == 100);
        CHECK(CuiResourceManager::findResourceInfo(NetworkId(2003)) == nullptr);
        CHECK(ResourceTypeManager::findTypeByName(W("Bria Iron")) == NetworkId(2001));
        std::string parent;
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(2002), parent) && parent == "steel_duranium");

        // the next data replaces the map
        HarvesterResourceDataData second;
        second.harvester = 9001;
        second.resources.push_back(r2);
        CuiResourceManager::receiveResourcePoolData(second);
        CHECK_EQ(counters.pools, 2);
        CHECK(CuiResourceManager::findResourceInfo(NetworkId(2001)) == nullptr);
        CHECK(CuiResourceManager::findResourceInfo(NetworkId(2002)) != nullptr);

        // retrieving: unconfirmed and not discarded -> sent at once with the sequence counter (0), the waiting box is not shown without the message box page, the completion
        // message announces the request
        CuiResourceManager::emptyHopper(NetworkId(2002), 250, false, false);
        CHECK_EQ(resourceHost.sends.size(), static_cast<size_t>(1));
        CHECK(resourceHost.sends[0].player == 4242 && resourceHost.sends[0].harvester == 9001 && resourceHost.sends[0].resource == 2002);
        CHECK(resourceHost.sends[0].amount == 250 && !resourceHost.sends[0].discard && resourceHost.sends[0].sequence == 1);        // the request cancel advanced the counter before the message was made
        CHECK_EQ(counters.emptyCompleted, 1);
        CHECK(counters.lastEmpty);
        CHECK(!CuiResourceManager::hasWaitingBox());

        // discarding asks first: the confirmation box (needs the page) is not created, nothing is sent
        CuiResourceManager::emptyHopper(NetworkId(2002), 40, true, false);
        CHECK_EQ(resourceHost.sends.size(), static_cast<size_t>(1));
        CHECK(!CuiResourceManager::hasConfirmBox());
        // confirmed: sent with the discard flag
        CuiResourceManager::emptyHopper(NetworkId(2002), 40, true, true);
        CHECK_EQ(resourceHost.sends.size(), static_cast<size_t>(2));
        CHECK(resourceHost.sends[1].discard && resourceHost.sends[1].amount == 40);
        CHECK_EQ(counters.emptyCompleted, 2);

        // a player without a controller sends nothing and announces nothing
        resourceHost.controller = false;
        CuiResourceManager::emptyHopper(NetworkId(2002), 5, false, true);
        CHECK_EQ(resourceHost.sends.size(), static_cast<size_t>(2));
        CHECK_EQ(counters.emptyCompleted, 2);
        resourceHost.controller = true;

        // the server's answer: a stale sequence is a warning and ignored, the current one completes the request
        GenericResponseData response;
        response.request = 0xED;
        response.success = 1;
        response.sequence = 9;
        FoundationDebug::resetWarningCount();
        CuiResourceManager::receiveGenericResponse(response);
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CHECK_EQ(counters.emptyCompleted, 2);
        response.sequence = CuiResourceManager::getEmptyHopperSequence();
        CuiResourceManager::receiveGenericResponse(response);
        CHECK_EQ(counters.emptyCompleted, 3);
        CHECK(counters.lastEmpty);
        response.success = 0;
        response.sequence = CuiResourceManager::getEmptyHopperSequence();        // cancelling the waiting box advanced the sequence
        CuiResourceManager::receiveGenericResponse(response);
        CHECK_EQ(counters.emptyCompleted, 4);
        CHECK(!counters.lastEmpty);
        response.request = 0x10D;                                              // another request: nothing
        CuiResourceManager::receiveGenericResponse(response);
        CHECK_EQ(counters.emptyCompleted, 4);

        // dump all: the discard command of the harvester
        CuiResourceManager::dumpAll();
        CHECK_EQ(queue.sent.size(), static_cast<size_t>(1));
        CHECK(commandName(queue.sent[0]) == "harvesterDiscardHopper" && queue.sent[0].target == 9001 && queue.sent[0].params.empty());

        // setting no harvester forgets the pool info
        CuiResourceManager::setHarvester(static_cast<ClientObject *>(nullptr));
        CHECK(!CuiResourceManager::getHarvesterId().isValid());
        CHECK(CuiResourceManager::findResourceInfo(NetworkId(2002)) == nullptr);

        callback.disconnect(counters, &Counters::onPools, static_cast<CuiResourceManager::Messages::PoolsChanged *>(nullptr));
        callback.disconnect(counters, &Counters::onEmpty, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));
        CuiResourceManager::remove();
        CuiResourceManager::resetForTests();
        SwgCuiResourceHost::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(nullptr);
        delete harvester;
    }

    // ---- 3. the survey geometry ------------------------------------------------------------------------------------------------------------------------------
    NetSurveyDataItem item(float x, float z, float efficiency)
    {
        NetSurveyDataItem d;
        d.x = x;
        d.y = 0.0f;
        d.z = z;
        d.efficiency = efficiency;
        return d;
    }

    void testSurveyGeometry()
    {
        std::printf("-- the survey geometry: getRange, getDataCenterPoint, getDataEfficiencyRange\n");
        std::vector<NetSurveyDataItem> data;
        data.push_back(item(100.0f, 200.0f, 0.25f));
        data.push_back(item(-40.5f, 260.75f, 0.9f));
        data.push_back(item(160.25f, 190.0f, 0.05f));
        data.push_back(item(10.0f, 205.0f, 0.5f));

        // x spans -40.5 .. 160.25 = 200.75 -> 200; z spans 190 .. 260.75 = 70.75 -> 70: the larger, truncated
        CHECK_EQ(SwgCuiSurvey::getRange(data), 200);
        std::vector<NetSurveyDataItem> tall;
        tall.push_back(item(0.0f, 0.0f, 0.1f));
        tall.push_back(item(10.9f, 33.99f, 0.2f));
        CHECK_EQ(SwgCuiSurvey::getRange(tall), 33);                                   // 10.9 -> 10 against 33.99 -> 33
        std::vector<NetSurveyDataItem> single(1, item(5.0f, 5.0f, 0.3f));
        CHECK_EQ(SwgCuiSurvey::getRange(single), 0);

        // the centre: the mean of x and z, y is zero
        const Vector centre = SwgCuiSurvey::getDataCenterPoint(data);
        CHECK(std::fabs(centre.x - 57.4375f) < 1e-3f);
        CHECK(std::fabs(centre.z - 213.9375f) < 1e-3f);                                // (200 + 260.75 + 190 + 205) / 4
        CHECK_EQ(centre.y, 0.0f);

        // the efficiency range
        const std::pair<float, float> range = SwgCuiSurvey::getDataEfficiencyRange(data);
        CHECK_EQ(range.first, 0.05f);
        CHECK_EQ(range.second, 0.9f);
    }

    // ---- 4. the survey window --------------------------------------------------------------------------------------------------------------------------------
    int g_radarCalls = 0;
    float g_radarRange = 0.0f;
    Vector g_radarCenter;
    bool g_radarForce = false;

    void testSurveyWindow()
    {
        std::printf("-- SwgCuiSurvey: constructor, setSurveyData, addSurveyIcon, setResourceData, buttons, updateMap\n");
        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        registerCommand("requestSurvey");
        registerCommand("requestCoreSample");
        CuiSurveyManager::install();
        World world;
        UIPage *page = loadPage(kSurveyDoc, "s");
        CHECK(page != nullptr);
        if (!page)
            return;
        equipTextboxes(*page);
        SwgCuiSurvey *survey = new SwgCuiSurvey(*page);
        survey->fetch();

        CHECK(survey->isCloseable() && survey->isCloseDeactivates() && !survey->isIconifiable());
        CHECK(survey->isUpdating());
        CHECK_EQ(survey->getMapWidth(), 200);
        CHECK_EQ(survey->getMapHeight(), 100);
        CHECK(survey->getGroundMap() != nullptr && !survey->getGroundMap()->getClipToCircle());
        CHECK(!survey->hasSurvey());
        CHECK(survey->getRangeText()->GetText().empty());
        CHECK(static_cast<TestTree *>(survey->getResourceTree())->clears == 1);       // the tree is emptied

        // setSurveyData: range 200, scaled by 1.333333 and truncated; icons for the points above 0.1
        std::vector<NetSurveyDataItem> data;
        data.push_back(item(100.0f, 200.0f, 0.25f));
        data.push_back(item(-40.5f, 260.75f, 0.9f));
        data.push_back(item(160.25f, 190.0f, 0.05f));
        data.push_back(item(10.0f, 205.0f, 0.5f));
        const SurveyMessage message(data);
        survey->setSurveyData(message);
        CHECK(survey->hasSurvey());
        CHECK(survey->isMapDirty());
        CHECK_EQ(survey->getRangeMeters(), 266);                                       // (int)(200 * 1.333333f) = 266 (266.66)
        CHECK(N(survey->getRangeText()->GetText()) == "200m");
        CHECK(std::fabs(survey->getSurveyLocation().x - 57.4375f) < 1e-3f);
        CHECK_EQ(survey->getMinEfficiency(), 0.05f);
        CHECK_EQ(survey->getMaxEfficiency(), 0.9f);
        CHECK_EQ(survey->getIcons().size(), static_cast<size_t>(3));                  // 0.05 is not above the threshold 0.1
        // the label of the icon of the 0.9 point: floor(0.9 * 100) = 90 -> "90%"; of the 0.25 point "25%"
        UIText *label0 = dynamic_cast<UIText *>(survey->getIcons()[0]->GetChild("text"));
        UIText *label1 = dynamic_cast<UIText *>(survey->getIcons()[1]->GetChild("text"));
        CHECK(label0 && N(label0->GetText()) == "25%");
        CHECK(label1 && N(label1->GetText()) == "90%");
        CHECK(survey->getIcons()[0]->IsVisible());

        // the map point of the survey centre is the middle of the map
        const UIPoint middle = survey->convertMapSpacePointToUIPoint(survey->getSurveyLocation());
        CHECK_EQ(middle.x, 100);
        CHECK_EQ(middle.y, 50);
        // and back
        const Vector back = survey->convertUIPointToMapSpace(UIPoint(100, 50));
        CHECK(std::fabs(back.x - survey->getSurveyLocation().x) < 0.05f && std::fabs(back.z - survey->getSurveyLocation().z) < 0.05f);

        // a survey with no point above the threshold says so
        CuiSystemMessageManager::install();
        SystemMessages messages;
        MessageDispatch::Callback callback;
        callback.connect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        std::vector<NetSurveyDataItem> faint;
        faint.push_back(item(1.0f, 1.0f, 0.05f));
        faint.push_back(item(9.0f, 9.0f, 0.1f));                                       // 0.1 is not above the threshold either
        survey->setSurveyData(SurveyMessage(faint));
        CHECK_EQ(messages.texts.size(), static_cast<size_t>(1));
        CHECK(messages.texts[0] == N(CuiStringIdsDialogs::survey_nothingfound().localize()));
        CHECK(survey->getIcons().empty());

        // the buttons: no resource chosen -> an info box (not shown without the page), no command
        survey->OnButtonPressed(survey->getSurveyButton());
        survey->OnButtonPressed(survey->getGetSampleButton());
        CHECK(queue.sent.empty());

        // the resource list: the tree is built (the resource names under the classes of the type manager, which has none here), the remembered resource of the tool is selected
        CuiSurveyManager::setDefaultResourceForTool(NetworkId(555), W("Iron"));
        std::vector<NetResourceListDataItem> list;
        NetResourceListDataItem a;
        a.resourceName = "Bria Iron"; a.resourceId = 6001; a.parentClassName = "iron_bria";
        NetResourceListDataItem b;
        b.resourceName = "Iron"; b.resourceId = 6002; b.parentClassName = "iron_kamin";
        list.push_back(a);
        list.push_back(b);
        TestTree *tree = static_cast<TestTree *>(survey->getResourceTree());
        UIDataSourceContainer *container = new UIDataSourceContainer;
        container->Attach(nullptr);
        tree->container = container;
        survey->setResourceData(ResourceListForSurveyMessage(list, "mineral", 555));
        CHECK(N(survey->getResourceTypeText()->GetText()) == "mineral");
        CHECK(survey->getSurveyTool() == NetworkId(555));
        CHECK(CuiSurveyManager::getCurrentTool() == NetworkId(555));
        CHECK_EQ(survey->getNumResources(), 2);
        CHECK(survey->getResourceAtPosition(0) == NetworkId(6001) && survey->getResourceAtPosition(1) == NetworkId(6002));
        CHECK(tree->expanded);
        std::vector<const UIDataSourceContainer *> rows;
        TestTree::flatten(tree->container, rows);
        CHECK_EQ(rows.size(), static_cast<size_t>(2));                                 // one node per resource (the classes are unknown here)
        CHECK(rows.size() == 2 && rows[0]->GetName() == "Bria Iron" && rows[1]->GetName() == "Iron");
        // the remembered resource "Iron" was selected and scrolled to (row 1)
        CHECK_EQ(tree->selected, 1);
        CHECK_EQ(tree->scrolledTo, 1);
        CHECK(survey->getResourceName() == W("Iron"));

        // the selection chose "Iron": both buttons send their command for the tool 555 with the resource name, the survey one first forgets the icons
        survey->OnButtonPressed(survey->getSurveyButton());
        survey->OnButtonPressed(survey->getGetSampleButton());
        CHECK_EQ(queue.sent.size(), static_cast<size_t>(2));
        CHECK(commandName(queue.sent[0]) == "requestSurvey" && queue.sent[0].target == 555 && queue.sent[0].params == "Iron");
        CHECK(commandName(queue.sent[1]) == "requestCoreSample" && queue.sent[1].target == 555 && queue.sent[1].params == "Iron");
        CHECK(survey->getIcons().empty());
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(555)) == W("Iron"));

        // a selection in the tree: the row's name becomes the tool's resource
        tree->selected = 0;
        survey->OnGenericSelectionChanged(tree);
        CHECK(survey->getResourceName() == W("Bria Iron"));
        CHECK(CuiSurveyManager::getDefaultResourceForTool(NetworkId(555)) == W("Bria Iron"));

        // a double click in the tree presses the survey button
        queue.sent.clear();
        survey->getSurveyButton()->AddCallback(static_cast<UIEventCallback *>(survey));       // performActivate does this
        UIMessage doubleClick;
        doubleClick.Type = UIMessage::LeftMouseDoubleClick;
        CHECK(survey->OnMessage(tree, doubleClick));
        CHECK_EQ(queue.sent.size(), static_cast<size_t>(1));
        CHECK(commandName(queue.sent[0]) == "requestSurvey" && queue.sent[0].params == "Bria Iron");
        CHECK(survey->OnMessage(survey->getSurveyButton(), doubleClick));              // another widget: nothing more
        CHECK_EQ(queue.sent.size(), static_cast<size_t>(1));
        survey->getSurveyButton()->RemoveCallback(static_cast<UIEventCallback *>(survey));

        // updateMap: the dirty map asks the radar for the survey area once, then it is clean
        CuiWidgetGroundRadarHost::reset();
        CuiWidgetGroundRadarHost::services().generateRadarMap = [](ClientProceduralTerrainAppearance &, const Vector &center, float radius, int, CuiWidgetGroundRadarHost::RadarMapResult &,
                                                                   bool, const float *, bool) { ++g_radarCalls; g_radarCenter = center; g_radarRange = radius; };
        survey->setSurveyData(message);
        CHECK(survey->isMapDirty());
        survey->updateMap(nullptr);
        CHECK(!survey->isMapDirty());
        survey->updateMap(nullptr);                                                     // clean: nothing
        CuiWidgetGroundRadarHost::reset();
        callback.disconnect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        CuiSystemMessageManager::remove();
        survey->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        container->Detach(nullptr);
        CuiSurveyManager::remove();
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(nullptr);
    }
    void testQuantity()
    {
        std::printf("-- SwgCuiResourceExtraction_Quantity: constructor, setInfo, slider / textbox, onEmptyCompleted, Notify\n");
        UIPage *page = loadPage(kQuantityDoc, "q");
        CHECK(page != nullptr);
        if (!page)
            return;
        equipTextboxes(*page);
        SwgCuiResourceExtraction_Quantity *q = new SwgCuiResourceExtraction_Quantity(*page);
        q->fetch();
        CuiResourceManager::resetForTests();

        q->setInfo(NetworkId(7001), 12.9f, true);                                      // the slider takes the whole number below the amount
        CHECK(q->getResource() == NetworkId(7001) && q->getDiscard() && q->getAmount() == 12.9f);
        CHECK_EQ(q->getSlider()->GetUpperLimit(), 12);
        CHECK_EQ(q->getSlider()->GetValue(), 12);
        CHECK(N(q->getTextbox()->GetText()) == "12");
        CHECK(q->getTextDiscard()->IsVisible() && !q->getTextRetrieval()->IsVisible());
        q->setInfo(NetworkId(7001), 3.0f, false);
        CHECK_EQ(q->getSlider()->GetUpperLimit(), 3);
        CHECK(!q->getTextDiscard()->IsVisible() && q->getTextRetrieval()->IsVisible());

        q->getSlider()->SetValue(2, false);
        q->OnSliderbarChanged(q->getSlider());                                         // the slider writes the text box
        CHECK(N(q->getTextbox()->GetText()) == "2");
        q->OnSliderbarChanged(q->getTextbox());                                        // another widget: nothing
        q->getTextbox()->SetText(W("1"));
        q->OnTextboxChanged(q->getTextbox());                                          // the text box moves the slider
        CHECK_EQ(q->getSlider()->GetValue(), 1);

        // the empty-completed message closes the page on the next frame
        CHECK(!q->getCloseNextFrame());
        const bool ok = true;
        q->onEmptyCompleted(ok);
        CHECK(q->getCloseNextFrame());
        q->Notify(nullptr, nullptr, UINotification::Code());
        CHECK(!q->getCloseNextFrame());

        q->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testTableModelStatics()
    {
        std::printf("-- the table models: column kinds, cell types of the static column descriptions\n");
        typedef SwgCuiResourceExtraction_Hopper::TableModel H;
        typedef SwgCuiResourceExtraction_SetResource::TableModel S;
        CHECK_EQ(H::getColumnKind(0, 0), 1);
        CHECK_EQ(H::getColumnKind(0, 1), 2);
        CHECK_EQ(H::getColumnKind(0, 2), 3);
        CHECK_EQ(H::getColumnKind(0, 3), 0);
        CHECK_EQ(H::getColumnKind(1, 0), 0);
        CHECK(H::getCellTypeOfKind(H::K_icon) == UITableTypes::CT_widget);
        CHECK(H::getCellTypeOfKind(H::K_name) == UITableTypes::CT_text);
        CHECK(H::getCellTypeOfKind(H::K_amount) == UITableTypes::CT_integer);
        CHECK(H::getCellTypeOfKind(0) == UITableTypes::CT_none);
        CHECK_EQ(S::getColumnKind(0, 0), 1);
        CHECK_EQ(S::getColumnKind(0, 1), 2);
        CHECK_EQ(S::getColumnKind(0, 2), 3);
        CHECK_EQ(S::getColumnKind(0, -1), 0);
        CHECK_EQ(S::getColumnKind(2, 1), 0);
        CHECK(S::getCellTypeOfKind(S::K_icon) == UITableTypes::CT_widget);
        CHECK(S::getCellTypeOfKind(S::K_name) == UITableTypes::CT_text);
        CHECK(S::getCellTypeOfKind(S::K_efficiency) == UITableTypes::CT_integer);
    }

    void testPages()
    {
        std::printf("-- the harvester pages: constructors, table models, bar and percent expressions\n");
        CuiResourceManager::resetForTests();

        UIPage *hp = loadPage(kHopperDoc, "h");
        CHECK(hp != nullptr);
        if (hp)
        {
            equipTextboxes(*hp);
            SwgCuiResourceExtraction_Hopper *hopper = new SwgCuiResourceExtraction_Hopper(*hp);
            hopper->fetch();
            CHECK(hopper->getButtonOk() && hopper->getButtonDiscard() && hopper->getButtonRetrieve() && hopper->getButtonDumpAll());
            CHECK(hopper->getHopperTable() != nullptr && hopper->getTableModel() != nullptr);
            CHECK_EQ(hopper->getNumResources(), 0);
            CHECK(hopper->getResourceAtPosition(0) == NetworkId::cms_invalid);
            CHECK(hopper->getHopperSizeForResource(NetworkId(5)) == 0.0f);
            CHECK_EQ(hopper->getTableModel()->GetColumnCount(), 3);
            CHECK_EQ(hopper->getTableModel()->GetRowCount(), 0);
            hopper->getTableModel()->setMode(1);
            CHECK_EQ(hopper->getTableModel()->GetColumnCount(), 0);
            hopper->getTableModel()->setMode(0);
            hopper->release();
        }

        UIPage *sp = loadPage(kSetResourceDoc, "s");
        CHECK(sp != nullptr);
        if (sp)
        {
            SwgCuiResourceExtraction_SetResource *setResource = new SwgCuiResourceExtraction_SetResource(*sp);
            setResource->fetch();
            CHECK_EQ(setResource->getNumResources(), 0);
            CHECK(setResource->getResourceAtPosition(0) == NetworkId::cms_invalid);
            CHECK_EQ(setResource->getEfficiencyAtPosition(0), 0);
            setResource->clearResources();
            setResource->release();
        }

        UIPage *ep = loadPage(kExtractionDoc, "e");
        CHECK(ep != nullptr);
        if (ep)
        {
            SwgCuiResourceExtraction *extraction = new SwgCuiResourceExtraction(*ep);
            extraction->fetch();
            CHECK(extraction->getButtonTurnOn() && extraction->getButtonTurnOff() && extraction->getButtonChangeResource() && extraction->getButtonManageHopper());
            CHECK(extraction->getCurrentResourceBar() && extraction->getCurrentResourceBarBack() && extraction->getCurrentResourceIcon());
            CHECK(extraction->getDamagePie() && extraction->getHopperPie());
            // the viewer of the resource icon was configured through its face
            TestViewer *viewer = dynamic_cast<TestViewer *>(extraction->getCurrentResourceIcon());
            CHECK(viewer && viewer->called("rotate:0") && viewer->called("lookAtCenter:1") && viewer->called("dragYaw:0") && viewer->called("paused:0"));
            CHECK(viewer && viewer->called("forceTarget:1") && viewer->called("zoomOutOnly:1") && viewer->called("transformToObj:1"));
            // no synchronized ui: the bar is left alone
            extraction->updateCurrentResourceBar();
            CHECK_EQ(extraction->getCurrentResourceBar()->GetWidth(), 0);
            extraction->release();
        }
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testSetup()
    {
        std::printf("-- SwgCuiResourceSetup::installMediators: the four pages are registered (idempotent)\n");
        if (!CuiMediatorFactory::isInstalled())
            CuiMediatorFactory::install();
        SwgCuiResourceSetup::installMediators();
        SwgCuiResourceSetup::installMediators();
        CHECK(CuiMediatorFactory::findConstructor(SwgCuiResourceSetup::MediatorNames::ResourceExtraction) != nullptr);
        CHECK(CuiMediatorFactory::findConstructor(SwgCuiResourceSetup::MediatorNames::Hopper) != nullptr);
        CHECK(CuiMediatorFactory::findConstructor(SwgCuiResourceSetup::MediatorNames::Quantity) != nullptr);
        CHECK(CuiMediatorFactory::findConstructor(SwgCuiResourceSetup::MediatorNames::SetResource) != nullptr);
        CHECK(std::string(SwgCuiResourceSetup::MediatorNames::Hopper) == "WS_ResourceExtraction_Hopper");
        CHECK(CuiMediatorFactory::findConstructor("WS_NoSuchResourcePage") == nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    {   // the retail client runs the x87 in 24 bit precision (FloatingPointUnit::setPrecision); the expressions model it through X87::Rounder
        unsigned int cw = 0;
        swgTestControlfp(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();                                                    // Game::setScene hands the brightness / contrast / gamma to Graphics
    installLocalization();
    ClientObjectExternals::resetHooks();
    installIdHooks();
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    StructureInstall::installStructures();
    CommandTable::clear();
    struct TestUniverse : public Universe
    {
        virtual void resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &) {}
        virtual ResourceClassObject *makeResourceClassObject() { return new ResourceClassObject; }
    };
    Universe::installDerived(new TestUniverse);                                    // no class tree loaded: every class name is unknown

    testSurveyManager();
    testResourceManager();
    testSurveyGeometry();
    testSurveyWindow();
    testQuantity();
    testTableModelStatics();
    testPages();
    testSetup();

    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
