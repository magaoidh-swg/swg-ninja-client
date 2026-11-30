// w17_07_receivers_test.cpp -- the controller messages ClientController::handleMessage handles itself (without them the default consumer
// logs "ClientController::handleMessage: no consumer of controller message 0x140"), and the LaunchBrowserMessage branch of the scene receiver.
//
//   0x140  the weapon id and five words -> the five range members of the WeaponObject (+0x3c8 .. +0x3d8, the table WeaponObject::getRangeValue reads)
//   0x22b  CuiRadialMenuManager::setObjectMenuDirty with the owner's id: the cached menu is dropped and requested again
//   0x22c  ObjectAttributeManager::setObjectAttributesDirty with the owner's id: the cached attribute list is marked old and requested again
//   LaunchBrowserMessage (GroundScene receiver): GenericValueTypeMessage<std::string> -> Os::openURL
// Expectations are derived by hand from the behaviour of the original client.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "HudTestSupport.h"

#include "ClientController.h"
#include "ClientLoginMessages.h"
#include "ClientObjectExternals.h"
#include "ClientWeaponObjectTemplate.h"
#include "ControllerMessageBindings.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "DatapadExternals.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GroundSceneReceiver.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectAttributeManager.h"
#include "WeaponObject.h"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
    typedef ObjectAttributeManager OA;

    std::shared_ptr<const ControllerMessageData> weaponRanges(int64_t weapon, float ideal, float maxRange, int pointBlank, int idealAccuracy, int maxAccuracy)
    {
        std::shared_ptr<WeaponRangesData> data(new WeaponRangesData);
        data->weapon = weapon;
        data->idealRange = ideal;
        data->maxRange = maxRange;
        data->pointBlankAccuracy = pointBlank;
        data->idealAccuracy = idealAccuracy;
        data->maxRangeAccuracy = maxAccuracy;
        return data;
    }

    int g_previousCalls = 0;
    int g_previousLast = 0;
    void previousHandler(ClientController &, int message, const MessageQueue::Data *)
    {
        ++g_previousCalls;
        g_previousLast = message;
    }

    // ---- 0x140 ------------------------------------------------------------------------------------------------------------------------------------
    void testWeaponRanges()
    {
        std::printf("-- controller message 0x140: the weapon ranges\n");
        ClientObjectExternals::resetHooks();
        CreatureBuildingExternals::resetHooks();
        ControllerMessageBindings::resetForTests();
        g_previousCalls = 0;
        CreatureBuildingExternals::hooks().clientControllerMessage = &previousHandler;
        ControllerMessageBindings::install();
        CHECK(ControllerMessageBindings::isInstalled());
        ControllerMessageBindings::install();                                     // idempotent: the chain is not extended twice

        ClientWeaponObjectTemplate *const weaponTemplate = new ClientWeaponObjectTemplate("object/weapon/test/shared_w17_07.iff");
        WeaponObject *const weapon = new WeaponObject(weaponTemplate);
        weapon->setNetworkId(NetworkId(1707001));
        NetworkIdManager::addObject(*weapon);
        Object *const notAWeapon = new Object();
        notAWeapon->setNetworkId(NetworkId(1707002));
        NetworkIdManager::addObject(*notAWeapon);
        Object *const owner = new Object();
        owner->setNetworkId(NetworkId(1707003));
        NetworkIdManager::addObject(*owner);
        ClientController controller(owner);

        int value = -1;
        CHECK(weapon->getRangeValue(0.0f, value) && value == 0);                  // all zero from the constructor

        // the message names the weapon, not the controller's owner; the five words land in the weapon's table
        const MessageQueueWirePayload message(0x140, weaponRanges(1707001, 10.0f, 20.0f, 100, 50, 0));
        controller.handleMessage(0x140, 0.0f, &message, 0);                       // ClientController::handleMessage slot 8 -> the hook chain
        CHECK_EQ(g_previousCalls, 0);                                             // consumed here, not passed on
        CHECK(weapon->getRangeValue(0.0f, value) && value == 100);                // value at zero
        CHECK(weapon->getRangeValue(5.0f, value) && value == 75);
        CHECK(weapon->getRangeValue(10.0f, value) && value == 50);                // value at the first range
        CHECK(weapon->getRangeValue(15.0f, value) && value == 25);
        CHECK(weapon->getRangeValue(20.0f, value) && value == 0);                 // value at the second range
        value = 77;
        CHECK(!weapon->getRangeValue(20.5f, value) && value == 77);               // past the second range

        // another message replaces the table
        const MessageQueueWirePayload second(0x140, weaponRanges(1707001, 3.0f, 9.0f, 10, 20, 5));
        controller.handleMessage(0x140, 0.0f, &second, 0);
        CHECK(weapon->getRangeValue(1.0f, value) && value == 10 + static_cast<int>(10.0 / 3.0 * 1.0));
        CHECK(weapon->getRangeValue(9.0f, value) && value == 5);

        // the invalid id, an id nobody knows, an object that is not a weapon (the original would store into it; this client does not), no data, another data class
        CHECK(!ControllerMessageBindings::applyWeaponRanges(*dynamic_cast<const WeaponRangesData *>(weaponRanges(0, 1.0f, 2.0f, 3, 4, 5).get())));
        CHECK(!ControllerMessageBindings::applyWeaponRanges(*dynamic_cast<const WeaponRangesData *>(weaponRanges(999999, 1.0f, 2.0f, 3, 4, 5).get())));
        CHECK(!ControllerMessageBindings::applyWeaponRanges(*dynamic_cast<const WeaponRangesData *>(weaponRanges(1707002, 1.0f, 2.0f, 3, 4, 5).get())));
        controller.handleMessage(0x140, 0.0f, nullptr, 0);
        const MessageQueueWirePayload other(0x140, std::shared_ptr<const ControllerMessageData>(new TeleportAckData(5)));
        controller.handleMessage(0x140, 0.0f, &other, 0);
        CHECK(weapon->getRangeValue(9.0f, value) && value == 5);                  // unchanged
        CHECK_EQ(g_previousCalls, 0);

        // the other ids still reach the consumer that was installed before (FlyTextHost, CraftSessionBindings, PlayerMessageBindings chain the same way)
        controller.handleMessage(0x1bd, 0.0f, nullptr, 0);
        CHECK_EQ(g_previousCalls, 1);
        CHECK_EQ(g_previousLast, 0x1bd);

        // remove() puts the previous consumer back
        ControllerMessageBindings::remove();
        CHECK(!ControllerMessageBindings::isInstalled());
        CHECK(CreatureBuildingExternals::hooks().clientControllerMessage == &previousHandler);
        controller.handleMessage(0x140, 0.0f, &message, 0);
        CHECK_EQ(g_previousCalls, 2);                                             // no longer consumed here
        CHECK(weapon->getRangeValue(9.0f, value) && value == 5);                  // the table was not touched by the second delivery

        NetworkIdManager::removeObject(*weapon);
        NetworkIdManager::removeObject(*notAWeapon);
        NetworkIdManager::removeObject(*owner);
    }

    // ---- the chain ----------------------------------------------------------------------------------------------------------------------------------
    int g_frontCalls = 0;
    void (*g_frontNext)(ClientController &, int, const MessageQueue::Data *) = nullptr;
    void frontHandler(ClientController &controller, int message, const MessageQueue::Data *data)
    {
        ++g_frontCalls;
        if (g_frontNext)
            g_frontNext(controller, message, data);       // a consumer that was chained in front of the bindings (FlyTextHost, PlayerMessageBindings ... do this)
    }

    void testChainRemoval()
    {
        std::printf("-- the hook chain: remove() while another consumer sits in front of the bindings\n");
        ClientObjectExternals::resetHooks();
        CreatureBuildingExternals::resetHooks();
        ControllerMessageBindings::resetForTests();
        g_previousCalls = 0;
        g_frontCalls = 0;
        CreatureBuildingExternals::hooks().clientControllerMessage = &previousHandler;
        ControllerMessageBindings::install();
        g_frontNext = CreatureBuildingExternals::hooks().clientControllerMessage;      // the bindings
        CreatureBuildingExternals::hooks().clientControllerMessage = &frontHandler;   // ... and a consumer in front of them

        ClientWeaponObjectTemplate *const weaponTemplate = new ClientWeaponObjectTemplate("object/weapon/test/shared_w17_07_chain.iff");
        WeaponObject *const weapon = new WeaponObject(weaponTemplate);
        weapon->setNetworkId(NetworkId(1707011));
        NetworkIdManager::addObject(*weapon);
        Object *const owner = new Object();
        owner->setNetworkId(NetworkId(1707012));
        NetworkIdManager::addObject(*owner);
        ClientController controller(owner);
        const MessageQueueWirePayload message(0x140, weaponRanges(1707011, 10.0f, 20.0f, 100, 50, 0));
        int value = -1;

        controller.handleMessage(0x140, 0.0f, &message, 0);                          // front -> the bindings: consumed
        CHECK_EQ(g_frontCalls, 1);
        CHECK_EQ(g_previousCalls, 0);
        CHECK(weapon->getRangeValue(0.0f, value) && value == 100);

        ControllerMessageBindings::remove();                                         // not the head of the chain: it stays linked but acts on nothing
        CHECK(!ControllerMessageBindings::isInstalled());
        CHECK(CreatureBuildingExternals::hooks().clientControllerMessage == &frontHandler);
        weapon->setRangeTable(0.0f, 0.0f, 0, 0, 0);
        controller.handleMessage(0x140, 0.0f, &message, 0);                          // passed on to the consumer behind it
        CHECK_EQ(g_previousCalls, 1);
        CHECK(weapon->getRangeValue(0.0f, value) && value == 0);                     // the table was not written
        controller.handleMessage(0x1bd, 0.0f, nullptr, 0);
        CHECK_EQ(g_previousCalls, 2);

        ControllerMessageBindings::install();                                        // active again, not linked a second time
        CHECK(ControllerMessageBindings::isInstalled());
        CHECK(CreatureBuildingExternals::hooks().clientControllerMessage == &frontHandler);
        controller.handleMessage(0x140, 0.0f, &message, 0);
        CHECK_EQ(g_previousCalls, 2);                                                // consumed again
        CHECK(weapon->getRangeValue(0.0f, value) && value == 100);
        controller.handleMessage(0x1bd, 0.0f, nullptr, 0);
        CHECK_EQ(g_previousCalls, 3);                                                // exactly once: no loop through a second link

        CreatureBuildingExternals::hooks().clientControllerMessage = g_frontNext;      // the front consumer goes first: the bindings are the head again
        ControllerMessageBindings::remove();
        CHECK(CreatureBuildingExternals::hooks().clientControllerMessage == &previousHandler);
        g_frontNext = nullptr;
        NetworkIdManager::removeObject(*weapon);
        NetworkIdManager::removeObject(*owner);
    }

    // ---- 0x22b ------------------------------------------------------------------------------------------------------------------------------------
    void testObjectMenuDirty()
    {
        std::printf("-- controller message 0x22b: the object menu is dirty (CuiRadialMenuManager::setObjectMenuDirty)\n");
        CreatureBuildingExternals::resetHooks();
        ControllerMessageBindings::resetForTests();
        ControllerMessageBindings::install();
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;
        Object *const target = makeObject(env, 1000);
        Object *const other = makeObject(env, 2000);
        Facts facts;
        facts.isClientObject = facts.hasTangible = true;
        env.facts[1000] = facts;
        env.facts[2000] = facts;

        // the menu of object 1000 is cached (one request went out)
        const DataVector clientData(1, item(1, 0, 7));
        DataVector combined;
        uint8_t sequence = 0;
        CHECK(!CRM::findOrRequestCache(NetworkId(1000), clientData, 30.0f, combined, sequence));
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        CHECK(CRM::findCache(NetworkId(1000)) != 0);

        // the server tells the controller of object 2000 that its menu changed: nothing cached for it, nothing happens
        {
            ClientController controller(other);
            controller.handleMessage(0x22b, 0.0f, nullptr, 0);
            CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        }
        // ... the controller of object 1000: the cache entry is dropped and the menu is requested again
        {
            ClientController controller(target);
            controller.handleMessage(0x22b, 0.0f, nullptr, 0);
            CHECK_EQ(env.requests.size(), static_cast<size_t>(2));
            CHECK(env.requests.size() == 2 && env.requests[1].target == NetworkId(1000) && env.requests[1].data.empty());
            const CRM::CacheData *const cache = CRM::findCache(NetworkId(1000));
            CHECK(cache != 0 && !cache->ok && cache->responsePending);
        }
        ControllerMessageBindings::remove();
        CRM::resetForTests();
    }

    // ---- 0x22c ------------------------------------------------------------------------------------------------------------------------------------
    int g_frame = 100;
    int frameNumber() { return g_frame; }
    bool singlePlayer() { return false; }

    void testAttributesDirty()
    {
        std::printf("-- controller message 0x22c: the attributes are dirty (ObjectAttributeManager::setObjectAttributesDirty)\n");
        DatapadExternals::resetHooks();
        ClientObjectExternals::resetHooks();
        CreatureBuildingExternals::resetHooks();
        ControllerMessageBindings::resetForTests();
        DatapadExternals::hooks().getFrameNumber = &frameNumber;
        ClientObjectExternals::hooks().getSinglePlayer = &singlePlayer;
        ControllerMessageBindings::install();
        OA::install();

        Env env;
        Object *const cached = makeObject(env, 3000);
        Object *const uncached = makeObject(env, 3001);
        OA::AttributeVector av;
        av.push_back(std::make_pair(std::string("volume"), std::u16string(u"1")));
        OA::updateAttributes(NetworkId(3000), av);
        CHECK_EQ(OA::getCachedFrame(NetworkId(3000)), 100);
        OA::update(0.0f);                                                          // flush the request set
        const size_t pendingBefore = OA::getPendingRequestCount();

        {
            ClientController controller(uncached);
            controller.handleMessage(0x22c, 0.0f, nullptr, 0);
            CHECK_EQ(OA::getPendingRequestCount(), pendingBefore);                  // no cached list: ignored
        }
        {
            ClientController controller(cached);
            controller.handleMessage(0x22c, 0.0f, nullptr, 0);
            CHECK_EQ(OA::getCachedFrame(NetworkId(3000)), 0);                       // marked old ...
            CHECK_EQ(OA::getPendingRequestCount(), pendingBefore + 1);              // ... and requested again
        }
        OA::update(0.0f);
        OA::remove();
        ControllerMessageBindings::remove();
    }

    // ---- LaunchBrowserMessage ---------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_urls;
    void recordUrl(const std::string &url) { g_urls.push_back(url); }

    void testLaunchBrowser()
    {
        std::printf("-- LaunchBrowserMessage: the scene receiver opens the url (Os::openURL)\n");
        g_urls.clear();
        GroundSceneReceiver::services().openUrl = &recordUrl;
        MessageDispatch::Emitter emitter;
        {
            GroundSceneReceiver receiver([](int) {});                              // GroundScene::init connects it
            const GenericValueTypeMessage<std::string> launch("LaunchBrowserMessage", std::string("www.example.invalid/swg/news"));
            GameMessageEnvelope envelope(launch);
            emitter.emitMessage(envelope);
            CHECK_EQ(g_urls.size(), static_cast<size_t>(1));
            CHECK(g_urls.size() == 1 && g_urls[0] == "www.example.invalid/swg/news");   // the prefix "http://" is Os::openURL's business

            // a message of the same type that cannot be read is dropped (the original's constructor throws out of the dispatch)
            GameMessageEnvelope empty(GameNetworkMessage::calculateType("LaunchBrowserMessage"), GameNetworkMessage("LaunchBrowserMessage").pack());
            emitter.emitMessage(empty);
            CHECK_EQ(g_urls.size(), static_cast<size_t>(1));

            // not a LaunchBrowserMessage: the receiver is not connected to the others
            GameMessageEnvelope someOther(GenericValueTypeMessage<std::string>("SomeOtherMessage", std::string("www.example.invalid")));
            emitter.emitMessage(someOther);
            CHECK_EQ(g_urls.size(), static_cast<size_t>(1));
        }
        // the receiver died with its scene: the name is no longer connected
        const GenericValueTypeMessage<std::string> late("LaunchBrowserMessage", std::string("www.example.invalid/late"));
        GameMessageEnvelope lateEnvelope(late);
        emitter.emitMessage(lateEnvelope);
        CHECK_EQ(g_urls.size(), static_cast<size_t>(1));
        GroundSceneReceiver::services().openUrl = nullptr;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testWeaponRanges();
        testChainRemoval();
        testObjectMenuDirty();
        testAttributesDirty();
        testLaunchBrowser();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("w17_07_receivers_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
