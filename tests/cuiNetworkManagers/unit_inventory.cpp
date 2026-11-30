// unit_inventory.cpp -- CuiInventoryManager.
#include "NmTestSupport.h"

#include "ClientLoginMessages.h"
#include "Crc.h"
#include "CuiInventoryManager.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "NetworkIdArchive.h"
#include "Object.h"
#include "Receiver.h"
#include "Transceiver.h"

namespace nm
{
    namespace
    {
        typedef CuiInventoryManager CIM;

        template <typename Msg>
        struct Sink
        {
            MessageDispatch::Callback callback;
            std::vector<typename Msg::Payload> got;
            Sink() { callback.connect(*this, &Sink::on, static_cast<Msg *>(nullptr)); }
            void on(const typename Msg::Payload &p) { got.push_back(p); }
        };

        // fake objects: distinct addresses, never dereferenced (only TestHost looks at them)
        struct Fake
        {
            alignas(16) char storage[32];
            ClientObject &object() { return *reinterpret_cast<ClientObject *>(storage); }
            const Object *base() { return static_cast<const Object *>(reinterpret_cast<ClientObject *>(storage)); }
        };

        void deliverOpened(int sequence, int64_t container, const std::string &slot)
        {
            typedef std::pair<NetworkId, std::string> ContainerIdentifier;
            typedef std::pair<int, ContainerIdentifier> Payload;
            const GenericValueTypeMessage<Payload> message("OpenedContainerMessage", Payload(sequence, ContainerIdentifier(NetworkId(container), slot)));
            const GameMessageEnvelope envelope(message);
            MessageDispatch::Emitter emitter;
            CIM::getReceiver()->receiveMessage(emitter, envelope);
        }
    }

    void testInventory()
    {
        std::printf("-- CuiInventoryManager\n");
        installLocalization(std::map<std::string, std::map<std::string, std::string> >());
        TestHost host;
        CuiManagersHost::setHost(&host);

        Fake chest, bag, sword, creature, inventory, datapad, appearance, other, innerBag;
        auto reg = [&](Fake &f, int64_t id, const char *name) {
            host.objectIds[f.storage] = NetworkId(id);
            host.objectNames[f.storage] = name;
            host.objectsById[id] = &f.object();
        };
        reg(chest, 11, "Chest");
        reg(bag, 12, "Bag");
        reg(sword, 13, "Sword");
        reg(creature, 20, "Player");
        reg(inventory, 21, "Inventory");
        reg(datapad, 22, "Datapad");
        reg(appearance, 23, "Appearance");
        reg(other, 24, "Other");
        reg(innerBag, 25, "Inner bag");
        host.playerCreatureObject = creature.base();
        host.inventoryObject = inventory.base();
        host.datapadObject = datapad.base();
        host.appearanceObject = appearance.base();
        host.playerObjectId = 20;
        // containment: sword -> bag -> chest (a world container); innerBag -> inventory -> creature; held -> creature (equipped)
        host.containedBy[sword.storage] = bag.base();
        host.containedBy[bag.storage] = chest.base();
        host.containedBy[innerBag.storage] = inventory.base();
        host.containedBy[inventory.storage] = creature.base();
        host.containedBy[datapad.storage] = creature.base();
        host.containedBy[appearance.storage] = creature.base();

        CIM::resetForTest();
        CIM::install();
        CHECK(CIM::isInstalled() && CIM::getReceiver() != nullptr, "installed");
        Sink<CIM::Messages::ItemOpenRequest> opened;
        Sink<CIM::Messages::ItemOpenRequestNewWindow> openedNew;
        Sink<CIM::Messages::ItemCloseAllInstances> closedAll;
        Sink<CIM::Messages::SplitContainer> split;

        // ---- the container graph ----------------------------------------------------------------------------------------------------------------------------
        CHECK(CIM::isNestedInContainer(sword.object(), chest.object()) && CIM::isNestedInContainer(sword.object(), bag.object()) && !CIM::isNestedInContainer(chest.object(), sword.object()) &&
                  !CIM::isNestedInContainer(sword.object(), sword.object()) && !CIM::isNestedInContainer(sword.object(), other.object()),
              "isNestedInContainer");
        const Object *immediate = reinterpret_cast<const Object *>(1);
        CHECK(CIM::isNestedInContainer(sword.object(), chest.object(), &immediate) && immediate == bag.base(), "...with the sub container directly below the container");
        CHECK(!CIM::isNestedInContainer(sword.object(), other.object(), &immediate) && immediate == nullptr, "...cleared when not nested");
        host.containedBy[chest.storage] = sword.base();      // a cycle
        CHECK(!CIM::isNestedInContainer(sword.object(), other.object()), "a containment cycle ends the walk");
        host.containedBy.erase(chest.storage);

        CHECK(CIM::isNestedInventory(innerBag.object()) && !CIM::isNestedInventory(sword.object()) && !CIM::isNestedInventory(inventory.object()), "isNestedInventory (the inventory itself is not nested in itself)");
        CHECK(!CIM::isNestedDatapad(innerBag.object()), "isNestedDatapad");
        CHECK(CIM::isNestedInventory(innerBag.object(), creature.base()), "explicit owner");
        CHECK(!CIM::isNestedEquipped(innerBag.object()) && !CIM::isNestedEquipped(sword.object()), "inventory content is not equipment, a world object neither");
        CHECK(!CIM::isNestedEquipped(inventory.object()) && CIM::isNestedEquipped(inventory.object(), nullptr, true), "the special objects return the special value");
        host.containedBy[other.storage] = creature.base();   // directly held by the creature
        CHECK(CIM::isNestedEquipped(other.object()), "a directly carried object is equipment");
        CHECK(CIM::isOnCreature(innerBag.object()) && CIM::isOnCreature(other.object()) && CIM::isOnCreature(inventory.object()) && !CIM::isOnCreature(sword.object()), "isOnCreature: inventory, equipment, the special containers; not a world object");
        host.playerCreatureObject = nullptr;
        CHECK(!CIM::isOnCreature(innerBag.object()) && !CIM::isNestedEquipped(other.object()), "no player creature: false");
        host.playerCreatureObject = creature.base();
        CHECK(CIM::isPlayerInventory(*inventory.base()) && !CIM::isPlayerInventory(*datapad.base()), "isPlayerInventory");

        // ---- requesting a container --------------------------------------------------------------------------------------------------------------------------
        const uint32_t openHash = Crc::normalizeAndCalculate("openContainer");
        CIM::requestItemOpen(chest.object(), "slot1", 5, 6, false, false);
        CHECK(host.commands.size() == 1 && host.commands[0].hash == openHash && host.commands[0].target == 11 && host.commands[0].params == W("1 slot1") && opened.got.empty(),
              "a container the client does not observe yet: openContainer \"<sequence> <slot>\"");
        CIM::handleItemOpen(chest.object(), "slot1", 0, 0, false, 1);
        CHECK(CIM::getContainerReferenceCount(NetworkId(11)) == 1 && opened.got.size() == 1 && opened.got[0].first == &chest.object() && opened.got[0].second == "slot1" && openedNew.got.empty(),
              "the server's answer counts a reference and asks the window to open");
        host.commands.clear();
        CIM::requestItemOpen(chest.object(), "slot1", 5, 6, true, false);
        CHECK(host.commands.empty() && openedNew.got.size() == 1 && CIM::getContainerReferenceCount(NetworkId(11)) == 2, "already observed: opened in a new window at once, no command");
        CIM::requestItemOpen(innerBag.object(), "", 0, 0, false, false);
        CHECK(host.commands.empty() && opened.got.size() == 2 && CIM::getContainerReferenceCount(NetworkId(25)) == 1, "objects on the creature need no command");
        host.offline = true;
        CIM::requestItemOpen(bag.object(), "s", 0, 0, false, false);
        CHECK(host.commands.empty() && CIM::getContainerReferenceCount(NetworkId(12)) == 1, "offline mode opens directly");
        host.offline = false;

        // an ignored result
        host.commands.clear();
        const int before = CIM::getLastSequenceForTest();
        CIM::requestItemOpen(other.object(), "x", 0, 0, false, false);   // other is on the creature: handled directly, so use a world object
        CIM::requestItemOpen(sword.object(), "ign", 0, 0, false, true);
        CHECK(CIM::getLastSequenceForTest() == before + 2 && CIM::getIgnoredSequenceCount() == 1, "ignoreResult remembers the sequence");
        const size_t openedCount = opened.got.size();
        CIM::handleItemOpen(sword.object(), "ign", 0, 0, false, before + 2);
        CHECK(opened.got.size() == openedCount && CIM::getIgnoredSequenceCount() == 0 && CIM::getContainerReferenceCount(NetworkId(13)) == 0,
              "the ignored answer neither opens a window nor counts a reference (looks at the ignore set first)");
        CIM::handleItemOpen(sword.object(), "ign", 0, 0, false, before + 2);
        CHECK(opened.got.size() == openedCount + 1 && CIM::getContainerReferenceCount(NetworkId(13)) == 1, "the sequence is forgotten after one use");

        // ---- the Listener ------------------------------------------------------------------------------------------------------------------------------------------
        deliverOpened(77, 12, "slotX");
        CHECK(openedNew.got.size() == 2 && openedNew.got[1].first == &bag.object() && openedNew.got[1].second == "slotX" && CIM::getContainerReferenceCount(NetworkId(12)) == 2,
              "OpenedContainerMessage: opened in a new window with the sequence of the message");
        warnings().clear();
        deliverOpened(78, 999, "s");
        CHECK(warned("Received ContainerOpenedMessage for item 999 which does not exist."), "unknown container warns");
        {
            const GameMessageEnvelope closed(MessageDispatch::MessageBase("ClosedContainerMessage").getType(), Archive::ByteStream());
            MessageDispatch::Emitter emitter;
            const size_t n = openedNew.got.size();
            CIM::getReceiver()->receiveMessage(emitter, closed);
            CHECK(openedNew.got.size() == n, "ClosedContainerMessage is ignored");
        }

        // ---- closing -------------------------------------------------------------------------------------------------------------------------------------------------------
        const uint32_t closeHash = Crc::normalizeAndCalculate("closeContainer");
        host.commands.clear();
        CIM::notifyItemClosed(chest.object(), "slot1");
        CHECK(host.commands.empty() && CIM::getContainerReferenceCount(NetworkId(11)) == 1, "one reference left: nothing sent");
        CIM::notifyItemClosed(chest.object(), "slot1");
        CHECK(host.commands.size() == 1 && host.commands[0].hash == closeHash && host.commands[0].target == 11 && host.commands[0].params == W("slot1") &&
                  CIM::getContainerReferenceCount(NetworkId(11)) == 0,
              "the last reference gone: closeContainer with the slot name");
        host.commands.clear();
        warnings().clear();
        CIM::notifyItemClosed(chest.object(), "slot1");
        CHECK(host.commands.empty() && warned("notifyItemClosed for item [") && warned("] [Chest] with no entry in s_containerRefMap"), "no entry warns (with the object's name)");
        CIM::notifyItemClosed(innerBag.object(), "");
        CHECK(host.commands.empty() && warnings().size() == 1, "objects on the creature are not tracked");
        CIM::closeAllInstancesOfItem(chest.object(), "all");
        CHECK(closedAll.got.size() == 1 && closedAll.got[0].first == &chest.object() && closedAll.got[0].second == "all", "closeAllInstancesOfItem emits");

        // ---- update / reset -------------------------------------------------------------------------------------------------------------------------------------------------
        CHECK(CIM::getContainerReferenceEntryCount() >= 3, "open containers: %d", static_cast<int>(CIM::getContainerReferenceEntryCount()));
        host.log.clear();
        host.objectsById.erase(12);        // the bag disappeared from the world
        CIM::update(0.1f);
        CHECK(CIM::getContainerReferenceCount(NetworkId(12)) == 0 && CIM::getContainerReferenceCount(NetworkId(25)) == 1, "update drops the entries whose object is gone");
        CHECK(!host.log.empty(), "...and alters the others");
        CIM::reset();
        CHECK(CIM::getContainerReferenceEntryCount() == 0, "reset clears the references");

        // ---- destroy -------------------------------------------------------------------------------------------------------------------------------------------------------------
        const uint32_t destroyHash = Crc::normalizeAndCalculate("serverDestroyObject");
        host.commands.clear();
        host.log.clear();
        CIM::destroyObject(NetworkId(404), false);
        CIM::destroyObject(NetworkId(20), false);
        CHECK(host.commands.empty() && host.log.empty(), "an unknown object and the player cannot be destroyed");
        CIM::destroyObject(NetworkId(13), false);
        CHECK(host.commands.size() == 1 && host.commands[0].hash == destroyHash && host.commands[0].target == 13 && host.commands[0].params == W("1"), "serverDestroyObject \"1\"");
        host.commands.clear();
        host.confirmDelete = true;
        CIM::destroyObject(NetworkId(13), false);
        CHECK(host.commands.empty() && host.log.size() == 1 && host.log[0].compare(0, 14, "confirmDelete:") == 0, "with the confirmation option a box asks first: [%s]", host.log.empty() ? "-" : host.log[0].c_str());
        CIM::onConfirmDeleteAnswered(false);
        CHECK(host.commands.empty(), "no");
        CIM::onConfirmDeleteAnswered(true);
        CHECK(host.commands.size() == 1 && host.commands[0].target == 13, "yes: destroyed without asking again");
        host.commands.clear();
        CIM::destroyObject(NetworkId(13), true);
        CHECK(host.commands.size() == 1, "confirmed: no box");
        host.commands.clear();
        host.confirmDelete = false;
        host.offline = true;
        host.log.clear();
        CIM::destroyObject(NetworkId(13), false);
        CHECK(host.commands.empty() && host.log.size() == 1 && host.log[0] == "destroyLocal:13", "offline mode destroys locally");
        host.offline = false;

        // ---- split --------------------------------------------------------------------------------------------------------------------------------------------------------------------
        host.log.clear();
        CIM::splitContainer(NetworkId(13));
        CHECK(split.got.empty() && host.log.empty(), "only resource containers can be split");
        host.splittable.insert(13);
        CIM::splitContainer(NetworkId(13));
        CHECK(host.log.size() == 1 && host.log[0] == "page:ResourceSplitter" && split.got.size() == 1 && split.got[0].first == NetworkId(1013) && split.got[0].second == NetworkId(13),
              "the splitter page opens and SplitContainer(container, item) is emitted");

        CIM::remove();
        CHECK(!CIM::isInstalled() && CIM::getReceiver() == nullptr && CIM::getContainerReferenceEntryCount() == 0, "removed");
        CuiManagersHost::setHost(nullptr);
    }
}
