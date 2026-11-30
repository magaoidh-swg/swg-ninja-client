// w29_03_ship_damage_test.cpp -- the server's ShipDamageMessage (controller message 0x3f5) reaches the damage indicator in the production client.
//
// Original: PlayerShipController::handleMessage, case 0x3f5: with a player and a payload whose attacker id is valid, CuiDamageManager::handleShipDamage
// (the emit of the ShipDamage transceiver, received by SwgCuiHudSpace::onShipDamage) and then GameMusicManager::startCombatMusic on the attacker.
// The hook that stands for that pair (SpaceControlExternals::shipDamageMessage) logged UNIMPLEMENTED by default; SpaceHudBindings::install binds it now.
//
// Part 1 calls the bound hook directly.  Part 2 is the live path: the bytes of an ObjControllerMessage 0x3f5 in the layout Core3's ObjectControllerMessage writes
// (u16 5, the crc 0x80CE5E46, flags, the message id, the object id, the value, then the payload of the original's unpack: the attacker id and four raw
// 32 bit values), unpacked by ObjControllerMessage, turned into the controller's queue data by ControllerWireBridge::makeQueueData (what GameNetwork's Listener
// hands to the object's controller, GameNetworkBindings::makeControllerData) and given to a real PlayerShipController::handleMessage.
// Part 3 sends cases 0x412 / 0x413 (add / remove ignore intersect, one NetworkId) the same way and reads CollisionCallbackManager's list.
#include "W2305Support.h"   // first: ShipObject.h before windows.h (the engine environment and a real ShipObject of the w23_05 tests)

#include "CollisionCallbackManager.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "CuiDamageManager.h"
#include "GameMusicManager.h"
#include "NetworkId.h"
#include "ObjControllerMessages.h"
#include "PlayerShipController.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "SpaceHudBindings.h"
#include "TestHarness.h"
#include "Transceiver.h"

#include <cstring>
#include <memory>
#include <vector>

namespace
{
    struct Listener
    {
        int count = 0;
        ShipDamageMessage last;
        void onShipDamage(const ShipDamageMessage &message) { ++count; last = message; }
    };

    uint32_t bitsOf(float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, sizeof(u));
        return u;
    }

    // little endian puts, as Core3's BaseMessage insertShort / insertInt / insertLong / insertFloat
    void put16(std::vector<uint8_t> &v, uint16_t x) { for (int i = 0; i < 2; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); }
    void put32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); }
    void put64(std::vector<uint8_t> &v, uint64_t x) { for (int i = 0; i < 8; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); }

    // ObjectControllerMessage(objid, header1, header2) of Core3 (src/server/zone/packets/object/ObjectControllerMessage.h) followed by the 0x3f5 payload
    std::vector<uint8_t> core3ShipDamage(uint64_t shipId, uint64_t attacker, float x, float y, float z, float damage)
    {
        std::vector<uint8_t> v;
        put16(v, 0x05);
        put32(v, 0x80CE5E46u);
        put32(v, 0x1B);          // header1: the flags of a server -> client controller message
        put32(v, 0x3F5);         // header2: the message id
        put64(v, shipId);
        put32(v, 0);             // the value
        put64(v, attacker);
        put32(v, bitsOf(x));
        put32(v, bitsOf(y));
        put32(v, bitsOf(z));
        put32(v, bitsOf(damage));
        return v;
    }

    // the server's message through the client's unpack and the wire bridge to the ship's controller; returns false when a step fails
    bool deliver(PlayerShipController &controller, const std::vector<uint8_t> &bytes)
    {
        Archive::ReadIterator ri(bytes.data(), bytes.size());
        ObjControllerMessage message(ri);
        CHECK_EQ(message.getMessageId(), 0x3F5);
        const ShipDamageMessageData *const wire = dynamic_cast<const ShipDamageMessageData *>(message.getData());
        CHECK(wire != nullptr);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        CHECK(data != nullptr);
        if (!wire || !data)
            return false;
        controller.handleMessage(message.getMessageId(), message.getValue(), data.get(), message.getFlags());
        return true;
    }

    // controller messages 0x412 AddIgnoreIntersect / 0x413 RemoveIgnoreIntersect (payload = one NetworkId, the pack of
    // MessageQueueGenericValueType<NetworkId>) in the ObjectControllerMessage layout
    std::vector<uint8_t> core3IgnoreIntersect(uint32_t messageId, uint64_t shipId, uint64_t other)
    {
        std::vector<uint8_t> v;
        put16(v, 0x05);
        put32(v, 0x80CE5E46u);
        put32(v, 0x1B);
        put32(v, messageId);
        put64(v, shipId);
        put32(v, 0);
        put64(v, other);
        return v;
    }

    bool deliverNetworkId(PlayerShipController &controller, const std::vector<uint8_t> &bytes)
    {
        Archive::ReadIterator ri(bytes.data(), bytes.size());
        ObjControllerMessage message(ri);
        CHECK(dynamic_cast<const NetworkIdData *>(message.getData()) != nullptr);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        CHECK(data != nullptr);
        if (!data)
            return false;
        controller.handleMessage(message.getMessageId(), message.getValue(), data.get(), message.getFlags());
        return true;
    }

    int ignoreCount(const NetworkId &a, const NetworkId &b)
    {
        const std::vector<CollisionCallbackManager::IgnoreEntry> entries = CollisionCallbackManager::getIgnoreListForTesting();
        for (size_t i = 0; i < entries.size(); ++i)
            if ((entries[i].first == a && entries[i].second == b) || (entries[i].first == b && entries[i].second == a))
                return entries[i].referenceCount;
        return 0;
    }
}

int main()
{
    W2305::installCrashFilter();
    FoundationDebug::setReportSink([](int, const char *) {});

    // before the installation the hook is the logging default
    SpaceControlExternals::resetHooks();
    SpaceHudBindings::install();
    CHECK(SpaceControlExternals::hooks().shipDamageMessage != nullptr);

    Listener listener;
    MessageDispatch::Callback callback;
    callback.connect(CuiDamageManager::getShipDamageTransceiver(), listener, &Listener::onShipDamage);

    // ---- part 1: the bound hook -----------------------------------------------------------------------------------------------------------------------------------------------
    ShipDamageMessage message;
    message.attacker = NetworkId(static_cast<int64_t>(0x1234567890LL));
    const float position[3] = {10.0f, -20.5f, 300.25f};
    const float damage = 42.0f;
    std::memcpy(&message.values[0], &position[0], 4);
    std::memcpy(&message.values[1], &position[1], 4);
    std::memcpy(&message.values[2], &position[2], 4);
    std::memcpy(&message.values[3], &damage, 4);

    const int attackers0 = GameMusicManager::getState().numberOfAttackers;
    SpaceControlExternals::hooks().shipDamageMessage(message.attacker, &message);

    CHECK_EQ(listener.count, 1);                                                  // emitted once
    CHECK(listener.last.attacker == message.attacker);
    CHECK_EQ(std::memcmp(listener.last.values, message.values, sizeof(message.values)), 0);
    CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers0 + 1);     // a new attacker gets a timer

    // the same attacker again: the indicator flashes again, the attacker's timer restarts (no second entry)
    SpaceControlExternals::hooks().shipDamageMessage(message.attacker, &message);
    CHECK_EQ(listener.count, 2);
    CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers0 + 1);

    // another attacker
    ShipDamageMessage other = message;
    other.attacker = NetworkId(static_cast<int64_t>(77));
    SpaceControlExternals::hooks().shipDamageMessage(other.attacker, &other);
    CHECK_EQ(listener.count, 3);
    CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers0 + 2);

    // ---- part 2: the live path, a Core3-format 0x3f5 through ObjControllerMessage, ControllerWireBridge::makeQueueData and PlayerShipController -----------------------
    W2305::setUpObjectEnvironment();
    W2305::installPlayerEnvironment();
    ClientShipObjectTemplate *shipTemplate = nullptr;
    ShipObject *const ship = W2305::makeShip(shipTemplate);
    CHECK(ship != nullptr);
    if (ship)
    {
        ship->setNetworkId(NetworkId(static_cast<int64_t>(4242)));
        PlayerShipController *const controller = new PlayerShipController(ship);
        ship->setController(controller);
        const std::vector<uint8_t> hit = core3ShipDamage(4242, 0x0000001122334455ULL, -1.5f, 2.25f, 1000.0f, 37.5f);

        // no player (Game::getPlayer is NULL): nothing is relayed
        listener.count = 0;
        const int attackers1 = GameMusicManager::getState().numberOfAttackers;
        CHECK(Game::getPlayer() == nullptr);
        CHECK(deliver(*controller, hit));
        CHECK_EQ(listener.count, 0);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers1);

        {
            W2305::PlayerScene scene("w29_03_ship_damage", 9100);
            CHECK(Game::getPlayer() != nullptr);
            // a valid attacker: the indicator gets exactly the server's values, the local hit byte stays 0, the attacker gets a music timer
            CHECK(deliver(*controller, hit));
            CHECK_EQ(listener.count, 1);
            CHECK(listener.last.attacker == NetworkId(static_cast<int64_t>(0x0000001122334455LL)));
            CHECK_EQ(listener.last.values[0], bitsOf(-1.5f));
            CHECK_EQ(listener.last.values[1], bitsOf(2.25f));
            CHECK_EQ(listener.last.values[2], bitsOf(1000.0f));
            CHECK_EQ(listener.last.values[3], bitsOf(37.5f));
            CHECK(!listener.last.localHit);
            CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers1 + 1);

            // the invalid attacker id (NetworkId::cms_invalid): nothing
            CHECK(deliver(*controller, core3ShipDamage(4242, 0, 5.0f, 6.0f, 7.0f, 8.0f)));
            CHECK_EQ(listener.count, 1);
            CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers1 + 1);

            // a message queued in process with the original's class (MessageQueueGenericValueType<ShipDamageMessage>) takes the same path
            ShipDamageMessage queuedValue;
            queuedValue.attacker = NetworkId(static_cast<int64_t>(31337));
            queuedValue.values[3] = bitsOf(1.0f);
            const MessageQueueGenericValueType<ShipDamageMessage> queued(queuedValue);
            controller->handleMessage(SpaceControllerMessage::CM_shipDamageMessage, 0.0f, &queued, 0);
            CHECK_EQ(listener.count, 2);
            CHECK(listener.last.attacker == NetworkId(static_cast<int64_t>(31337)));
            CHECK_EQ(listener.last.values[3], bitsOf(1.0f));
            CHECK_EQ(GameMusicManager::getState().numberOfAttackers, attackers1 + 2);

            // no payload at all: nothing (the original tests the data pointer)
            controller->handleMessage(SpaceControllerMessage::CM_shipDamageMessage, 0.0f, nullptr, 0);
            CHECK_EQ(listener.count, 2);
        }

        // ---- part 3: 0x412 / 0x413 from the wire reach CollisionCallbackManager with the server's id ------------------------------------------------------------------
        {
            const NetworkId self(static_cast<int64_t>(4242));
            const NetworkId ignored(static_cast<int64_t>(0x0000000700000009LL));
            CHECK_EQ(ignoreCount(self, ignored), 0);
            CHECK(deliverNetworkId(*controller, core3IgnoreIntersect(0x412, 4242, 0x0000000700000009ULL)));
            CHECK_EQ(ignoreCount(self, ignored), 1);
            CHECK(deliverNetworkId(*controller, core3IgnoreIntersect(0x412, 4242, 0x0000000700000009ULL)));
            CHECK_EQ(ignoreCount(self, ignored), 2);                                 // reference counted
            CHECK(deliverNetworkId(*controller, core3IgnoreIntersect(0x413, 4242, 0x0000000700000009ULL)));
            CHECK_EQ(ignoreCount(self, ignored), 1);
            // in process with the original's class (MessageQueueGenericValueType<NetworkId>): the same path
            const MessageQueueGenericValueType<NetworkId> queued(ignored);
            controller->handleMessage(SpaceControllerMessage::CM_removeIgnoreIntersect, 0.0f, &queued, 0);
            CHECK_EQ(ignoreCount(self, ignored), 0);
            controller->handleMessage(SpaceControllerMessage::CM_addIgnoreIntersect, 0.0f, nullptr, 0);   // no data: nothing
            CHECK(CollisionCallbackManager::getIgnoreListForTesting().empty());
        }
        delete ship;   // deletes the controller
    }
    delete shipTemplate;

    callback.disconnect(CuiDamageManager::getShipDamageTransceiver(), listener, &Listener::onShipDamage);

    std::printf("w29_03_ship_damage_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
