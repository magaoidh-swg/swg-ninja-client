// W1802World.h -- TEST-ONLY object world of the command handler tests: the hooks SetupClientGame binds for the sharedObject classes (ClientObjectExternals), items, holders,
// slotted and volume containers, and the slot definitions file, as the container tests of tests/w11_02 build them.
#ifndef SWG_TESTS_W18_02_WORLD_H
#define SWG_TESTS_W18_02_WORLD_H

#include "W1802Support.h"

#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiManagersHost.h"
#include "ContainerInterface.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectNotification.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleObject.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstring>
#include <string>
#include <vector>

namespace W1802
{
    inline int64_t &nextId() { static int64_t n = 9000; return n; }
    inline bool &offlineFlag() { static bool b = false; return b; }
    inline Object *&playerObject() { static Object *o = nullptr; return o; }

    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    inline void bindObjectHooks()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        h.getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        h.getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
        h.getPlayer = []() -> Object * { return playerObject(); };
        h.getSinglePlayer = []() { return offlineFlag(); };
        h.containedBySetNetworkId = [](ContainedByProperty *p, const NetworkId &id, bool local) { p->setContainedBy(id, local); };
        h.slottedContainmentAddArrangement = [](Property *p, const ArrangementDescriptor::SlotIdVector &a) { if (p) static_cast<SlottedContainmentProperty *>(p)->addArrangement(a); };
        h.slottedContainmentGetCurrentArrangement = [](const Property *p) { return p ? static_cast<const SlottedContainmentProperty *>(p)->getCurrentArrangement() : -1; };
        h.slottedContainmentSetCurrentArrangement = [](Property *p, int arrangement, bool local) { if (p) static_cast<SlottedContainmentProperty *>(p)->setCurrentArrangement(arrangement, local); };
        h.volumeContainmentGetVolume = [](const Property *p) { return p ? static_cast<const VolumeContainmentProperty *>(p)->getVolume() : 0; };
        h.volumeContainmentSetVolume = [](Property *p, int v) { if (p) static_cast<VolumeContainmentProperty *>(p)->setVolume(v); };
        h.volumeContainerRecalculate = [](Property *p) { static_cast<VolumeContainer *>(p)->recalculateVolume(); };
        h.containerRemoveItem = [](Property *c, ClientObject &item) { static_cast<Container *>(c)->internalItemRemoved(item); };
        h.containerAddItem = [](Property *c, ClientObject &item) { static_cast<Container *>(c)->depersistContents(item); };
        h.containerExposesItem = [](Property *c, ClientObject &item) { return static_cast<Container *>(c)->isContentItemExposedWith(item); };
        h.cellAddItem = [](Property *c, ClientObject &item) { static_cast<Container *>(c)->depersistContents(item); };
        h.slottedContainerAddItem = [](Property *c, ClientObject &item, int arrangement) { static_cast<SlottedContainer *>(c)->depersistSlotContents(item, arrangement); };
        h.slottedContainerChangeArrangement = [](Property *c, ClientObject &item, int o, int n) { static_cast<SlottedContainer *>(c)->updateArrangement(item, o, n); };
        // ContainerInterface's transfers reach the server as commands of the real queue
        h.enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); };
    }

    // abstract/slot/slot_definition/slot_definitions.iff with the slots the fixtures use (hp_hold_l and rider are looked up by CreatureObject::install)
    inline void addSlotDefinitions(MapProvider &provider)
    {
        std::string slots;
        const char *const names[] = { "inventory", "hold_r", "hold_l", "chest2", "hat", "hp_hold_l", "rider", "datapad", "bank", "ghost" };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        {
            slots += names[i]; slots += '\0';
            slots += static_cast<char>(0); slots += static_cast<char>(1); slots += static_cast<char>(1);
            slots += std::strcmp(names[i], "hold_r") == 0 ? "hold_r" : std::strcmp(names[i], "hp_hold_l") == 0 ? "hold_l" : ""; slots += '\0';
            slots += static_cast<char>(0); slots += static_cast<char>(0); slots += static_cast<char>(0); slots += static_cast<char>(0);
        }
        provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = iffw::form("0006", iffw::chunk("DATA", slots));
    }

    inline void setArrangements(ClientObject &o, const std::vector<const char *> &slotNames)
    {
        if (slotNames.empty())
            return;
        SlottedContainmentProperty *scp = ContainerInterface::getSlottedContainmentProperty(static_cast<Object &>(o));
        const bool fresh = scp == nullptr;
        if (fresh)
            scp = new SlottedContainmentProperty(o);
        for (size_t a = 0; a < slotNames.size(); ++a)
        {
            SlottedContainmentProperty::SlotArrangement arrangement;
            arrangement.push_back(SlotIdManager::findSlotId(std::string(slotNames[a])));
            scp->addArrangement(arrangement);
        }
        if (fresh)
            o.addProperty(*scp);
    }

    // a tangible item: contained-by, a volume of 1 and the slot arrangements
    inline TangibleObject *makeItem(const std::vector<const char *> &arrangements = std::vector<const char *>())
    {
        TangibleObject *o = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_w18_02.iff"));
        o->setNetworkId(NetworkId(nextId()++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        if (VolumeContainmentProperty *const existing = ContainerInterface::getVolumeContainmentProperty(*o))
            existing->setVolume(1);
        else
            o->addProperty(*new VolumeContainmentProperty(*o, 1));
        setArrangements(*o, arrangements);
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    inline ClientObject *makeHolder()
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_w18_02.iff"));
        o->setNetworkId(NetworkId(nextId()++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    inline SlottedContainer *addSlots(Object &owner, const std::vector<const char *> &names)
    {
        std::vector<SlotId> ids;
        for (size_t i = 0; i < names.size(); ++i)
            ids.push_back(SlotIdManager::findSlotId(std::string(names[i])));
        SlottedContainer *sc = new SlottedContainer(owner, ids);
        owner.addProperty(*sc);
        return sc;
    }

    inline int64_t parentOf(ClientObject &o)
    {
        const ContainedByProperty *p = o.getContainedByProperty();
        return p ? p->getContainedByNetworkId().getValue() : -1;
    }
    // a CuiAction that remembers what it was asked to do
    struct RecordingAction : public CuiAction
    {
        mutable std::vector<std::string> calls;
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { calls.push_back(id + ":" + text(params)); return true; }
    };

    // the managers' host: the command queue, the player's creature and the object lookups (ClientGameHosts' ManagersHost does the same over the game)
    class TestManagers : public CuiManagersHost
    {
    public:
        TestManagers() : creature(nullptr), confirmDelete(false) {}
        Object *creature;
        bool confirmDelete;
        std::vector<std::string> confirmTexts;
        std::vector<std::string> pages;
        virtual bool hasPlayer() { return true; }
        virtual bool playerHasController() { return true; }
        virtual NetworkId getPlayerNetworkId() { return creature ? creature->getNetworkId() : NetworkId(4242); }
        virtual bool isOfflineMode() { return offlineFlag(); }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(hash, target, params); }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(name, target, params); }
        virtual ClientObject *findClientObject(const NetworkId &id)
        {
            Object *const o = NetworkIdManager::getObjectById(id);
            return o ? o->asClientObject() : nullptr;
        }
        virtual const Object *getContainedBy(const Object *obj)
        {
            const ContainedByProperty *p = obj ? obj->getContainedByProperty() : nullptr;
            return p ? p->getContainedBy() : nullptr;
        }
        virtual const Object *getPlayerCreatureObject() { return creature; }
        virtual Object *getPlayerCreatureMutable() { return creature; }
        virtual const Object *getCreatureInventory(const Object *c)
        {
            const ClientObject *const client = c ? c->asClientObject() : nullptr;
            const CreatureObject *const creo = client ? client->asCreatureObject() : nullptr;
            return creo ? creo->getInventory() : nullptr;
        }
        virtual bool getTerrainHeight(const Vector &, float &) { return false; }
        virtual bool askConfirmDelete() { return confirmDelete; }
        virtual void showConfirmDelete(const Unicode::String &t) { confirmTexts.push_back(text(t)); }
        virtual bool isPlayerObjectId(const NetworkId &id) { return creature && creature->getNetworkId() == id; }
        virtual void activatePage(const std::string &page) { pages.push_back(page); }
        virtual void performAction(const std::string &id, const Unicode::String &params) { CuiActionManager::performAction(id, params); }
    };


    // a player creature with an inventory worn in its "inventory" slot (the creature template is the test's; the slots are the ones addSlotDefinitions defines)
    struct PlayerWorld
    {
        PlayerWorld() : templ(nullptr), creature(nullptr), inventory(nullptr) {}
        ClientCreatureObjectTemplate *templ;
        CreatureObject *creature;
        ClientObject *inventory;
        bool build(const std::vector<const char *> &slots = std::vector<const char *>{ "inventory", "hold_r", "hold_l", "chest2", "hat", "datapad", "bank" })
        {
            templ = new ClientCreatureObjectTemplate("object/creature/test/shared_w18_02.iff");
            creature = dynamic_cast<CreatureObject *>(templ->createObject());
            if (!creature)
                return false;
            creature->setNetworkId(NetworkId(nextId()++));
            if (!creature->getContainedByProperty())
                creature->addProperty(*new ContainedByProperty(*creature, nullptr));
            addSlots(*creature, slots);
            inventory = makeHolder();
            inventory->addProperty(*new VolumeContainer(*inventory, 100));
            setArrangements(*inventory, std::vector<const char *>{ "inventory" });
            const bool previous = offlineFlag();
            offlineFlag() = true;                                                 // fixture step: the creature wears its inventory locally
            const bool worn = ContainerInterface::transferItemToSlottedContainer(*creature, *inventory, 0);
            offlineFlag() = previous;
            return worn && creature->getInventory() == inventory;
        }
        int64_t creatureId() const { return creature->getNetworkId().getValue(); }
        int64_t inventoryId() const { return inventory->getNetworkId().getValue(); }
        void destroy()
        {
            delete inventory;
            delete creature;
            inventory = nullptr;
            creature = nullptr;
        }
    };
}

#endif
