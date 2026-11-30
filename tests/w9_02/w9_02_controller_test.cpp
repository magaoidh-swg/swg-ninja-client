// w9_02_controller_test.cpp -- the creature part of the controller messages: CreatureController::handleMessage (0x13b sit on object, 0x166 flourish, 0x229 / 0x22a buffs),
// PlayerObject::setBiography, CuiInventoryManager::itemIsEquipped / canPotentiallyEquip / findLeastOccupiedArrangementForEquipping
// and the wire bridge queue data of those messages.
//
// Expectations are hand derived from the original's behaviour, never from this implementation:
//   * sit on object: the closest chair sets the chair animation flag (+0x8d9) and starts the sit script, no chair gives the visual posture 8; the buff messages read the
//     id at +4 and the duration (a float) at +8; the flourish the int at +4,
//   * findLeastOccupiedArrangementForEquipping: the arrangement whose slots hold the fewest objects wins (each object counted once by max(volume, 1)), ties go to the fewer slots, the first of equal ones
//     stays; an empty single slot arrangement ends the search.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientPlayerObjectTemplate.h"
#include "ContainedByProperty.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "ControllerWirePayload.h"
#include "Crc.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "CuiInventoryManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MessageQueueDataCreature.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // ---- environment (the set up of the player control tests) ---------------------------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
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
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
    }

    Archive::ByteStream makeCreo4()
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, 5.376f);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.549f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    struct Creature
    {
        ClientCreatureObjectTemplate *tmpl;
        CreatureObject *creature;
        CreatureController *controller;
        Creature() : tmpl(0), creature(0), controller(0) {}
    };

    Creature makeCreature(int64_t id)
    {
        Creature c;
        c.tmpl = new ClientCreatureObjectTemplate("object/creature/test/shared_w9_02.iff");
        c.creature = dynamic_cast<CreatureObject *>(c.tmpl->createObject());
        c.creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4();
        Archive::ReadIterator ri = np.begin();
        c.creature->beginBaselines();
        c.creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        c.creature->endBaselines();
        c.controller = new CreatureController(c.creature);
        c.creature->setController(c.controller);
        idMap()[id] = c.creature;
        return c;
    }
    void destroy(Creature &c)
    {
        idMap().erase(c.creature->getNetworkId().getValue());
        delete c.creature;
        delete c.tmpl;
        c = Creature();
    }

    // ---- the creature messages ----------------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_log;
    Object *g_chair = 0;

    Object *findChair(const NetworkId &cell, const Vector &position)
    {
        char text[128];
        std::snprintf(text, sizeof(text), "findChair %lld %.1f %.1f %.1f", static_cast<long long>(cell.getValue()), static_cast<double>(position.x), static_cast<double>(position.y),
                      static_cast<double>(position.z));
        g_log.push_back(text);
        return g_chair;
    }
    void sitOnChair(Object &creature, Object &chair)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "sit %lld on %lld", static_cast<long long>(creature.getNetworkId().getValue()), static_cast<long long>(chair.getNetworkId().getValue()));
        g_log.push_back(text);
    }
    void flourish(Object &creature, int id)
    {
        g_log.push_back("flourish " + std::to_string(creature.getNetworkId().getValue()) + " " + std::to_string(id));
    }
    void addModifier(uint32_t id, float duration) { g_log.push_back("addModifier " + std::to_string(id) + " " + std::to_string(static_cast<double>(duration))); }
    void removeModifier(uint32_t id) { g_log.push_back("removeModifier " + std::to_string(id)); }

    void testCreatureMessages()
    {
        std::printf("-- CreatureController::handleMessage: sit on object, flourish, buffs\n");
        CreatureBuildingExternals::resetHooks();
        CreatureBuildingExternals::Hooks &h = CreatureBuildingExternals::hooks();
        h.findClosestChair = &findChair;
        h.sitCreatureOnChair = &sitOnChair;
        h.queueFlourish = &flourish;
        h.addModifier = &addModifier;
        h.removeModifier = &removeModifier;
        Creature c = makeCreature(77);
        ClientObjectTemplate *chairTemplate = new ClientObjectTemplate("object/tangible/test/shared_chair.iff");
        ClientObject *chair = new ClientObject(chairTemplate);
        chair->setNetworkId(NetworkId(900));

        // 0x13b without a chair: the visual posture becomes sitting (8), nothing else
        g_chair = 0;
        CHECK(c.creature->getVisualPosture() != CreatureObject::P_sitting);
        MessageQueueDataSitOnObject sit(NetworkId(5), Vector(1.0f, 2.0f, 3.0f));
        c.controller->handleMessage(0x13b, 0.0f, &sit, 0);
        CHECK_EQ(g_log.size(), static_cast<size_t>(1));
        CHECK(!g_log.empty() && g_log[0] == "findChair 5 1.0 2.0 3.0");
        CHECK_EQ(c.creature->getVisualPosture(), static_cast<uint8_t>(CreatureObject::P_sitting));
        CHECK(!c.creature->isSittingOnChairAnimation());
        g_log.clear();

        // with a chair: the chair animation flag is set and the sit script starts; the posture is left to the script
        c.creature->setVisualPosture(CreatureObject::P_upright);
        g_chair = chair;
        c.controller->handleMessage(0x13b, 0.0f, &sit, 0);
        CHECK_EQ(g_log.size(), static_cast<size_t>(2));
        CHECK(g_log.size() == 2 && g_log[1] == "sit 77 on 900");
        CHECK(c.creature->isSittingOnChairAnimation());
        CHECK_EQ(c.creature->getVisualPosture(), static_cast<uint8_t>(CreatureObject::P_upright));
        g_log.clear();
        c.creature->setSittingOnChairAnimation(false);

        // no data, the wrong class: nothing
        c.controller->handleMessage(0x13b, 0.0f, 0, 0);
        MessageQueueDataInt wrong(4);
        c.controller->handleMessage(0x13b, 0.0f, &wrong, 0);
        CHECK(g_log.empty());

        // 0x166: the flourish id at +4 goes to PlayerMusicManager::queueFlourish with the owner creature
        MessageQueueDataInt flourishData(6);
        c.controller->handleMessage(0x166, 0.0f, &flourishData, 0);
        CHECK(g_log.size() == 1 && g_log[0] == "flourish 77 6");
        g_log.clear();
        c.controller->handleMessage(0x166, 0.0f, 0, 0);
        CHECK(g_log.empty());

        // 0x229 / 0x22a: the modifier id at +4, the duration at +8
        MessageQueueDataAddBuff add(0xCAFEu, 12.5f);
        c.controller->handleMessage(0x229, 0.0f, &add, 0);
        CHECK(g_log.size() == 1 && g_log[0] == "addModifier 51966 12.500000");
        g_log.clear();
        MessageQueueDataRemoveBuff remove(0xCAFEu);
        c.controller->handleMessage(0x22a, 0.0f, &remove, 0);
        CHECK(g_log.size() == 1 && g_log[0] == "removeModifier 51966");
        g_log.clear();
        c.controller->handleMessage(0x229, 0.0f, 0, 0);
        c.controller->handleMessage(0x22a, 0.0f, 0, 0);
        CHECK(g_log.empty());

        // the posture message still works (0x131: the posture byte at +4)
        MessageQueueDataPosture posture(CreatureObject::P_prone, false);
        c.controller->handleMessage(0x131, 0.0f, &posture, 0);
        CHECK_EQ(c.creature->getVisualPosture(), static_cast<uint8_t>(CreatureObject::P_prone));

        delete chair;
        delete chairTemplate;
        destroy(c);
        CreatureBuildingExternals::resetHooks();
    }

    void testQueueDataOfTheCreatureMessages()
    {
        std::printf("-- the wire bridge builds the creature queue classes\n");
        {
            SitOnObjectData wire(0x13b);
            wire.chair = 4242;
            wire.x = 1.5f;
            wire.y = -2.0f;
            wire.z = 9.0f;
            const ObjControllerMessage message(0x0b, 1, std::shared_ptr<ControllerMessageData>(new SitOnObjectData(wire)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
            const MessageQueueDataSitOnObject *const sit = dynamic_cast<const MessageQueueDataSitOnObject *>(data.get());
            CHECK(sit != 0);
            if (sit)
            {
                CHECK_EQ(sit->getCell().getValue(), 4242);
                CHECK(sit->getPosition().x == 1.5f && sit->getPosition().y == -2.0f && sit->getPosition().z == 9.0f);
            }
        }
        {
            GenericIntData wire(0x166);
            wire.value = 7;
            const ObjControllerMessage message(0x0b, 1, std::shared_ptr<ControllerMessageData>(new GenericIntData(wire)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
            const MessageQueueDataInt *const flourishData = dynamic_cast<const MessageQueueDataInt *>(data.get());
            CHECK(flourishData != 0 && flourishData->getValue() == 7);
            // the same payload class under another id (0x14d, set cover) stays a wire payload
            GenericIntData other(0x14d);
            other.value = 7;
            const ObjControllerMessage otherMessage(0x0b, 1, std::shared_ptr<ControllerMessageData>(new GenericIntData(other)), 0);
            std::unique_ptr<MessageQueue::Data> otherData(ControllerWireBridge::makeQueueData(otherMessage));
            CHECK(dynamic_cast<const MessageQueueWirePayload *>(otherData.get()) != 0);
        }
        {
            AddBuffData wire(0x229);
            wire.buffCrc = 0x12345678u;
            const float duration = 30.25f;
            std::memcpy(&wire.value, &duration, sizeof(duration));
            const ObjControllerMessage message(0x0b, 1, std::shared_ptr<ControllerMessageData>(new AddBuffData(wire)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
            const MessageQueueDataAddBuff *const buff = dynamic_cast<const MessageQueueDataAddBuff *>(data.get());
            CHECK(buff != 0 && buff->getModifierId() == 0x12345678u && buff->getDuration() == 30.25f);
            RemoveBuffData removeWire;
            removeWire.buffCrc = 0x9abcdef0u;
            const ObjControllerMessage removeMessage(0x0b, 1, std::shared_ptr<ControllerMessageData>(new RemoveBuffData(removeWire)), 0);
            std::unique_ptr<MessageQueue::Data> removeData(ControllerWireBridge::makeQueueData(removeMessage));
            const MessageQueueDataRemoveBuff *const removed = dynamic_cast<const MessageQueueDataRemoveBuff *>(removeData.get());
            CHECK(removed != 0 && removed->getModifierId() == 0x9abcdef0u);
        }
    }

    // ---- PlayerObject::setBiography -----------------------------------------------------------------------------------------------------------------------
    struct CommandSent
    {
        uint32_t crc;
        int64_t target;
        std::string params;
    };
    std::vector<CommandSent> g_commands;
    void enqueueCommand(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        CommandSent sent;
        sent.crc = crc;
        sent.target = target.getValue();
        for (char16_t ch : params)
            sent.params.push_back(static_cast<char>(ch));
        g_commands.push_back(sent);
    }

    void testBiography()
    {
        std::printf("-- PlayerObject::setBiography / setBiographyRetrieved\n");
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().enqueueCommand = &enqueueCommand;
        ClientPlayerObjectTemplate *tmpl = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        PlayerObject *player = dynamic_cast<PlayerObject *>(tmpl->createObject());
        CHECK(player != 0);
        if (!player)
            return;
        CHECK(!player->isBiographyRetrieved());
        CHECK(player->getBiography().empty());
        g_commands.clear();
        // the local player's changed text goes to the server as the command setBiography with the text as its parameter and no target
        player->setBiography(u"A smuggler", true);
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, Crc::normalizeAndCalculate("setBiography"));
            CHECK_EQ(g_commands[0].target, 0);
            CHECK(g_commands[0].params == "A smuggler");
        }
        CHECK(player->getBiography() == u"A smuggler");
        // the same text again: nothing is sent; another player's biography (sendToServer false) is only stored
        player->setBiography(u"A smuggler", true);
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        player->setBiography(u"A bounty hunter", false);
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        CHECK(player->getBiography() == u"A bounty hunter");
        // a different text of the same length is a change too
        player->setBiography(u"A bounty hunteR", true);
        CHECK_EQ(g_commands.size(), static_cast<size_t>(2));
        player->setBiographyRetrieved(true);
        CHECK(player->isBiographyRetrieved());
        delete player;
        delete tmpl;
        ClientObjectExternals::resetHooks();
    }

    ClientObjectTemplate *g_objectTemplate = 0;
    int64_t g_nextId = 3000;

    ClientObject *makeObject()
    {
        ClientObject *object = new ClientObject(g_objectTemplate);
        object->setNetworkId(NetworkId(g_nextId++));
        NetworkIdManager::addObject(*object);
        object->addProperty(*new ContainedByProperty(*object, nullptr));
        return object;
    }
    void drop(ClientObject *object)
    {
        NetworkIdManager::removeObject(*object);
        delete object;
    }

    // an item that can go into the given slots, one arrangement per list
    ClientObject *makeItem(const std::vector<std::vector<const char *> > &arrangements)
    {
        ClientObject *item = makeObject();
        SlottedContainmentProperty *const containment = new SlottedContainmentProperty(*item);
        item->addProperty(*containment);
        for (size_t a = 0; a < arrangements.size(); ++a)
        {
            SlottedContainmentProperty::SlotArrangement arrangement;
            for (size_t s = 0; s < arrangements[a].size(); ++s)
                arrangement.push_back(SlotIdManager::findSlotId(arrangements[a][s]));
            containment->addArrangement(arrangement);
        }
        return item;
    }

    bool putInSlot(ClientObject *creature, ClientObject *item, int arrangement)
    {
        SlottedContainer *const container = static_cast<SlottedContainer *>(creature->getSlottedContainerProperty());
        Container::ContainerErrorCode error = Container::CEC_Success;
        return container->add(*item, arrangement, error);
    }

    void testEquipQueries()
    {
        std::printf("-- CuiInventoryManager::itemIsEquipped / canPotentiallyEquip / findLeastOccupiedArrangementForEquipping\n");
        g_objectTemplate = new ClientObjectTemplate("object/test/shared_w9_02_equip.iff");
        ClientObject *wearer = makeObject();
        std::vector<SlotId> slots;
        slots.push_back(SlotIdManager::findSlotId("hold_r"));
        slots.push_back(SlotIdManager::findSlotId("hp_hold_l"));
        wearer->addProperty(*new SlottedContainer(*wearer, slots));
        ClientObject *const bystander = makeObject();   // no slotted container

        // a one handed weapon: right hand (arrangement 0) or left hand (arrangement 1)
        std::vector<std::vector<const char *> > oneHanded(2);
        oneHanded[0].push_back("hold_r");
        oneHanded[1].push_back("hp_hold_l");
        ClientObject *const sword = makeItem(oneHanded);
        CHECK(CuiInventoryManager::canPotentiallyEquip(*sword, *wearer));
        CHECK(!CuiInventoryManager::canPotentiallyEquip(*sword, *bystander));
        CHECK(!CuiInventoryManager::itemIsEquipped(*sword, *wearer));

        int arrangement = -1;
        int occupancy = -1;
        // empty hands: the first arrangement that holds nothing in one slot ends the search
        CHECK(CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*sword, *wearer, arrangement, occupancy));
        CHECK_EQ(arrangement, 0);
        CHECK_EQ(occupancy, 0);
        CHECK(!CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*sword, *bystander, arrangement, occupancy));

        // something in the right hand (volume 5): the left hand is the least occupied
        ClientObject *const rifle = makeItem(oneHanded);
        rifle->setVolumeClientSideOnly(5);
        CHECK(putInSlot(wearer, rifle, 0));
        CHECK(CuiInventoryManager::itemIsEquipped(*rifle, *wearer));
        CHECK(!CuiInventoryManager::itemIsEquipped(*rifle, *bystander));
        CHECK(CuiInventoryManager::canPotentiallyEquip(*sword, *wearer));
        CHECK(CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*sword, *wearer, arrangement, occupancy));
        CHECK_EQ(arrangement, 1);
        CHECK_EQ(occupancy, 0);

        // both hands occupied: volume 5 against volume 1 (a volume below 2 counts as 1): the left hand
        ClientObject *const dagger = makeItem(oneHanded);
        dagger->setVolumeClientSideOnly(1);
        CHECK(putInSlot(wearer, dagger, 1));
        CHECK(CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*sword, *wearer, arrangement, occupancy));
        CHECK_EQ(arrangement, 1);
        CHECK_EQ(occupancy, 1);

        // equal occupancy: the first arrangement stays (the strict comparison)
        dagger->setVolumeClientSideOnly(5);
        CHECK(CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*sword, *wearer, arrangement, occupancy));
        CHECK_EQ(arrangement, 0);
        CHECK_EQ(occupancy, 5);

        // a two handed item holds the same objects in both slots: each object counts once; a single slot arrangement of the same weight wins on the slot count
        std::vector<std::vector<const char *> > twoHanded(2);
        twoHanded[0].push_back("hold_r");
        twoHanded[0].push_back("hp_hold_l");
        twoHanded[1].push_back("hold_r");
        ClientObject *const staff = makeItem(twoHanded);
        CHECK(CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*staff, *wearer, arrangement, occupancy));
        CHECK_EQ(arrangement, 1);   // right hand only: 5; both hands 5 + 5 = 10
        CHECK_EQ(occupancy, 5);

        // an item without a slotted containment cannot be equipped
        ClientObject *const rock = makeObject();
        CHECK(!CuiInventoryManager::findLeastOccupiedArrangementForEquipping(*rock, *wearer, arrangement, occupancy));
        CHECK(!CuiInventoryManager::canPotentiallyEquip(*rock, *wearer));

        drop(rock);
        drop(staff);
        drop(sword);
        // the equipped items are owned by the container objects of the test; they go with the wearer
        drop(bystander);
        delete g_objectTemplate;
        g_objectTemplate = 0;
        (void)rifle;
        (void)dagger;
        (void)wearer;
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    setUpEnvironment();
    FoundationDebug::setReportSink([](int, const char *) {});
    testCreatureMessages();
    testQueueDataOfTheCreatureMessages();
    testBiography();
    testEquipQueries();
    std::printf("w9_02_controller_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
