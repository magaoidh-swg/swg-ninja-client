// w9_18_bindings_unit_test.cpp -- CuiServiceBindings: the production Host of CustomerServiceManager and the CuiManagerManager steps.  Expectations are derived by hand.
#include "TestSupport.h"

#include "ApplicationVersion.h"
#include "ConfigFile.h"
#include "CuiChatSystemHost.h"
#include "CuiKnowledgeBaseManager.h"
#include "CuiManagerManager.h"
#include "CuiManagersHost.h"
#include "CuiServiceBindings.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "Game.h"
#include "GameNetwork.h"
#include "NetworkScene.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "StubGraphicsApi.h"
#include "Transform.h"
#include "UIManager.h"

#include <cmath>
#include <cstdio>

using namespace CsTest;
typedef CustomerServiceManager CSM;

namespace
{
    // what the production Host reaches through CuiManagersHost / CuiChatSystemHost
    struct World : public CuiManagersHost, public CuiChatSystemHost
    {
        World() : player(true), offline(false) {}
        bool player;
        bool offline;
        std::vector<std::string> sent;
        std::vector<std::pair<uint32_t, std::string> > commands;
        std::vector<Unicode::String> printed;

        bool hasPlayer() override { return player; }
        bool isOfflineMode() override { return offline; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool) override { sent.push_back(message.getCmdName()); }
        uint32_t enqueueCommand(uint32_t hash, const NetworkId &, const Unicode::String &params) override
        {
            commands.push_back(std::make_pair(hash, N(params)));
            return 1;
        }
        void printToChat(const Unicode::String &text) override { printed.push_back(text); }
    };

    bool isNear(float a, float b) { return std::fabs(a - b) < 1e-4f; }

    void testHostForwarding()
    {
        std::printf("-- the production Host forwards to the real libraries\n");
        World world;
        CuiManagersHost::setHost(&world);
        CuiChatSystemHost::setHost(&world);
        CSM::Host &host = CuiServiceBindings::getProductionHost();

        CS_CHECK(host.hasPlayer() && !host.getSinglePlayer(), "hasPlayer / getSinglePlayer ask CuiManagersHost");
        world.player = false;
        world.offline = true;
        CS_CHECK(!host.hasPlayer() && host.getSinglePlayer(), "... and follow it");
        world.player = true;
        world.offline = false;

        host.sendNetworkMessage(NewTicketActivityMessage(0), true);
        CS_CHECK(world.sent.size() == 1 && world.sent[0] == "NewTicketActivityMessage", "sendNetworkMessage -> GameNetwork::send");
        host.enqueueCommand(0x1234abcd, NetworkId(), W("target"));
        CS_CHECK(world.commands.size() == 1 && world.commands[0].first == 0x1234abcd && world.commands[0].second == "target", "enqueueCommand -> ClientCommandQueue");
        host.sendPrelocalizedChat(W("a line"));
        CS_CHECK(world.printed.size() == 1 && world.printed[0] == W("a line"), "sendPrelocalizedChat -> the chat window line");

        UIManager::gUIManager().SetLocale("xx");
        CS_CHECK(host.getLocaleString() == "xx", "getLocaleString -> UIManager::GetLocale");
        UIManager::gUIManager().SetLocale("en");

        // the text of a StringId with variables
        CuiStringVariablesData data;
        data.digit_i = 12;
        Unicode::String direct;
        CuiStringVariablesManager::process(StringId("ui_serv", "create_ticket_success"), data, direct);
        CS_CHECK(host.process(StringId("ui_serv", "create_ticket_success"), data) == direct, "process -> CuiStringVariablesManager::process");

        // persistent mail: CuiPersistentMessageManager::sendMessage sends one message through the network
        world.sent.clear();
        host.sendPersistentMessage("alice", W("subject"), W("body"), Unicode::String());
        CS_CHECK(world.sent.size() == 1, "sendPersistentMessage -> CuiPersistentMessageManager::sendMessage");

        // no player in the scene
        CS_CHECK(!Game::getPlayer(), "(no scene)");
        Unicode::String name;
        CS_CHECK(!host.getClientPlayerName(name), "getClientPlayerName without a player");
        CSM::PlayerInformation info;
        CS_CHECK(!host.getPlayerInformation(info) && !info.present, "getPlayerInformation without a player");

        CuiManagersHost::setHost(nullptr);
        CuiChatSystemHost::setHost(nullptr);
    }

    void testConfig()
    {
        std::printf("-- ConfigFile::getKeyInt\n");
        CSM::Host &host = CuiServiceBindings::getProductionHost();
        CuiServiceBindings::setConfigFile(nullptr);
        CS_CHECK(host.getConfigKeyInt("ClientGame", "maximumNumberOfCustomerServiceTicketsAllowed", 1) == 1 && host.getConfigKeyInt("A", "b", 77) == 77, "without a config: the default");
        ConfigFile config;
        config.loadString("[ClientGame]\n\tmaximumNumberOfCustomerServiceTicketsAllowed=5\n\tmaximumNumberOfCustomerServiceTicketsAllowed=6\n", ".", "<test>");
        CuiServiceBindings::setConfigFile(&config);
        CS_CHECK(host.getConfigKeyInt("ClientGame", "maximumNumberOfCustomerServiceTicketsAllowed", 1) == 6, "the last definition of the key wins");
        CS_CHECK(host.getConfigKeyInt("ClientGame", "missing", 9) == 9, "a missing key: the default");

        // CustomerServiceManager::install reads it
        CSM::resetForTest();
        CuiServiceBindings::installCustomerServiceManager();
        CS_CHECK(CSM::isInstalled() && CSM::getHost() == &host && CSM::getMaximumNumberOfCustomerServiceTicketsAllowed() == 6, "installCustomerServiceManager: host bound, install reads the config");
        CuiServiceBindings::installCustomerServiceManager();           // idempotent
        CS_CHECK(CSM::isInstalled(), "installing twice is harmless");
        CSM::remove();
        CSM::setHost(nullptr);
        CuiServiceBindings::setConfigFile(nullptr);
    }

    void testAlter()
    {
        std::printf("-- alterCustomerServiceManager\n");
        World world;
        CuiManagersHost::setHost(&world);
        CSM::resetForTest();
        CuiServiceBindings::alterCustomerServiceManager(1.0f);        // not installed: nothing
        CS_CHECK(world.sent.empty(), "not installed: nothing happens");
        CuiServiceBindings::installCustomerServiceManager();
        CSM::gameStart();
        CuiServiceBindings::alterCustomerServiceManager(1.0f);        // player, not offline, not connected, timer < 0: the connect request
        CS_CHECK(world.sent.size() == 1 && world.sent[0] == "ConnectPlayerMessage", "installed, a player and no connection: ConnectPlayerMessage");
        world.sent.clear();
        CuiServiceBindings::alterCustomerServiceManager(1.0f);
        CS_CHECK(world.sent.empty(), "the request timer holds the next request back");
        CSM::remove();
        CSM::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
    }

    void testSteps()
    {
        std::printf("-- the CuiManagerManager steps\n");
        CuiManagerManager::clearHandlers();
        CuiServiceBindings::bindManagerManagerSteps();
        // every other step does nothing; the four of the customer service code are the ones that run
        const std::vector<unsigned int> install = CuiManagerManager::steps(CuiManagerManager::Install);
        for (size_t i = 0; i < install.size(); ++i)
            if (install[i] != 0xa19480 && install[i] != 0xa110c0)
                CuiManagerManager::setHandler(CuiManagerManager::Install, install[i], [](const CuiManagerManager::StepArgs &) {});
        const std::vector<unsigned int> remove = CuiManagerManager::steps(CuiManagerManager::Remove);
        for (size_t i = 0; i < remove.size(); ++i)
            if (remove[i] != 0 && remove[i] != 0xa1a120 && remove[i] != 0xa11320)
                CuiManagerManager::setHandler(CuiManagerManager::Remove, remove[i], [](const CuiManagerManager::StepArgs &) {});

        MapProvider provider;
        IffSource::setProvider(&provider);
        CS_CHECK(!CuiCSManagerListener::isInstalled() && !CuiKnowledgeBaseManager::isInstalled(), "nothing installed yet");
        CuiManagerManager::install(nullptr);
        CS_CHECK(CuiCSManagerListener::isInstalled(), "install step installs the customer service listener");
        CS_CHECK(CuiKnowledgeBaseManager::isInstalled() && CuiKnowledgeBaseManager::getRoot() != nullptr, "install step installs the knowledge base manager");
        CS_CHECK(!CuiKnowledgeBaseManager::getFatalOnBadEntry(), "the option provider is ConfigClientUserInterface (false by default)");
        CuiManagerManager::remove();
        CS_CHECK(!CuiCSManagerListener::isInstalled(), "remove step removes the listener");
        CS_CHECK(!CuiKnowledgeBaseManager::isInstalled(), "remove step removes the knowledge base manager");
        IffSource::setProvider(nullptr);
        CuiManagerManager::clearHandlers();
    }

    void testPlayerInformation()
    {
        std::printf("-- getPlayerInformation with a player object in the scene\n");
        World world;
        CuiManagersHost::setHost(&world);
        NetworkScene scene("w9_18");
        Object player;
        player.setNetworkId(NetworkId(4242));
        Transform t;
        t.setPosition_p(Vector(10.5f, 20.25f, -30.75f));
        player.setTransform_o2p(t);
        scene.setPlayer(&player);
        Game::setScene(&scene);

        CSM::PlayerInformation info;
        CSM::Host &host = CuiServiceBindings::getProductionHost();
        CS_CHECK(host.getPlayerInformation(info) && info.present, "a player in the scene");
        CS_CHECK(isNear(info.worldPosition[0], 10.5f) && isNear(info.worldPosition[1], 20.25f) && isNear(info.worldPosition[2], -30.75f), "the world position is the player's transform");
        CS_CHECK(isNear(info.worldFrameK[0], 0.0f) && isNear(info.worldFrameK[1], 0.0f) && isNear(info.worldFrameK[2], 1.0f), "the identity frame K points along +z");
        CS_CHECK(!info.inCell && !info.hasTerrain, "no cell, no terrain");
        CS_CHECK(info.clusterName.empty() && !GameNetwork::isInstalled(), "without a game network the cluster name is empty");
        CS_CHECK(info.gameVersion == ApplicationVersion::getInternalVersion(), "the game version");
        CS_CHECK(info.gender == 3, "an object without a creature template: the unknown gender");
        CS_CHECK(!info.dateTime.empty(), "the date");

        // the text the manager makes of it
        CuiServiceBindings::bindCustomerServiceHost();
        const std::string text = CSM::getPlayerInformation();
        CSM::setHost(nullptr);
        CS_CHECK(text.find("World Location: ( 10.50,  20.25, -30.75) Heading:   0\n") == 0, "the first line of the ticket text");
        CS_CHECK(text.find("Cluster: ") != std::string::npos && text.find("Game Version: ") != std::string::npos && text.find("Date/Time: ") != std::string::npos, "the other lines");

        Game::setScene(nullptr);
        CuiManagersHost::setHost(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installFoundation();
    installLocalization();
    FoundationDebug::setReportSink([](int, const char *) {});
    // plain Objects (the player of the scene): the NetworkIdManager, AlterScheduler and world cell collaborators are not under test; Game::setScene hands the brightness /
    // contrast / gamma to Graphics
    Transform::install();
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    hooks.networkIdManagerAddObject = [](Object *) {};
    hooks.networkIdManagerRemoveObject = [](Object *) {};
    hooks.alterSchedulerRemoveObject = [](Object *) {};
    hooks.getWorldCellProperty = []() -> CellProperty * { return nullptr; };

    testHostForwarding();
    testConfig();
    testAlter();
    testSteps();
    testPlayerInformation();

    std::printf("w9_18_bindings_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
