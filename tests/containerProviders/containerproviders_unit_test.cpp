// containerproviders_unit_test -- behaviour of the container providers (SwgCuiContainerProvider, Default, Poi, the filters) with hand derived expectations.
#include "TestHarness.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientWaypointObject.h"
#include "ContainedByProperty.h"
#include "CuiDragInfo.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiContainerProvider.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiContainerProviderPoi.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "SwgCuiProviderHost.h"
#include "UIMessage.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <set>

namespace
{
    typedef SwgCuiContainerProvider::ObjectWatcherVector Objects;

    // ---------------------------------------------------------------------------------------------------------------------------------- the world
    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    void setupWorld()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { idMap()[o->getNetworkId().getValue()] = o; NetworkIdManager::addObject(*o); };   // CachedNetworkId resolves through the real manager
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o)
        {
            NetworkIdManager::removeObject(*o);
            std::map<int64_t, Object *>::iterator i = idMap().find(o->getNetworkId().getValue());
            if (i != idMap().end() && i->second == o)
                idMap().erase(i);
        };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(id.getValue());
            return i == idMap().end() ? nullptr : i->second;
        };
        ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(p->getContainedByNetworkId().getValue());
            return i == idMap().end() ? nullptr : i->second;
        };
    }

    int64_t g_nextId = 9000;

    // a client object with the properties of a contained item; appearance only when asked
    ClientObject *makeObject(bool withAppearance = true)
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->addProperty(*new VolumeContainmentProperty(*o, 1));
        if (withAppearance)
            o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    VolumeContainer *makeContainer(ClientObject &owner)
    {
        VolumeContainer *vc = new VolumeContainer(owner, 100);
        owner.addProperty(*vc);
        return vc;
    }

    void put(VolumeContainer &vc, ClientObject &item)
    {
        Container::ContainerErrorCode error = Container::CEC_Success;
        const bool added = vc.add(item, error);   // the return value is the verdict (error keeps the last probe, CEC_NotFound from the "already inside?" lookup)
        if (!added)
            std::printf("container add failed, error %d\n", static_cast<int>(error));
        CHECK(added);
    }

    std::vector<int64_t> ids(const Objects &objects)
    {
        std::vector<int64_t> r;
        for (size_t i = 0; i < objects.size(); ++i)
            r.push_back(objects[i].getPointer() ? objects[i].getPointer()->getNetworkId().getValue() : -1);
        return r;
    }

    std::vector<int64_t> v(int64_t a = -2, int64_t b = -2, int64_t c = -2, int64_t d = -2, int64_t e = -2)
    {
        std::vector<int64_t> r;
        const int64_t all[] = {a, b, c, d, e};
        for (int i = 0; i < 5; ++i)
            if (all[i] != -2)
                r.push_back(all[i]);
        return r;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- hosts
    struct Host : public SwgCuiProviderHost
    {
        Host() : player(nullptr) {}
        ClientObject *player;
        std::string scene = "tatooine";
        std::vector<std::string> sounds;
        std::vector<ClientWaypointObject *> pois;
        int getStates = 0, setStates = 0;
        size_t lastSetStateSize = 0;
        virtual ClientObject *getClientPlayer() { return player; }
        virtual const std::string &getSceneId() { return scene; }
        virtual void getInventoryState(Objects &) { ++getStates; }
        virtual void setInventoryState(const Objects &o) { ++setStates; lastSetStateSize = o.size(); }
        virtual void playUiSound(const std::string &n) { sounds.push_back(n); }
        virtual const std::vector<ClientWaypointObject *> &getPoiData() { return pois; }
    };

    struct Managers : public CuiManagersHost
    {
        Managers() : playerCreature(nullptr), datapad(nullptr), inventory(nullptr) {}
        const Object *playerCreature, *datapad, *inventory;
        virtual const Object *getPlayerCreatureObject() { return playerCreature; }
        virtual const Object *getCreatureInventory(const Object *) { return inventory; }
        virtual const Object *getCreatureDatapad(const Object *) { return datapad; }
        std::vector<std::string> closed;
    };

    struct OnlyEven : public SwgCuiContainerProviderFilter
    {
        virtual bool showObject(const ClientObject &o) const { return (o.getNetworkId().getValue() & 1) == 0; }
    };

    struct OnlyOdd : public SwgCuiContainerProviderFilter
    {
        virtual bool showObject(const ClientObject &o) const { return (o.getNetworkId().getValue() & 1) != 0; }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------- base
    struct MinimalProvider : public SwgCuiContainerProvider
    {
        virtual void getObjectVector(ObjectWatcherVector &owv) { owv.clear(); }
    };

    void testBase()
    {
        std::printf("-- SwgCuiContainerProvider\n");
        MinimalProvider p;
        CHECK(p.isContentDirty() && p.isProviderDirty() && p.getFilter() == nullptr);
        p.setContentDirty(false);
        p.setProviderDirty(false);
        CHECK(!p.isContentDirty() && !p.isProviderDirty());
        OnlyEven filter;
        p.setFilter(&filter);
        CHECK(p.getFilter() == &filter);
        CHECK(p.getContainerObject() == nullptr && static_cast<const SwgCuiContainerProvider &>(p).getContainerObject() == nullptr);
        CHECK(p.getSlotName().empty() && &p.getSlotName() == &p.getSlotName());                // one static empty string
        p.setContainerObject(nullptr, "slot");
        CHECK(p.getSlotName().empty());                                                        // the base ignores it
        bool ok = true;
        const CuiDragInfo dragInfo;
        CHECK(!p.handleDragOver(dragInfo, ok) && !p.handleDrop(dragInfo) && !p.handleDragStart(dragInfo));
        CHECK(p.getTotalVolume() == 0 && p.getCurrentVolume() == 0 && p.getTotalVolumeLimitedByParents() == 0);
        p.applyStates();
        p.onOpeningAndClosing(true);
        SwgCuiContainerProvider::IntVector sorting;
        p.setObjectSorting(sorting);

        SwgCuiInventoryContainerFilter icf;
        const UIMessage message = UIMessage();
        CHECK(icf.iconCallback == nullptr && !icf.overrideMessage(nullptr, message));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- poi
    void testPoi()
    {
        std::printf("-- SwgCuiContainerProviderPoi\n");
        Host host;
        SwgCuiProviderHost::setHost(&host);
        ClientWaypointObject *w[4];
        for (int i = 0; i < 4; ++i)
        {
            w[i] = new ClientWaypointObject(new ClientObjectTemplate("object/waypoint/test/shared_x.iff"));
            w[i]->setNetworkId(NetworkId(100 + i));
        }
        host.pois.push_back(w[0]);
        host.pois.push_back(nullptr);          // NULL entries are skipped
        host.pois.push_back(w[1]);
        host.pois.push_back(w[2]);

        SwgCuiContainerProviderPoi *poi = new SwgCuiContainerProviderPoi;
        CHECK(poi->isContentDirty());
        Objects objects;
        poi->getObjectVector(objects);                                                         // first call, the content is dirty
        CHECK(ids(objects) == v(100, 101, 102));
        CHECK(!poi->isContentDirty());

        // the scene id was copied: a second call does not look at the data again
        host.pois.push_back(w[3]);
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(100, 101, 102));
        // a different scene makes the content dirty again
        host.scene = "naboo";
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(100, 101, 102, 103));

        // the filter
        OnlyOdd odd;
        poi->setFilter(&odd);
        poi->setContentDirty(true);
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(101, 103));
        poi->setFilter(nullptr);
        poi->setContentDirty(true);

        // sorting: the permutation is applied to the current list; the content is then marked dirty (and the next getObjectVector reads the data again)
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(100, 101, 102, 103));
        SwgCuiContainerProvider::IntVector order;
        order.push_back(3);
        order.push_back(0);
        order.push_back(2);
        order.push_back(1);
        poi->setObjectSorting(order);
        CHECK(poi->isContentDirty());
        poi->setContentDirty(false);
        poi->getObjectVector(objects);                                                         // not dirty: the sorted list
        CHECK(ids(objects) == v(103, 100, 102, 101));
        // a wrong size only warns (the Poi provider does not mark the content dirty in this build)
        SwgCuiContainerProvider::IntVector wrongSize(order.begin(), order.begin() + 2);
        poi->setObjectSorting(wrongSize);
        CHECK(!poi->isContentDirty());
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(103, 100, 102, 101));
        // a bad index leaves the list unchanged
        SwgCuiContainerProvider::IntVector badIndex;
        badIndex.push_back(0);
        badIndex.push_back(1);
        badIndex.push_back(2);
        badIndex.push_back(9);
        poi->setObjectSorting(badIndex);
        poi->getObjectVector(objects);
        CHECK(ids(objects) == v(103, 100, 102, 101));
        CHECK(!poi->isContentDirty());

        // the watchers drop objects that are deleted
        delete w[1];
        host.pois.erase(host.pois.begin() + 2);
        poi->getObjectVector(objects);
        CHECK(objects.size() == 4 && objects[3].getPointer() == nullptr);

        delete poi;
        SwgCuiProviderHost::setHost(nullptr);
        delete w[0];
        delete w[2];
        delete w[3];
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- default
    void testDefault()
    {
        std::printf("-- SwgCuiContainerProviderDefault\n");
        Host host;
        Managers managers;
        SwgCuiProviderHost::setHost(&host);
        CuiManagersHost::setHost(&managers);

        ClientObject *bag = makeObject(true);
        VolumeContainer *vc = makeContainer(*bag);
        ClientObject *items[5];
        for (int i = 0; i < 5; ++i)
        {
            items[i] = makeObject(true);
            put(*vc, *items[i]);
        }
        const int64_t id0 = items[0]->getNetworkId().getValue();
        std::vector<int64_t> all;
        for (int i = 0; i < 5; ++i)
            all.push_back(id0 + i);

        SwgCuiContainerProviderDefault *p = new SwgCuiContainerProviderDefault;
        CHECK(p->isContentDirty() && p->isProviderDirty() && p->getContainerObject() == nullptr && p->getSlotName().empty());
        CHECK(p->getTotalVolume() == 0 && p->getCurrentVolume() == 0 && p->getTotalVolumeLimitedByParents() == 0);
        Objects objects;
        p->getObjectVector(objects);                                                           // no container: nothing, still dirty
        CHECK(objects.empty() && p->isContentDirty());

        // opening a bag: the default sound, both dirty flags
        p->setContentDirty(false);
        p->setProviderDirty(false);
        p->setContainerObject(bag, std::string());
        CHECK(p->getContainerObject() == bag && static_cast<const SwgCuiContainerProviderDefault *>(p)->getContainerObject() == bag);
        CHECK(p->isContentDirty() && p->isProviderDirty());
        CHECK_EQ(p->getSoundType(), SwgCuiContainerProviderDefault::ST_default);
        CHECK(host.sounds.size() == 1 && host.sounds[0] == "backpack_open");
        CHECK(host.getStates == 0);                                                            // not the player's inventory
        p->setContainerObject(bag, std::string());                                             // the same container and slot: nothing
        CHECK(host.sounds.size() == 1);

        p->getObjectVector(objects);
        CHECK(ids(objects) == all);
        CHECK(!p->isContentDirty());

        // volumes come from the container's volume container
        CHECK_EQ(p->getTotalVolume(), vc->getTotalVolume());
        CHECK_EQ(p->getCurrentVolume(), vc->getCurrentVolume());
        CHECK_EQ(p->getCurrentVolume(), 5);
        CHECK_EQ(p->getTotalVolumeLimitedByParents(), vc->getTotalVolumeLimitedByParents());

        // the filter drops objects (and a changed filter needs the dirty flag)
        OnlyEven even;
        p->setFilter(&even);
        p->getObjectVector(objects);
        CHECK(ids(objects) == all);                                                            // not dirty: unchanged
        p->setContentDirty(true);
        p->getObjectVector(objects);
        std::vector<int64_t> evenIds;
        for (size_t i = 0; i < all.size(); ++i)
            if ((all[i] & 1) == 0)
                evenIds.push_back(all[i]);
        CHECK(ids(objects) == evenIds);
        p->setFilter(nullptr);
        p->setContentDirty(true);
        p->getObjectVector(objects);
        // the objects already listed keep their place, the returning ones are appended
        std::vector<int64_t> expected = evenIds;
        for (size_t i = 0; i < all.size(); ++i)
            if ((all[i] & 1) != 0)
                expected.push_back(all[i]);
        CHECK(ids(objects) == expected);

        // an object without an appearance is skipped (with a warning)
        ClientObject *bare = makeObject(false);
        put(*vc, *bare);
        p->setContentDirty(true);
        p->getObjectVector(objects);
        CHECK(ids(objects) == expected);

        // an object that leaves the container is dropped
        Container::ContainerErrorCode error = Container::CEC_Success;
        const bool removed = vc->remove(*items[1], error);
        CHECK(removed);
        if (!removed) std::printf("remove failed, error %d\n", static_cast<int>(error));
        p->setContentDirty(true);
        p->getObjectVector(objects);
        std::vector<int64_t> afterRemove;
        for (size_t i = 0; i < expected.size(); ++i)
            if (expected[i] != id0 + 1)
                afterRemove.push_back(expected[i]);
        CHECK(ids(objects) == afterRemove);
        put(*vc, *items[1]);
        p->setContentDirty(true);
        p->getObjectVector(objects);
        afterRemove.push_back(id0 + 1);
        CHECK(ids(objects) == afterRemove);

        // the container messages mark the content dirty for the container only
        p->setContentDirty(false);
        SwgCuiContainerProviderDefault::ContainerMsg other(items[0], bag);
        p->onAddedToContainer(other);
        CHECK(!p->isContentDirty());
        SwgCuiContainerProviderDefault::ContainerMsg mine(bag, items[0]);
        p->onAddedToContainer(mine);
        CHECK(p->isContentDirty());
        p->setContentDirty(false);
        p->onRemovedFromContainer(other);
        CHECK(!p->isContentDirty());
        p->onRemovedFromContainer(mine);
        CHECK(p->isContentDirty());
        p->setContentDirty(false);
        SwgCuiContainerProviderDefault::ContainerMsg none(nullptr, nullptr);
        p->onAddedToContainer(none);
        p->onRemovedFromContainer(none);
        CHECK(!p->isContentDirty());

        // and the real message (the provider connected a MessageDispatch::Callback in its constructor)
        bag->addedToContainer(*items[2], 0);                                                   // ClientObject slot 35 emits Messages::AddedToContainer
        CHECK(p->isContentDirty());
        p->setContentDirty(false);
        bag->removedFromContainer(*items[2]);                                                  // slot 36 emits Messages::RemovedFromContainer
        CHECK(p->isContentDirty());

        // sorting: the permutation, then dirty
        p->setContentDirty(true);
        p->getObjectVector(objects);
        const std::vector<int64_t> before = ids(objects);
        SwgCuiContainerProvider::IntVector order;
        for (size_t i = 0; i < before.size(); ++i)
            order.push_back(static_cast<int>(before.size() - 1 - i));
        p->setObjectSorting(order);
        CHECK(p->isContentDirty());
        p->setContentDirty(false);
        p->getObjectVector(objects);
        std::vector<int64_t> reversed(before.rbegin(), before.rend());
        CHECK(ids(objects) == reversed);
        SwgCuiContainerProvider::IntVector shortOrder(order.begin(), order.end() - 1);
        p->setObjectSorting(shortOrder);                                                       // wrong size: a warning only
        CHECK(!p->isContentDirty());
        order[1] = 99;
        p->setObjectSorting(order);                                                            // bad index: the list stays
        CHECK(!p->isContentDirty());
        p->getObjectVector(objects);
        CHECK(ids(objects) == reversed);

        // closing: the close sound, the ids are cleared
        p->setContainerObject(nullptr, std::string());
        CHECK(p->getContainerObject() == nullptr);
        CHECK_EQ(p->getSoundType(), SwgCuiContainerProviderDefault::ST_none);
        CHECK(host.sounds.size() == 2 && host.sounds[1] == "backpack_close");
        p->onOpeningAndClosing(true);                                                          // no sound without a type
        CHECK(host.sounds.size() == 2);

        // a datapad is silent
        managers.playerCreature = bag;                                                         // any object stands in for the player creature
        managers.datapad = bag;
        host.sounds.clear();
        p->setContainerObject(bag, std::string());
        CHECK_EQ(p->getSoundType(), SwgCuiContainerProviderDefault::ST_data);
        CHECK(host.sounds.empty());
        p->onOpeningAndClosing(false);
        CHECK(host.sounds.empty());
        managers.datapad = nullptr;

        // the player's inventory: the player becomes the secondary container, the inventory state is read when opening and written by applyStates
        ClientObject *player = makeObject(true);
        VolumeContainer *playerContainer = makeContainer(*player);
        ClientObject *worn = makeObject(true);
        put(*playerContainer, *worn);
        host.player = player;
        managers.playerCreature = player;
        managers.inventory = bag;
        p->setContainerObject(nullptr, std::string());
        host.sounds.clear();
        host.getStates = host.setStates = 0;
        p->setContainerObject(bag, std::string());
        CHECK_EQ(host.getStates, 1);
        CHECK(p->getContainerSecondaryObject() == player);
        CHECK_EQ(p->getSoundType(), SwgCuiContainerProviderDefault::ST_default);
        p->getObjectVector(objects);                                                           // the objects of the secondary container are appended
        CHECK(!objects.empty() && objects.back().getPointer() == worn);
        CHECK(objects.size() == afterRemove.size() + 1);
        static_cast<SwgCuiContainerProvider *>(p)->applyStates();                              // vtable slot 14 of the Default provider is the base's empty function
        CHECK_EQ(host.setStates, 0);
        p->applyInventoryStates();                                                             // called directly by setContainerObject
        CHECK_EQ(host.setStates, 1);
        CHECK_EQ(host.lastSetStateSize, objects.size());
        p->setContainerObject(nullptr, std::string());                                         // applyStates ran for the old container (it was the inventory)
        managers.inventory = nullptr;
        CHECK_EQ(host.setStates, 2);
        CHECK(p->getContainerSecondaryObject() == nullptr);
        delete p;

        CuiManagersHost::setHost(nullptr);
        SwgCuiProviderHost::setHost(nullptr);
        delete bag;
        delete player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setupWorld();
    testBase();
    testPoi();
    testDefault();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
