// InventoryTestSupport.h -- TEST-ONLY helpers of the inventory tests: a page loader that knows the widgets the inventory pages use (Page, Data, Text, Button, Table
// and a stand-in for the VolumePage widget, because no library implements UIVolumePage), recording 3D list viewers, a scripted InventoryHost and a
// scripted container provider, and a small client object world (real ClientObjects in a volume container).
#ifndef SWG_TESTS_INVENTORY_SUPPORT_H
#define SWG_TESTS_INVENTORY_SUPPORT_H

#include "../cuiIcons/CuiIconsTestSupport.h"

#include "CachedNetworkId.h"
#include "Callback.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ContainedByProperty.h"
#include "CuiDragInfo.h"
#include "CuiIconHost.h"
#include "CuiIconManager.h"
#include "CuiMediator.h"
#include "InventoryHost.h"
#include "LocalizationManager.h"
#include "TreeFileFactory.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "SwgCuiContainerProvider.h"
#include "SwgCuiProviderHost.h"
#include "ClientWaypointObject.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITable.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace InventoryTest
{
    using CuiIconsTest::N;
    using CuiIconsTest::W;
    inline UIString UW(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string UN(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    // ---------------------------------------------------------------------------------------------------------------------------------------- widgets
    // UIVolumePage stand-in: a page that answers IsA for its type id and implements the part of the widget the icons view uses
    class TestVolumePage : public UIPage, public InventoryVolumePage
    {
    public:
        TestVolumePage() : cell(48, 48), lastSelected(nullptr), multi(false), doMulti(false), clears(0) {}
        virtual bool IsA(const UITypeID t) const { return t == TUIVolumePage || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "VolumePage"; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }

        virtual UIPage &volumePage() { return *this; }
        virtual void clear()
        {
            ++clears;
            UIBaseObject::UIObjectList kids = GetChildrenRef();
            for (UIBaseObject::UIObjectList::iterator it = kids.begin(); it != kids.end(); ++it)
                RemoveChild(*it);
            lastSelected = nullptr;
        }
        virtual UISize getCellSize() const { return cell; }
        virtual void setCellSize(const UISize &size) { cell = size; log.push_back("cell:" + std::to_string(size.x) + "," + std::to_string(size.y)); }
        virtual void setSelectionIndex(int index)
        {
            log.push_back("index:" + std::to_string(index));
            if (index < 0)
                lastSelected = nullptr;
        }
        virtual void setSelection(UIWidget *child, bool clearOthers)
        {
            log.push_back(std::string("select:") + (child ? child->GetName() : "null") + (clearOthers ? ":clear" : ":keep"));
            lastSelected = child;
        }
        virtual UIWidget *getLastSelectedChild() const { return lastSelected; }
        virtual bool getMultiSelection() const { return multi; }
        virtual bool getDoMultiSelection() const { return doMulti; }

        UISize cell;
        UIWidget *lastSelected;
        bool multi, doMulti;
        int clears;
        std::vector<std::string> log;

    protected:
        virtual ~TestVolumePage() {}
    };

    // the 3D list viewer: a recording CuiIconViewer that also implements the inventory's extension
    class InvViewer : public CuiIconsTest::RecordingViewer, public InventoryObjectViewer
    {
    public:
        InvViewer() : clearCount(0), dragPitchOk(true) {}
        virtual void setDragPitchOk(bool b) { dragPitchOk = b; calls.push_back(std::string("dragPitch:") + (b ? "1" : "0")); }
        virtual void clearObjects() { ++clearCount; object = nullptr; calls.push_back("clearObjects"); }
        virtual void setTextFadeOut(int origin, bool fade) { fades.push_back(std::to_string(origin) + (fade ? ":out" : ":in")); }
        virtual UIBaseObject *Clone() const { return new InvViewer; }
        int clearCount;
        bool dragPitchOk;
        std::vector<std::string> fades;

    protected:
        virtual ~InvViewer() {}
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Table", &m_table);
            AddToken("VolumePage", &m_volumePage);
            AddToken("CuiWidget3dObjectListViewer", &m_viewer);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<TestVolumePage> m_volumePage;
        UIStandardLoader<InvViewer> m_viewer;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------- string tables
    inline void put32(std::vector<unsigned char> &v, unsigned int x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<unsigned char>(x >> (8 * i)));
    }

    struct StfEntry
    {
        unsigned int id;
        std::string text;
        std::string name;
    };

    // a version 1 string table file image
    inline std::vector<unsigned char> makeStf(const std::vector<StfEntry> &entries)
    {
        std::vector<unsigned char> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 100);
        put32(v, static_cast<unsigned int>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, 0);
            put32(v, static_cast<unsigned int>(entries[i].text.size()));
            for (size_t k = 0; k < entries[i].text.size(); ++k)
            {
                v.push_back(static_cast<unsigned char>(entries[i].text[k]));
                v.push_back(0);
            }
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, static_cast<unsigned int>(entries[i].name.size()));
            for (size_t k = 0; k < entries[i].name.size(); ++k)
                v.push_back(static_cast<unsigned char>(entries[i].name[k]));
        }
        return v;
    }

    // the LocalizationManager over in-memory tables: "ui" (the inventory texts) and "planet_n"
    inline void installLocalization()
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        std::vector<StfEntry> ui;
        unsigned int id = 1;
        const char *const entries[][2] =
        {
            { "inv_details_icon", "Icon" }, { "inv_details_name", "Name" }, { "inv_details_type", "Type" }, { "inv_details_volume", "Volume" },
            { "inv_details_equipped", "Equipped" }, { "inv_details_planet", "Planet" }, { "container_none", "Nothing" },
            { "inv_container_suffix_inventory", " (inventory)" }, { "inv_container_suffix_equipped", " (equipped)" },
            { "inv_object_destroyed_prose", "%TT has been destroyed." }, { "inv_out_of_range_prose", "%TT is out of range." },
        };
        for (size_t i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i)
        {
            StfEntry e;
            e.id = id++;
            e.text = entries[i][1];
            e.name = entries[i][0];
            ui.push_back(e);
        }
        f->add("string/en/ui.stf", makeStf(ui));
        std::vector<StfEntry> planets;
        StfEntry tatooine;
        tatooine.id = 1;
        tatooine.text = "Tatooine";
        tatooine.name = "tatooine";
        planets.push_back(tatooine);
        f->add("string/en/planet_n.stf", makeStf(planets));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------- the client object world
    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    inline std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    inline void setupWorld()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { idMap()[o->getNetworkId().getValue()] = o; NetworkIdManager::addObject(*o); };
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

    inline int64_t &nextId() { static int64_t id = 5000; return id; }

    // a client object with the properties of a contained item
    inline ClientObject *makeObject(const char *name = nullptr, bool withAppearance = true)
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(nextId()++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->addProperty(*new VolumeContainmentProperty(*o, 1));
        if (withAppearance)
            o->setAppearance(new NoRenderAppearance(nullptr));
        if (name)
            o->setObjectName(Unicode::narrowToWide(name));
        return o;
    }

    inline VolumeContainer *makeContainer(ClientObject &owner, int capacity = 100)
    {
        VolumeContainer *vc = new VolumeContainer(owner, capacity);
        owner.addProperty(*vc);
        return vc;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------- scripted provider
    class ScriptedProvider : public SwgCuiContainerProvider
    {
    public:
        ScriptedProvider() : container(nullptr), total(0), current(0), limited(-1), opens(0), closes(0), handleOver(false), handleDropResult(false), handleStart(false)
        {
        }

        virtual void getObjectVector(ObjectWatcherVector &owv)
        {
            owv = objects;
            setContentDirty(false);
        }
        virtual ClientObject *getContainerObject() { return container; }
        virtual const ClientObject *getContainerObject() const { return container; }
        virtual const std::string &getSlotName() const { return slot; }
        virtual void setContainerObject(ClientObject *c, const std::string &s)
        {
            container = c;
            slot = s;
            log.push_back("setContainer:" + (c ? std::to_string(c->getNetworkId().getValue()) : std::string("null")) + ":" + s);
            setContentDirty(true);
            setProviderDirty(true);
        }
        virtual void setObjectSorting(const IntVector &iv) { sorting = iv; log.push_back("sort"); }
        virtual void onOpeningAndClosing(bool opening) { opening ? ++opens : ++closes; }
        virtual bool handleDragOver(const CuiDragInfo &, bool &ok) { ok = overOk; return handleOver; }
        virtual bool handleDrop(const CuiDragInfo &) { log.push_back("provider:drop"); return handleDropResult; }
        virtual bool handleDragStart(const CuiDragInfo &) { log.push_back("provider:dragStart"); return handleStart; }
        virtual int getTotalVolume() const { return total; }
        virtual int getCurrentVolume() const { return current; }
        virtual int getTotalVolumeLimitedByParents() const { return limited; }

        ObjectWatcherVector objects;
        ClientObject *container;
        std::string slot;
        int total, current, limited;
        int opens, closes;
        bool handleOver, handleDropResult, handleStart, overOk = false;
        IntVector sorting;
        std::vector<std::string> log;

        void setObjects(const std::vector<ClientObject *> &list)
        {
            objects.clear();
            for (size_t i = 0; i < list.size(); ++i)
                objects.push_back(ObjectWatcher(list[i]));
            setContentDirty(true);
        }

    virtual ~ScriptedProvider() {}
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------- scripted host
    class ScriptedHost : public InventoryHost
    {
    public:
        ScriptedHost()
        : player(nullptr), playerCreature(nullptr), singlePlayer(false), rangeCheckDisabled(false), menuRange(0.0f), menuRangeOk(true), iconSize(1.0f), showNames(false), rotate(false),
          autoSort(false), parent(nullptr), dropResult(false), dropOk(false), singleCreated(0)
        {
        }

        Object *player;
        Object *playerCreature;
        bool singlePlayer, rangeCheckDisabled;
        float menuRange;
        bool menuRangeOk;
        float iconSize;
        bool showNames, rotate, autoSort;
        const Object *parent;
        bool dropResult, dropOk;
        std::map<std::string, bool> bools;
        std::map<std::string, int> ints;
        std::vector<std::string> log;
        std::map<int, Unicode::String> typeNames;
        Unicode::String objectTypeName;
        int singleCreated;
        std::vector<std::string> singleTemplates;
        Callback *callback = nullptr;
        std::vector<CuiMediator *> created;
        std::vector<std::pair<ClientObject *, bool>> infoObjects;

        virtual Object *getPlayer() { return player; }
        virtual Object *getPlayerCreature() { return playerCreature; }
        virtual bool isSinglePlayer() { return singlePlayer; }
        virtual bool isContainerRangeCheckDisabled() { return rangeCheckDisabled; }
        virtual const Object *getFirstParentInWorld(const Object &) { return parent; }
        virtual bool getRangeForMenuType(int type, float &range)
        {
            log.push_back("range:" + std::to_string(type));
            if (!menuRangeOk)
                return false;
            range = menuRange;
            return true;
        }
        virtual Unicode::String getObjectTypeLocalizedName(const ClientObject &) { return objectTypeName; }
        virtual Unicode::String getTypeLocalizedName(int type) { return typeNames[type]; }
        virtual float getObjectIconSize() { return iconSize; }
        virtual void setObjectIconSize(float size) { log.push_back("iconSize:" + std::to_string(size)); iconSize = size; lastIconSize = size; }
        virtual bool getShowIconNames() { return showNames; }
        virtual bool getRotateInventoryObjects() { return rotate; }
        virtual bool getAutoSortInventoryContents() { return autoSort; }
        virtual Callback *getObjectIconCallback() { return callback; }
        virtual void saveBoolSetting(const std::string &owner, const char *name, bool value) { bools[owner + "/" + name] = value; log.push_back("saveBool:" + owner + "/" + name); }
        virtual bool loadBoolSetting(const std::string &owner, const char *name, bool &value)
        {
            std::map<std::string, bool>::const_iterator it = bools.find(owner + "/" + name);
            if (it == bools.end())
                return false;
            value = it->second;
            return true;
        }
        virtual void saveIntSetting(const std::string &owner, const std::string &name, int value) { ints[owner + "/" + name] = value; log.push_back("saveInt:" + owner + "/" + name); }
        virtual bool loadIntSetting(const std::string &owner, const std::string &name, int &value)
        {
            std::map<std::string, int>::const_iterator it = ints.find(owner + "/" + name);
            if (it == ints.end())
                return false;
            value = it->second;
            return true;
        }
        virtual bool dragManagerHandleDrop(const CuiDragInfo &, ClientObject &destination, const std::string &slot)
        {
            log.push_back("drop:" + std::to_string(destination.getNetworkId().getValue()) + ":" + slot);
            return dropResult;
        }
        virtual bool dragManagerIsDropOk(const CuiDragInfo &, ClientObject &destination, const std::string &slot)
        {
            log.push_back("dropOk:" + std::to_string(destination.getNetworkId().getValue()) + ":" + slot);
            return dropOk;
        }
        virtual CuiMediator *createEquipmentMediator(UIPage &page) { log.push_back("createEquipment"); return makeMediator(page, "FakeEquipment"); }
        virtual void equipmentSetupCharacterViewer(CuiMediator &, ClientObject *p) { log.push_back(std::string("setupViewer:") + (p ? "player" : "null")); }
        virtual CuiMediator *createInfoMediator(UIPage &page) { log.push_back("createInfo"); return makeMediator(page, "FakeInfo"); }
        virtual void infoSetObject(CuiMediator &, ClientObject *o, bool flag) { infoObjects.push_back(std::make_pair(o, flag)); }
        virtual CuiMediator *createMoneyMediator(UIPage &page) { log.push_back("createMoney"); return makeMediator(page, "FakeMoney"); }
        virtual void moneySetObjectId(CuiMediator &, const NetworkId &id) { log.push_back("money:" + std::to_string(id.getValue())); }
        virtual void createSinglePlayerInventory(ClientObject &, const char *inventoryTemplate, const char *const *templates, int count, const char *firstName)
        {
            ++singleCreated;
            singleTemplates.clear();
            singleTemplates.push_back(inventoryTemplate);
            for (int i = 0; i < count; ++i)
                singleTemplates.push_back(templates[i]);
            singleTemplates.push_back(firstName);
        }

        float lastIconSize = 0.0f;

        class FakeMediator : public CuiMediator
        {
        public:
            FakeMediator(UIPage &page, const char *name) : CuiMediator(name, page) {}

        protected:
            virtual ~FakeMediator() {}
        };

        CuiMediator *makeMediator(UIPage &page, const char *name)
        {
            CuiMediator *m = new FakeMediator(page, name);
            created.push_back(m);
            return m;
        }
    };

    // the neighbours of the container providers (Game::getClientPlayer, the UI sounds)
    class ProviderHost : public SwgCuiProviderHost
    {
    public:
        ProviderHost() : player(nullptr) {}
        ClientObject *player;
        std::string scene = "tatooine";
        std::vector<std::string> sounds;
        std::vector<ClientWaypointObject *> pois;
        virtual ClientObject *getClientPlayer() { return player; }
        virtual const std::string &getSceneId() { return scene; }
        virtual void getInventoryState(SwgCuiContainerProvider::ObjectWatcherVector &) {}
        virtual void setInventoryState(const SwgCuiContainerProvider::ObjectWatcherVector &) {}
        virtual void playUiSound(const std::string &name) { sounds.push_back(name); }
        virtual const std::vector<ClientWaypointObject *> &getPoiData() { return pois; }
    };

    // the icon host behind CuiIconManager::createObjectIcon: every call hands out a fresh recording viewer
    class ViewerHost : public CuiIconsTest::ScriptedHost
    {
    public:
        std::vector<InvViewer *> viewers;
        bool enabled = true;
        virtual CuiIconViewer *createObjectListViewer()
        {
            if (!enabled)
                return nullptr;
            InvViewer *v = new InvViewer;
            v->Attach(nullptr);
            viewers.push_back(v);
            return v;
        }
        virtual bool getRotateInventoryObjects() { return rotate; }
    };
    struct Env
    {
        Env() : tree()
        {
            setupWorld();
            CuiIconManager::resetForTest();
            CuiIconManager::install();
            tree.add<UIButtonStyle>("styles.icon.button.inv", "style");
            CuiIconHost::setHost(&iconHost);
            InventoryHost::setHost(&host);
            SwgCuiProviderHost::setHost(&providerHost);
            InventoryHost::resetUnimplementedReports();
            installLocalization();
        }
        ~Env()
        {
            InventoryHost::setHost(nullptr);
            SwgCuiProviderHost::setHost(nullptr);
            CuiIconHost::setHost(nullptr);
            CuiIconManager::resetForTest();
            if (LocalizationManager::isInstalled())
                LocalizationManager::remove();
        }
        CuiIconsTest::Tree tree;
        ViewerHost iconHost;
        ScriptedHost host;
        ProviderHost providerHost;
    };

    void settle()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }


}

#endif
