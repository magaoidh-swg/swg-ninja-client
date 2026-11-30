// CuiInventoryManager.h -- the open container bookkeeping of the inventory windows, "what is on the player" queries, and the destroy / split requests.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUIINVENTORYMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUIINVENTORYMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <utility>

class ClientObject;
class Object;
namespace MessageDispatch { class Receiver; }

class CuiInventoryManager
{
public:
    struct Messages
    {
        struct ItemOpenRequest { typedef std::pair<ClientObject *, std::string> Payload; };
        struct ItemOpenRequestNewWindow { typedef std::pair<ClientObject *, std::string> Payload; };
        struct ItemCloseAllInstances { typedef std::pair<ClientObject *, std::string> Payload; };
        struct SplitContainer { typedef std::pair<NetworkId, NetworkId> Payload; };
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver *getReceiver();                // the Listener, for tests
    static void reset();
    static void update(float elapsedTime);

    static void requestItemOpen(ClientObject &obj, const std::string &slotname, int x, int y, bool newWindow, bool ignoreResult);
    static void handleItemOpen(ClientObject &obj, const std::string &slotname, int x, int y, bool newWindow, int sequence);
    static void notifyItemClosed(ClientObject &obj, const std::string &slotname);
    static void closeAllInstancesOfItem(ClientObject &obj, const std::string &slotname);

    static bool isNestedDatapad(const ClientObject &obj, const Object *owner = nullptr);
    static bool isNestedInventory(const ClientObject &obj, const Object *owner = nullptr);
    static bool isNestedEquipped(const ClientObject &obj, const Object *owner = nullptr, bool specialsReturn = false);
    static bool isOnCreature(const ClientObject &obj, const Object *owner = nullptr);
    static bool isNestedInContainer(const ClientObject &obj, const ClientObject &container, const Object **immediateSubContainer = nullptr);
    static bool isPlayerInventory(const Object &obj);

    // the equipment queries.  `creature` is the creature the item would be worn by (the player).
    // the item is contained by the creature directly (ContainedByProperty::getContainedBy == creature)
    static bool itemIsEquipped(const Object &item, const Object &creature);
    // the creature has a slotted container and it has at least one valid arrangement for the item (getValidArrangements(item, list, error, returnOnFirst = true))
    static bool canPotentiallyEquip(const Object &item, const Object &creature);
    // Of the valid arrangements of the item in the creature's slotted container the one whose slots hold the fewest objects (every contained object counted
    // once, by max(volume, 1)), ties broken by the fewest slots; an arrangement that holds nothing in a single slot ends the search.  False when the creature has no
    // slotted container, the item no slotted containment or no arrangement is valid.
    static bool findLeastOccupiedArrangementForEquipping(const Object &item, const Object &creature, int &arrangementIndex, int &occupancy);

    // the transfers.  `obj` is the item, `target` the creature (the player) that wears it.
    // move the item from the creature's equipment into the creature's "inventory" slot object (volume container transfer); false (Warning "could not remove item.")
    // when the transfer failed, false without a warning when the creature has no inventory
    static bool unequipItem(ClientObject &obj, ClientObject &target);
    // findLeastOccupiedArrangementForEquipping, then equipItem(obj, target, arrangement); Warning "somehow could not add the item in the specified arrangement." on failure
    static bool equipItem(ClientObject &obj, ClientObject &target);
    // every object occupying a slot of the arrangement goes to the inventory (to the world at the creature's transform without one), then the item is transferred
    // into the slotted container of `target`; true when the transfer worked or when something had to be displaced
    static bool equipItem(ClientObject &obj, ClientObject &target, int arrangement);
    static void pickupObject(const NetworkId &id);     // into the player's inventory (not for installations, buildings and vehicles, nor for what the player already holds)
    static void equipObject(const NetworkId &id);      // equipItem(tangible, player)
    static void unequipObject(const NetworkId &id);    // unequipItem(tangible, player)
    static void dropObject(const NetworkId &id);       // moves the object from the player's inventory / equipment to the world in front of the player (terrain height) or into the player's cell

    static void destroyObject(const NetworkId &id, bool confirmed);
    static void onConfirmDeleteAnswered(bool affirmative);
    static void splitContainer(const NetworkId &id);

    // test support
    static int getContainerReferenceCount(const NetworkId &id);       // 0 when absent
    static size_t getContainerReferenceEntryCount();
    static size_t getIgnoredSequenceCount();
    static int getLastSequenceForTest();
    static void resetForTest();
};

#endif
