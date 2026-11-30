// w23_04_ship_host_test -- the production bindings of the ship management screens (src/client/cuiGame/hosts/ShipScreenHost.cpp):
//   * install / remove bind and unbind them (ClientScreenHosts::installAll calls them beside the host list);
//   * the profile path of ShipWeaponGroupManager: SpaceManagersExternals::hooks().getPlayerPath answers Game::getPlayerPath after the install, "no player" before;
//   * the key [ClientGame] validateShipParkingLocation (ConfigClientGame::install): true by default, false when the configuration says 0;
//   * the controller message 0x41D (SpaceTerminalResponse, PlayerCreatureController): the list of (id, location) pairs reaches the receivers of
//     SwgCuiShipChoose::ShipParkingDataReceived in the order of the message; the other space messages go on to the handler that was there before.
#include "TestHarness.h"

#include "ConfigFile.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "Fatal.h"
#include "Game.h"
#include "MemoryBlockManager.h"
#include "NetworkScene.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerMessageExternals.h"
#include "ScreenHostsInternal.h"
#include "SpaceManagersExternals.h"
#include "StubGraphicsApi.h"
#include "SwgCuiShipChoose.h"
#include "SwgCuiShipManagementHost.h"
#include "Transceiver.h"
#include "Transform.h"

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
    typedef SwgCuiShipChoose::ShipParkingDataReceived::Payload Payload;

    class Receiver
    {
    public:
        Receiver() : callback(new MessageDispatch::Callback)
        {
            callback->connect(*this, &Receiver::onData, static_cast<SwgCuiShipChoose::ShipParkingDataReceived *>(nullptr));
        }
        ~Receiver()
        {
            callback->disconnect(*this, &Receiver::onData, static_cast<SwgCuiShipChoose::ShipParkingDataReceived *>(nullptr));
            delete callback;
        }
        void onData(const Payload &payload) { received.push_back(payload); }
        std::vector<Payload> received;
        MessageDispatch::Callback *callback;
    };

    std::vector<std::pair<int, const MessageQueue::Data *> > g_previousCalls;
    void previousSpaceMessage(int message, const MessageQueue::Data *data) { g_previousCalls.push_back(std::make_pair(message, data)); }

    MessageQueueWirePayload makeParkingMessage(const std::vector<std::pair<int64_t, std::string> > &items)
    {
        std::shared_ptr<NetworkIdStringListData> payload(new NetworkIdStringListData);
        payload->items = items;
        return MessageQueueWirePayload(0x41d, payload);
    }

    void testBindings()
    {
        std::printf("-- ScreenHostsInternal::installShipScreenHost: the host, the parking message and the profile path\n");
        PlayerMessageExternals::resetHooks();
        PlayerMessageExternals::hooks().spaceMessage = &previousSpaceMessage;
        SwgCuiShipManagementHost::setHost(nullptr);
        SwgCuiShipManagementHost &defaultHost = SwgCuiShipManagementHost::get();

        // the player: the scene's player with the path "default_temporary/testcluster/9001" (Game::getPlayerPath without a network)
        NetworkScene scene("w23_04");
        Object player;
        player.setNetworkId(NetworkId(9001));
        scene.setPlayer(&player);
        Game::setScene(&scene);
        Game::setLastPlayerPathForTesting("", "testcluster", NetworkId(9001));

        std::string login, cluster;
        Unicode::String name;
        NetworkId id;
        const bool previousPath = SpaceManagersExternals::hooks().getPlayerPath ? SpaceManagersExternals::hooks().getPlayerPath(login, cluster, name, id) : false;
        CHECK(!previousPath);                                                                        // the library default knows no player

        ConfigFile config;
        config.loadString("[ClientGame]\nvalidateShipParkingLocation=0\n", "", "w23_04");
        ScreenHostsInternal::setConfig(&config);

        CHECK(!ScreenHostsInternal::isShipScreenHostInstalled());
        ScreenHostsInternal::installShipScreenHost();
        CHECK(ScreenHostsInternal::isShipScreenHostInstalled());
        ScreenHostsInternal::installShipScreenHost();                                                // idempotent
        CHECK(&SwgCuiShipManagementHost::get() != &defaultHost);
        CHECK(!SwgCuiShipManagementHost::get().getValidateShipParkingLocation());                    // the key says 0

        ConfigFile defaults;
        defaults.loadString("[ClientGame]\nsomethingElse=1\n", "", "w23_04");
        ScreenHostsInternal::setConfig(&defaults);
        CHECK(SwgCuiShipManagementHost::get().getValidateShipParkingLocation());                     // not configured: true
        ScreenHostsInternal::setConfig(nullptr);
        CHECK(SwgCuiShipManagementHost::get().getValidateShipParkingLocation());                     // no configuration at all: true

        // the profile path
        CHECK(SpaceManagersExternals::hooks().getPlayerPath != nullptr);
        const bool path = SpaceManagersExternals::hooks().getPlayerPath(login, cluster, name, id);
        CHECK(path);
        CHECK_EQ(login, std::string("default_temporary"));
        CHECK_EQ(cluster, std::string("testcluster"));
        CHECK(id == NetworkId(9001));

        // the parking message: the receivers get the list as it came, one emission per message
        Receiver receiver;
        std::vector<std::pair<int64_t, std::string> > items;
        items.push_back(std::make_pair(static_cast<int64_t>(500), std::string("Tatooine, Mos Eisley")));
        items.push_back(std::make_pair(static_cast<int64_t>(601), std::string("")));
        items.push_back(std::make_pair(static_cast<int64_t>(602), std::string("Naboo, Theed")));
        const MessageQueueWirePayload parking = makeParkingMessage(items);
        PlayerMessageExternals::hooks().spaceMessage(0x41d, &parking);
        CHECK_EQ(receiver.received.size(), static_cast<size_t>(1));
        CHECK(g_previousCalls.empty());                                                              // the parking message is consumed
        if (!receiver.received.empty())
        {
            const Payload &p = receiver.received[0];
            CHECK_EQ(p.size(), static_cast<size_t>(3));
            if (p.size() == 3)
            {
                CHECK(p[0].first == NetworkId(500) && p[0].second == "Tatooine, Mos Eisley");
                CHECK(p[1].first == NetworkId(601) && p[1].second.empty());
                CHECK(p[2].first == NetworkId(602) && p[2].second == "Naboo, Theed");
            }
        }
        // a 0x41d without the payload emits nothing; another space message is handed on
        PlayerMessageExternals::hooks().spaceMessage(0x41d, nullptr);
        CHECK_EQ(receiver.received.size(), static_cast<size_t>(1));
        PlayerMessageExternals::hooks().spaceMessage(0x3e8, nullptr);
        CHECK_EQ(g_previousCalls.size(), static_cast<size_t>(1));
        CHECK(!g_previousCalls.empty() && g_previousCalls[0].first == 0x3e8);

        // remove: everything is back
        ScreenHostsInternal::removeShipScreenHost();
        CHECK(!ScreenHostsInternal::isShipScreenHostInstalled());
        CHECK(&SwgCuiShipManagementHost::get() == &defaultHost);
        CHECK(PlayerMessageExternals::hooks().spaceMessage == &previousSpaceMessage);
        CHECK(!(SpaceManagersExternals::hooks().getPlayerPath && SpaceManagersExternals::hooks().getPlayerPath(login, cluster, name, id)));
        PlayerMessageExternals::hooks().spaceMessage(0x41d, &parking);
        CHECK_EQ(receiver.received.size(), static_cast<size_t>(1));                                  // the message is not turned into the tag any more
        CHECK_EQ(g_previousCalls.size(), static_cast<size_t>(2));

        Game::setScene(nullptr);
        PlayerMessageExternals::resetHooks();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();                                                                      // Game::setScene sets the brightness / contrast / gamma
    testBindings();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
