// w16_02_droid_host_test -- the production SwgCuiDroidCommandHost (src/client/cuiGame/hosts/DroidCommandScreenHost.cpp).
//   * the install / remove functions bind and unbind it (ClientScreenHosts::installAll calls them beside the host list; w10i_03_hosts_unit_test checks that);
//   * sendProgramming sends the DroidCommandProgrammingMessage (controller message 0x435, flags 0x23, reliable) of the player creature over GameNetwork: nothing without a player
//     creature, without its controller or without a GameNetwork (the original tests the creature and the controller at +0x2C and sends nothing otherwise); with all three the
//     bytes the connection receives are an ObjControllerMessage that decodes to the three lists and the droid id in the order of the original's pack function
//     (commands, chips to add, chips to remove, droid).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>

#include "TestHarness.h"

#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "ConnectionServerConnection.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "Game.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "NetworkHandler.h"
#include "NetworkScene.h"
#include "NetworkSetupData.h"
#include "ObjControllerMessages.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "StubGraphicsApi.h"
#include "Transform.h"
#include "CreatureBuildingInstall.h"
#include "PerThreadData.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiDroidCommandHost.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // a connection server connection that records what GameNetwork::send hands to it
    class RecordingConnection : public ConnectionServerConnection
    {
    public:
        explicit RecordingConnection(const NetworkSetupData &setup) : ConnectionServerConnection("127.0.0.1", 9, setup) {}
        virtual void send(const Archive::ByteStream &data, const bool reliable)
        {
            sent.push_back(std::vector<uint8_t>(data.getBuffer(), data.getBuffer() + data.getSize()));
            flags.push_back(reliable);
        }
        using ClientGameNetworkConnection::send;
        std::vector<std::vector<uint8_t> > sent;
        std::vector<bool> flags;
    };

    SwgCuiDroidCommandHost::Programming makeProgramming()
    {
        SwgCuiDroidCommandHost::Programming p;
        p.commands.push_back("droidcommand_breaklockone");
        p.commands.push_back("droidcommand_enginenormalize");
        p.chipsToAdd.push_back(NetworkId(6001));
        p.chipsToRemove.push_back(NetworkId(7002));
        p.chipsToRemove.push_back(NetworkId(7003));
        p.droid = NetworkId(2000);
        return p;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    CreatureBuildingInstall::installCreatureBuilding();
    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
    ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

    // ---- the binding (ClientScreenHosts::installAll / removeAll call these: tests/screenHosts/w10i_03_hosts_unit_test checks it) --------------------------------------------------
    SwgCuiDroidCommandHost *const library = &SwgCuiDroidCommandHost::get();
    CHECK(!ScreenHostsInternal::isDroidCommandHostInstalled());
    ScreenHostsInternal::installDroidCommandHost();
    CHECK(ScreenHostsInternal::isDroidCommandHostInstalled());
    CHECK(&SwgCuiDroidCommandHost::get() != library);
    SwgCuiDroidCommandHost &host = SwgCuiDroidCommandHost::get();

    // ---- nothing is sent without a player creature -----------------------------------------------------------------------------------------------------------------------
    CHECK(host.getPlayerCreature() == nullptr);                                                  // the library defaults answer the neighbours: Game::getPlayerCreature
    CHECK(!host.sendProgramming(makeProgramming()));

    // ---- the player creature ---------------------------------------------------------------------------------------------------------------------------------------------------
    ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_droid_host.iff");
    CreatureObject *const creature = new CreatureObject(&creatureTemplate);
    creature->setNetworkId(NetworkId(9300));
    NetworkScene scene("w16_02_droid_host");
    scene.setPlayer(creature);
    Game::setScene(&scene);
    CHECK(host.getPlayerCreature() == creature);
    CHECK(!host.sendProgramming(makeProgramming()));                                             // no controller: nothing is sent
    creature->setController(new Controller(creature));
    CHECK(!host.sendProgramming(makeProgramming()));                                             // no GameNetwork: nothing is sent
    CHECK(!GameNetwork::isInstalled());

    // ---- the message ---------------------------------------------------------------------------------------------------------------------------------------------------------
    NetworkHandler::resetForTesting();
    {
        ConfigFile c;
        c.loadString("[SharedNetwork]\nuseTcp=0\nuseNetworkThread=0\n", ".", "<test>");
        ConfigSharedNetwork::install(c, 45000);
    }
    Clock::setPlatform(0);
    Clock::install(false, false);
    NetworkHandler::install();
    GameNetworkExternals::resetHooks();
    GameNetwork::install();
    NetworkSetupData setup;
    setup.useTcp = false;
    RecordingConnection *const connection = new RecordingConnection(setup);
    GameNetwork::setConnectionServerConnectionForTesting(connection);

    CHECK(host.sendProgramming(makeProgramming()));
    CHECK_EQ(connection->sent.size(), static_cast<size_t>(1));
    if (connection->sent.size() == 1)
    {
        CHECK(connection->flags[0]);                                                             // sent reliably
        Archive::ReadIterator ri(connection->sent[0].data(), connection->sent[0].size());
        ObjControllerMessage message(ri);
        CHECK_EQ(message.getFlags(), static_cast<uint32_t>(0x23));
        CHECK_EQ(message.getMessageId(), 0x435);
        CHECK_EQ(message.getActorId(), static_cast<int64_t>(9300));
        const ControllerMessageData *const data = message.getData();
        CHECK(data != nullptr && data->isKnown());
        const DroidCommandProgrammingData *const programming = dynamic_cast<const DroidCommandProgrammingData *>(data);
        CHECK(programming != nullptr);
        if (programming)
        {
            CHECK_EQ(programming->commands.size(), static_cast<size_t>(2));
            CHECK(programming->commands.size() == 2 && programming->commands[0] == "droidcommand_breaklockone" && programming->commands[1] == "droidcommand_enginenormalize");
            CHECK(programming->chipsA.size() == 1 && programming->chipsA[0] == 6001);                  // the second list of the pack function: the chips to add
            CHECK(programming->chipsB.size() == 2 && programming->chipsB[0] == 7002 && programming->chipsB[1] == 7003);       // the third: the chips to remove
            CHECK_EQ(programming->droid, static_cast<int64_t>(2000));
        }
    }

    // ---- the end ----------------------------------------------------------------------------------------------------------------------------------------------------------------------
    GameNetwork::setConnectionServerConnectionForTesting(nullptr);
    connection->disconnect();
    NetworkHandler::update();
    GameNetwork::remove();
    Game::setScene(nullptr);
    delete creature;
    ScreenHostsInternal::removeDroidCommandHost();
    CHECK(!ScreenHostsInternal::isDroidCommandHostInstalled());
    CHECK(&SwgCuiDroidCommandHost::get() == library);
    std::printf("w16_02_droid_host_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
