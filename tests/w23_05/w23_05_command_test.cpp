// w23_05_command_test -- the ten space command functions of CommandCppFuncs (src/client/cuiGame/hosts/SpaceCommandHandlers.{h,cpp})
// with scripted seams (the actions they perform, the commands they enqueue, the messages they show) and a REAL ShipObject, PlayerShipController, ClientWaypointObject and
// SharedShipObjectTemplate (loaded from a hand written template iff).  The expectations are derived by hand.
#include "TestHarness.h"

#include "W2305Support.h"

#include "ClientObject.h"
#include "ClientObjectTemplate.h"
#include "ClientWaypointObject.h"
#include "CommandCppFuncs.h"
#include "Crc.h"
#include "Iff.h"
#include "NetworkId.h"
#include "PlayerShipController.h"
#include "ShipChassisSlotType.h"
#include "SpaceCommandHandlers.h"
#include "StringId.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace SC = SpaceCommandHandlers;
using namespace W2305;

namespace
{
    // ---- the scripted seams ------------------------------------------------------------------------------------------------------------------------------------------------------
    struct Enqueued { uint32_t hash; int64_t target; std::string params; };
    std::vector<std::pair<std::string, std::string> > g_actions;
    std::vector<Enqueued> g_enqueued;
    std::vector<std::string> g_systemMessages;
    std::vector<std::string> g_chat;
    std::map<int64_t, Object *> g_objects;
    ShipObject *g_playerShip = nullptr;       // Game::getPlayerPilotedShip
    ShipObject *g_creatureShip = nullptr;     // CreatureObject::getPilotedShip
    bool g_hasCreature = true;
    bool g_singlePlayer = false;
    std::string g_scene = "space_tatooine";
    alignas(8) char g_creatureBytes[64];      // stands for the player creature: the handlers only pass the reference on

    CreatureObject *fakeGetPlayerCreature() { return g_hasCreature ? reinterpret_cast<CreatureObject *>(g_creatureBytes) : nullptr; }
    ShipObject *fakeGetPlayerPilotedShip() { return g_playerShip; }
    ShipObject *fakeGetPilotedShip(CreatureObject &) { return g_creatureShip; }
    Object *fakeGetObjectById(const NetworkId &id)
    {
        std::map<int64_t, Object *>::const_iterator i = g_objects.find(id.getValue());
        return i == g_objects.end() ? nullptr : i->second;
    }
    bool fakeGetSinglePlayer() { return g_singlePlayer; }
    bool fakePerformAction(const std::string &action, const UStr &params) { g_actions.push_back(std::make_pair(action, N(params))); return true; }
    uint32_t fakeEnqueue(uint32_t hash, const NetworkId &target, const UStr &params)
    {
        Enqueued e = { hash, target.getValue(), N(params) };
        g_enqueued.push_back(e);
        return 1;
    }
    void fakeSystemMessage(const UStr &text) { g_systemMessages.push_back(N(text)); }
    void fakeChat(const UStr &text) { g_chat.push_back(N(text)); }
    const std::string &fakeScene() { return g_scene; }

    void resetRecords()
    {
        g_actions.clear();
        g_enqueued.clear();
        g_systemMessages.clear();
        g_chat.clear();
    }

    void installSeams()
    {
        SC::resetServices();
        SC::Services &s = SC::services();
        s.getPlayerCreature = &fakeGetPlayerCreature;
        s.getPlayerPilotedShip = &fakeGetPlayerPilotedShip;
        s.getPilotedShip = &fakeGetPilotedShip;
        s.getObjectById = &fakeGetObjectById;
        s.getSinglePlayer = &fakeGetSinglePlayer;
        s.performAction = &fakePerformAction;
        s.enqueueCommand = &fakeEnqueue;
        s.sendFakeSystemMessage = &fakeSystemMessage;
        s.printToChat = &fakeChat;
        s.getNonInstanceSceneId = &fakeScene;
        resetRecords();
        g_playerShip = nullptr;
        g_creatureShip = nullptr;
        g_hasCreature = true;
        g_singlePlayer = false;
        g_scene = "space_tatooine";
        g_objects.clear();
    }

    const Command &nullCommand()
    {
        static Command c;
        return c;
    }
    void run(SC::Func f, const NetworkId &target = NetworkId::cms_invalid, const std::string &params = std::string())
    {
        f(nullCommand(), NetworkId(77), target, W(params));
    }

    // a ship template with the wings flag set, loaded from an iff written by hand: FORM SSHP / FORM 0004 { count, "hasWings" single true }
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    ClientShipObjectTemplate *makeWingedTemplate()
    {
        std::string count;
        count += std::string("\x01\x00\x00\x00", 4);
        std::string param("hasWings");
        param.push_back('\0');
        param.push_back('\x01');   // SINGLE
        param.push_back('\x01');   // true
        const std::string file = form("SSHP", form("0004", chunk("PCNT", count) + chunk("XHAS", param)));
        ClientShipObjectTemplate *t = new ClientShipObjectTemplate("object/ship/test/shared_winged.iff");
        std::vector<uint8_t> bytes(file.begin(), file.end());
        Iff iff(bytes);
        t->loadFromIff(iff);
        return t;
    }

    bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }

    // ---- 1. the bindings -------------------------------------------------------------------------------------------------------------------------------------------------------
    void testBindings()
    {
        std::printf("-- the bindings\n");
        CHECK_EQ(SC::bindingCount(), 10);
        const SC::Binding *b = SC::bindings();
        const uint32_t expected[10] = { 0x48dbf0, 0x48de40, 0x48df20, 0x48e0e0, 0x48e220, 0x48e350, 0x48e500, 0x48e520, 0x48e540, 0x48e640 };
        const char *const names[10] = { "manageShipComponents", "componentDetail", "boosterToggle", "throttle", "matchSpeed", "waypointAutopilot", "hyperspaceMap", "zoneMap",
                                        "openCloseWings", "weaponGroupAssignment" };
        for (int i = 0; i < 10; ++i)
        {
            CHECK_EQ(b[i].originalAddress, expected[i]);
            CHECK_STR(b[i].name, names[i]);
            // the table of CommandCppFuncs registers every one of them under this name and address
            bool found = false;
            const CommandCppFuncs::Entry *entries = CommandCppFuncs::entries();
            for (int e = 0; e < CommandCppFuncs::entryCount(); ++e)
                if (entries[e].originalAddress == expected[i] && std::strcmp(entries[e].name, names[i]) == 0)
                    found = true;
            CHECK(found);
        }
        CHECK(!SC::isInstalled());
        const SC::Func before = CommandCppFuncs::getHandler(0x48e500);
        SC::install();
        CHECK(SC::isInstalled());
        for (int i = 0; i < 10; ++i)
            CHECK(CommandCppFuncs::getHandler(expected[i]) == b[i].function);
        SC::install();                                                       // twice: the first handlers stay remembered
        SC::remove();
        CHECK(!SC::isInstalled());
        CHECK(CommandCppFuncs::getHandler(0x48e500) == before);
        // the hashes of the commands the single player branch does not need are the crc of the lower cased names (Crc::normalizeAndCalculate)
        CHECK_EQ(SC::commandHashBoosterOn(), Crc::normalizeAndCalculate("boosterOn"));
        CHECK_EQ(SC::commandHashBoosterOff(), Crc::normalizeAndCalculate("boosterOff"));
        CHECK_EQ(SC::commandHashOpenWings(), Crc::normalizeAndCalculate("openWings"));
        CHECK_EQ(SC::commandHashCloseWings(), Crc::normalizeAndCalculate("closeWings"));
        CHECK(SC::commandHashBoosterOn() != SC::commandHashBoosterOff());
        CHECK(SC::commandHashOpenWings() != SC::commandHashCloseWings());
    }

    // ---- 2. the windows -----------------------------------------------------------------------------------------------------------------------------------------------
    void testWindows()
    {
        std::printf("-- hyperspaceMap / zoneMap / weaponGroupAssignment\n");
        installSeams();
        run(&SC::hyperspaceMap);
        CHECK_EQ(g_actions.size(), static_cast<size_t>(1));
        CHECK(g_actions.size() == 1 && g_actions[0].first == "hyperspaceMap" && g_actions[0].second.empty());
        run(&SC::zoneMap, NetworkId::cms_invalid, "space_naboo");
        CHECK(g_actions.size() == 2 && g_actions[1].first == "spaceZoneMap" && g_actions[1].second == "space_naboo");
        run(&SC::zoneMap);
        CHECK(g_actions.size() == 3 && g_actions[2].first == "spaceZoneMap" && g_actions[2].second.empty());
        run(&SC::weaponGroupAssignment, NetworkId(5), "ignored");
        CHECK(g_actions.size() == 4 && g_actions[3].first == "weaponGroupAssignment" && g_actions[3].second.empty());
        CHECK(g_enqueued.empty() && g_systemMessages.empty() && g_chat.empty());
    }

    // ---- 3. the ship windows ------------------------------------------------------------------------------------------------------------------------------------------
    void testShipWindows()
    {
        std::printf("-- manageShipComponents / componentDetail\n");
        installSeams();
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        ship->setNetworkId(NetworkId(6001));
        g_objects[6001] = ship;
        ClientObject *plain = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        plain->setNetworkId(NetworkId(6002));
        g_objects[6002] = plain;

        // componentDetail: the piloted ship's id, nothing without a ship
        run(&SC::componentDetail);
        CHECK(g_actions.empty());
        g_playerShip = ship;
        run(&SC::componentDetail, NetworkId(1234));                          // the target is ignored
        CHECK(g_actions.size() == 1 && g_actions[0].first == "shipComponentDetail" && g_actions[0].second == "6001");

        // manageShipComponents: a ship target
        resetRecords();
        run(&SC::manageShipComponents, NetworkId(6001));
        CHECK(g_actions.size() == 1 && g_actions[0].first == "manageShipComponents" && g_actions[0].second == "6001");
        // no target: the piloted ship
        resetRecords();
        run(&SC::manageShipComponents);
        CHECK(g_actions.size() == 1 && g_actions[0].second == "6001");
        // no target and no piloted ship: the invalid id finds no object
        resetRecords();
        g_playerShip = nullptr;
        run(&SC::manageShipComponents);
        CHECK(g_actions.empty());
        // an unknown id; a client object that is neither a ship nor a ship control device (game object type 0x80a)
        run(&SC::manageShipComponents, NetworkId(9999));
        run(&SC::manageShipComponents, NetworkId(6002));
        CHECK(g_actions.empty());
        CHECK(g_systemMessages.empty() && g_enqueued.empty());

        delete plain;
        delete ship;
        delete t;
    }

    // ---- 4. the booster -----------------------------------------------------------------------------------------------------------------------------------------------
    void testBooster()
    {
        std::printf("-- boosterToggle\n");
        installSeams();
        StringTables tables;
        tables["space/space_interaction"]["booster_pilot_only"] = "Only the pilot can use the booster.";
        tables["space/space_interaction"]["no_booster"] = "This ship has no booster.";
        installLocalization(tables);

        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;

        run(&SC::boosterToggle);                                             // no piloted ship
        CHECK_EQ(g_systemMessages.size(), static_cast<size_t>(1));
        CHECK(g_systemMessages.size() == 1 && g_systemMessages[0] == "Only the pilot can use the booster.");
        g_playerShip = ship;
        run(&SC::boosterToggle);                                             // a ship without a booster
        CHECK(g_systemMessages.size() == 2 && g_systemMessages[1] == "This ship has no booster.");
        CHECK(g_enqueued.empty());

        // a booster is installed: the multiplayer branch asks the server (boosterOn while it is off, boosterOff while it is on)
        ship->clientSetComponentCrc(ShipChassisSlotType::SCST_booster, 0x1234abcdu);
        CHECK(ship->isSlotInstalled(ShipChassisSlotType::SCST_booster));
        CHECK(!ship->isBoosterActive());
        run(&SC::boosterToggle);
        CHECK_EQ(g_enqueued.size(), static_cast<size_t>(1));
        CHECK(g_enqueued.size() == 1 && g_enqueued[0].hash == SC::commandHashBoosterOn() && g_enqueued[0].target == 0 && g_enqueued[0].params.empty());
        CHECK(!ship->isBoosterActive());                                     // the server answers, the client does not toggle
        ship->clientSetComponentActive(ShipChassisSlotType::SCST_booster, true);
        run(&SC::boosterToggle);
        CHECK(g_enqueued.size() == 2 && g_enqueued[1].hash == SC::commandHashBoosterOff());
        CHECK(g_systemMessages.size() == 2);

        // the single player branch toggles the component itself
        g_enqueued.clear();
        g_singlePlayer = true;
        run(&SC::boosterToggle);
        CHECK(!ship->isBoosterActive());                                     // it was on: now off
        run(&SC::boosterToggle);
        CHECK(ship->isBoosterActive());
        CHECK(g_enqueued.empty());

        delete ship;
        delete t;
    }

    // ---- 5. the throttle and matchSpeed -------------------------------------------------------------------------------------------------------------------------------
    void testThrottle()
    {
        std::printf("-- throttle / matchSpeed\n");
        installSeams();
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        ShipObject *target = nullptr;
        ClientShipObjectTemplate *targetTemplate = nullptr;
        target = makeShip(targetTemplate);
        target->setNetworkId(NetworkId(6101));
        g_objects[6101] = target;

        // no creature: nothing at all
        g_hasCreature = false;
        run(&SC::throttle, NetworkId::cms_invalid, "0.5");
        run(&SC::matchSpeed, NetworkId(6101));
        CHECK(g_chat.empty() && g_systemMessages.empty());
        g_hasCreature = true;

        // not piloting a ship
        run(&SC::throttle);
        CHECK(g_systemMessages.size() == 1 && g_systemMessages[0] == "(debug) You must be piloting a ship to use the throttle.");
        run(&SC::matchSpeed, NetworkId(6101));
        CHECK(g_systemMessages.size() == 2 && g_systemMessages[1] == "(debug) You must be piloting a ship to use the throttle.");
        CHECK(g_chat.empty());

        // a ship without a player controller: the dynamic cast fails, nothing happens
        g_creatureShip = ship;
        resetRecords();
        run(&SC::throttle, NetworkId::cms_invalid, "0.5");
        run(&SC::matchSpeed, NetworkId(6101));
        CHECK(g_chat.empty() && g_systemMessages.empty());

        PlayerShipController *controller = new PlayerShipController(ship);
        ship->setController(controller);
        run(&SC::throttle);                                                  // no parameter: shows the position
        CHECK(g_chat.size() == 1 && g_chat[0] == "(debug) Throttle: [ 0.00]");
        run(&SC::throttle, NetworkId::cms_invalid, "0.75");
        CHECK(sameBits(controller->getThrottlePosition(), 0.75f));
        CHECK(g_chat.size() == 2 && g_chat[1] == "(debug) Throttle: [ 0.75]");
        run(&SC::throttle, NetworkId::cms_invalid, "2");                    // clamped to 1
        CHECK(sameBits(controller->getThrottlePosition(), 1.0f));
        CHECK(g_chat[2] == "(debug) Throttle: [ 1.00]");
        run(&SC::throttle, NetworkId::cms_invalid, "-3");
        CHECK(sameBits(controller->getThrottlePosition(), 0.0f));
        CHECK(g_chat[3] == "(debug) Throttle: [ 0.00]");
        run(&SC::throttle, NetworkId::cms_invalid, "0.004");                // below 0.01: 0
        CHECK(sameBits(controller->getThrottlePosition(), 0.0f));
        run(&SC::throttle, NetworkId::cms_invalid, "0.5");
        CHECK(g_chat.back() == "(debug) Throttle: [ 0.50]");
        CHECK(g_systemMessages.empty());

        // matchSpeed: a target that is not a ship (an unknown id)
        g_chat.clear();
        run(&SC::matchSpeed, NetworkId(9999));
        CHECK(g_chat.size() == 1 && g_chat[0] == "(unlocalized) You must have a ship targeted to matchSpeed.");
        // a ship target: the controller matches (a ship without engines has no maximum speed: the throttle stays), no message
        g_chat.clear();
        run(&SC::matchSpeed, NetworkId(6101));
        CHECK(g_chat.empty() && g_systemMessages.empty());
        CHECK(sameBits(controller->getThrottlePosition(), 0.5f));

        delete ship;                                                         // deletes the controller
        delete target;
        delete t;
        delete targetTemplate;
    }

    // ---- 6. the autopilot to a waypoint -------------------------------------------------------------------------------------------------------------------------------
    void testAutopilot()
    {
        std::printf("-- waypointAutopilot\n");
        installSeams();
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        ClientObjectTemplate *waypointTemplate = new ClientObjectTemplate("object/waypoint/test/shared_x.iff");
        ClientWaypointObject *waypoint = new ClientWaypointObject(waypointTemplate);
        waypoint->setNetworkId(NetworkId(6201));
        g_objects[6201] = waypoint;
        g_objects[6202] = ship;

        run(&SC::waypointAutopilot, NetworkId(6201));                        // not piloting
        CHECK(g_systemMessages.size() == 1 && g_systemMessages[0] == "(debug) You must be piloting a ship to use the autopilot.");

        g_playerShip = ship;
        resetRecords();
        run(&SC::waypointAutopilot, NetworkId(6201));                        // no player controller
        CHECK(g_systemMessages.empty());

        PlayerShipController *controller = new PlayerShipController(ship);
        ship->setController(controller);
        run(&SC::waypointAutopilot, NetworkId(9999));                        // no such object
        run(&SC::waypointAutopilot, NetworkId(6202));                        // an object that is no waypoint
        CHECK(g_systemMessages.empty());
        CHECK(!controller->isAutoPilotEngaged());

        // the waypoint's planet (none) is not the zone: refused
        run(&SC::waypointAutopilot, NetworkId(6201));
        CHECK(waypoint->getPlanetName().empty());
        CHECK(g_systemMessages.size() == 1 && g_systemMessages[0] == "(debug) You cannot autopilot to a different space zone.");
        CHECK(!controller->isAutoPilotEngaged());
        CHECK(!waypoint->isWaypointActive());

        // the same zone: the autopilot engages to the waypoint's location and the waypoint is activated
        g_scene = "";
        resetRecords();
        run(&SC::waypointAutopilot, NetworkId(6201));
        CHECK(g_systemMessages.empty());
        CHECK(controller->isAutoPilotEngaged());
        CHECK(waypoint->isWaypointActive());

        delete waypoint;
        delete waypointTemplate;
        delete ship;
        delete t;
    }

    // ---- 7. the wings -------------------------------------------------------------------------------------------------------------------------------------------------
    void testWings()
    {
        std::printf("-- openCloseWings\n");
        installSeams();
        // a ship whose template has no wings: nothing happens
        ClientShipObjectTemplate *plainTemplate = nullptr;
        ShipObject *plain = makeShip(plainTemplate);
        CHECK(plain != nullptr && !plain->hasWings());
        g_creatureShip = plain;
        run(&SC::openCloseWings);
        CHECK(g_enqueued.empty() && !plain->wingsOpened());
        g_singlePlayer = true;
        run(&SC::openCloseWings);
        CHECK(!plain->wingsOpened());

        // a ship with wings (the hasWings parameter of the shared ship template)
        ClientShipObjectTemplate *t = makeWingedTemplate();
        ShipObject *ship = dynamic_cast<ShipObject *>(t->createObject());
        CHECK(ship != nullptr);
        if (ship)
        {
            CHECK(ship->hasWings());
            g_creatureShip = ship;
            g_singlePlayer = false;
            resetRecords();
            run(&SC::openCloseWings);                                        // closed: ask the server to open them
            CHECK(g_enqueued.size() == 1 && g_enqueued[0].hash == SC::commandHashOpenWings() && g_enqueued[0].target == 0 && g_enqueued[0].params.empty());
            CHECK(!ship->wingsOpened());
            ship->setCondition(ShipObject::C_wingsOpened);
            run(&SC::openCloseWings);                                        // open: ask the server to close them
            CHECK(g_enqueued.size() == 2 && g_enqueued[1].hash == SC::commandHashCloseWings());
            CHECK(ship->wingsOpened());

            g_singlePlayer = true;                                           // single player: the condition bit is toggled directly
            g_enqueued.clear();
            run(&SC::openCloseWings);
            CHECK(!ship->wingsOpened());
            run(&SC::openCloseWings);
            CHECK(ship->wingsOpened());
            CHECK(g_enqueued.empty());

            g_hasCreature = false;                                           // no creature: nothing
            run(&SC::openCloseWings);
            CHECK(ship->wingsOpened());
            g_hasCreature = true;
            g_creatureShip = nullptr;                                        // not piloting: nothing
            run(&SC::openCloseWings);
            CHECK(ship->wingsOpened());
        }
        delete ship;
        delete t;
        delete plain;
        delete plainTemplate;
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpObjectEnvironment();
    CommandCppFuncs::install();
    testBindings();
    testWindows();
    testShipWindows();
    testBooster();
    testThrottle();
    testAutopilot();
    testWings();
    std::printf("w23_05_command_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
