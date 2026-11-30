// DatapadUiTestSupport.h -- TEST-ONLY helpers of the tests: a page loader that knows the REAL control widgets plus stand-ins for the widgets other packages own
// (UITreeView, UIVolumePage, the effectors), a SwgCuiDatapadHost that records what the screens ask of the rest of the game and answers from plain data, and builders for
// the game objects the screens look at (waypoints, the player, the camera, a datapad container).
#ifndef SWG_TESTS_SWGCUIDATAPAD_SUPPORT_H
#define SWG_TESTS_SWGCUIDATAPAD_SUPPORT_H

#include "Archive.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientWaypointObject.h"
#include "ClientWaypointObjectTemplate.h"
#include "ContainedByProperty.h"
#include "CuiMediator.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "SwgCuiDatapadHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIEffector.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace DpTest
{
    // ---- widget stand-ins ---------------------------------------------------------------------------------------------------------------------------------------------
    class TestTree : public UIUnknown
    {
    public:
        TestTree() : container(new UIDataSourceContainer), selectedRow(-1) { container->Attach(nullptr); }   // the real tree always owns a container
        virtual bool IsA(const UITypeID t) const { return t == TUITreeView || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "TreeView"; }
        virtual UIBaseObject *Clone() const { return new TestTree; }
        UIDataSourceContainer *container;
        int selectedRow;
        std::vector<int> expandedRows;
        int showRowCalls = 0;
        int clearCalls = 0;
        // the nodes in pre-order, children included whether or not their parent is expanded
        static void collect(UIBaseObject *parent, std::vector<UIBaseObject *> &out)
        {
            UIBaseObject::UIObjectList children;
            parent->GetChildren(children);
            for (UIBaseObject::UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
            {
                out.push_back(*i);
                collect(*i, out);
            }
        }
        std::vector<UIBaseObject *> rows() const
        {
            std::vector<UIBaseObject *> r;
            if (container)
                collect(container, r);
            return r;
        }
        virtual ~TestTree() { if (container) container->Detach(nullptr); }
    };

    class TestVolumePage : public UIPage
    {
    public:
        TestVolumePage() : selectedIndex(-1) {}
        virtual bool IsA(const UITypeID t) const { return t == TUIVolumePage || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "VolumePage"; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }
        int selectedIndex;
    protected:
        virtual ~TestVolumePage() {}
    };

    // the effectors are not widgets (a Namespace refuses widgets).  A real UIEffector underneath: the UI casts an object that answers IsA(TUIEffector) to
    // UIEffector and calls OnCreate / Effect / OnDestroy through its vtable (UIWidget::RunScriptAndEffector, UIManager::ExecuteEffector); a plain
    // UIBaseObject there called past the end of its vtable (a Debug crash when a planet map label is disabled).
    class TestEffector : public UIEffector
    {
    public:
        explicit TestEffector(UITypeID id = TUIColorEffector) : kind(id) {}
        virtual bool IsA(const UITypeID t) const { return t == kind || UIEffector::IsA(t); }
        virtual EffectResult Effect(UIBaseObject *) { return Stop; }   // no animation in the tests: the first step ends the effect
        virtual const char *GetTypeName() const { return "Effector"; }
        virtual UIBaseObject *Clone() const { return new TestEffector(kind); }
        UITypeID kind;
    protected:
        virtual ~TestEffector() {}
    };
    class TestColorEffector : public TestEffector
    {
    public:
        TestColorEffector() : TestEffector(TUIColorEffector) {}
        virtual UIBaseObject *Clone() const { return new TestColorEffector; }
    };
    class TestOpacityEffector : public TestEffector
    {
    public:
        TestOpacityEffector() : TestEffector(TUIOpacityEffector) {}
        virtual UIBaseObject *Clone() const { return new TestOpacityEffector; }
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Image", &m_image);
            AddToken("TabbedPane", &m_tabs);
            AddToken("ButtonStyle", &m_buttonStyle);
            AddToken("Composite", &m_composite);
            AddToken("Sliderbar", &m_slider);
            AddToken("TreeView", &m_tree);
            AddToken("VolumePage", &m_volume);
            AddToken("ColorEffector", &m_colorEffector);
            AddToken("OpacityEffector", &m_opacityEffector);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIButtonStyle> m_buttonStyle;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<TestTree> m_tree;
        UIStandardLoader<TestVolumePage> m_volume;
        UIStandardLoader<TestColorEffector> m_colorEffector;
        UIStandardLoader<TestOpacityEffector> m_opacityEffector;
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

    inline UIString UiW(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string UiN(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // ---- a mediator that stands for a container viewer / window -----------------------------------------------------------------------------------------------------
    class FakeMediator : public CuiMediator
    {
    public:
        explicit FakeMediator(UIPage &page) : CuiMediator("FakeViewer", page), activations(0), deactivations(0) {}
        virtual void performActivate() { ++activations; }
        virtual void performDeactivate() { ++deactivations; }
        int activations;
        int deactivations;
    protected:
        virtual ~FakeMediator() {}
    };

    class FakeViewer : public SwgCuiDatapadViewer
    {
    public:
        FakeViewer(UIPage &page, int aType) : type(aType), mode(0), mediator(new FakeMediator(page)), provider(nullptr), container(nullptr), lastSelected(nullptr), sortColumn(0), sortSelection(0)
        {
            mediator->fetch();
        }
        virtual ~FakeViewer() { mediator->release(); }
        virtual CuiMediator *getMediator() { return mediator; }
        virtual void setProvider(SwgCuiContainerProvider *p) { provider = p; }
        virtual void setViewMode(int m) { mode = m; modeCalls.push_back(m); }
        virtual int getViewMode() const { return mode; }
        virtual ClientObject *getContainerObject() { return container; }
        virtual ClientObject *getLastSelectedObject() { return lastSelected; }
        virtual void getSortSettings(int &c, int &s) { c = sortColumn; s = sortSelection; }
        virtual int getSortColumn() { return sortColumn; }
        virtual void setSortSettings(int c, int s) { sortColumn = c; sortSelection = s; }
        virtual void setContainerObject(ClientObject *c, const std::string &slot) { container = c; slots.push_back(slot); }
        int type;
        int mode;
        FakeMediator *mediator;
        SwgCuiContainerProvider *provider;
        ClientObject *container;
        ClientObject *lastSelected;
        int sortColumn, sortSelection;
        std::vector<int> modeCalls;
        std::vector<std::string> slots;
    };

    // ---- the host the screens run against ----------------------------------------------------------------------------------------------------------------------------
    struct TestHost : SwgCuiDatapadHost
    {
        std::vector<std::string> log;
        Object *player = nullptr;
        Object *camera = nullptr;
        bool space = false;
        float fovH = 1.0f, fovV = 0.8f;
        std::map<const ClientWaypointObject *, UIColor> colors;
        std::vector<ClientWaypointObject *> list1, list2, list3;
        bool useMonitor = false;
        bool groupTab = false;
        bool indicators = true;
        bool singleDefault = false;
        float terrainWidth = 0.0f;
        bool hasTerrain = false;
        std::vector<PreferencesReceiver *> receivers;
        std::map<std::string, int> ints;
        std::map<std::string, bool> bools;
        std::map<std::string, UIString> strs;
        std::vector<FakeViewer *> viewers;
        FakeMediator *window = nullptr;
        int windowFlags = -1;
        std::vector<std::string> windowOps;

        // the Locations dialog
        struct Planet { std::string name; std::string terrain; std::vector<std::string> names; std::vector<Vector> positions; std::vector<std::string> zones; };
        std::vector<Planet> planets;
        bool locationsLoaded = false;
        bool offlineTeleportResult = true;

        // the quest journal
        std::vector<Unicode::String> questCategories;
        std::map<std::string, std::vector<SwgCuiDatapadQuestEntry> > questsByCategory;
        std::map<std::string, std::vector<SwgCuiDatapadQuestEntry> > tasksByQuest;
        std::map<std::string, Unicode::String> questDescriptions;
        std::set<std::pair<uint32_t, int> > completedTasks;
        bool lastExcludeCompleted = false;

        Object *getPlayerObject() override { return player; }
        Object *getCameraObject() override { return camera; }
        bool getCameraFieldOfView(float &h, float &v) override { h = fovH; v = fovV; return camera != nullptr; }
        bool isSpace() override { return space; }
        bool getTerrainMapWidth(float &w) override { if (hasTerrain) w = terrainWidth; return hasTerrain; }
        void preloadImageStyle(const std::string &path) override { log.push_back("preload:" + path); }

        void setWaypointActive(ClientWaypointObject &w, bool a) override { log.push_back(std::string("setActive:") + (a ? "1" : "0") + ":" + w.getNetworkId().getValueString()); }
        void setSingleWaypointMode(bool on, ClientObject *sel, bool force) override { log.push_back(std::string("single:") + (on ? "1" : "0") + (sel ? ":sel" : ":none") + (force ? ":force" : "")); }
        void getWaypointVector(int which, std::vector<ClientWaypointObject *> &out) override { out = which == 1 ? list1 : which == 2 ? list2 : list3; }
        void createWaypointAtPlayer(const Vector &p) override { char b[96]; std::snprintf(b, sizeof(b), "createAtPlayer:%g,%g,%g", p.x, p.y, p.z); log.push_back(b); }
        void createWaypointAt(const std::string &name, const Vector &p) override { char b[160]; std::snprintf(b, sizeof(b), "createAt:%s:%g,%g,%g", name.c_str(), p.x, p.y, p.z); log.push_back(b); }
        void destroyObject(const NetworkId &id, bool confirm) override { log.push_back(std::string("destroy:") + id.getValueString() + (confirm ? ":confirm" : "")); }
        void promptRenameWaypoint(ClientWaypointObject &w, int max) override { log.push_back("rename:" + w.getNetworkId().getValueString() + ":" + std::to_string(max)); }
        UIColor colorOfWaypoint(const ClientWaypointObject &w) override
        {
            const std::map<const ClientWaypointObject *, UIColor>::const_iterator i = colors.find(&w);
            return i == colors.end() ? UIColor(1, 2, 3, 255) : i->second;
        }

        void setUseWaypointMonitor(bool on) override { useMonitor = on; log.push_back(on ? "monitor:1" : "monitor:0"); }
        bool getShowGroupWaypointsTab() override { return groupTab; }
        bool getShowWaypointIndicators() override { return indicators; }
        void setShowWaypointIndicators(bool on) override { indicators = on; log.push_back(on ? "indicators:1" : "indicators:0"); }
        bool getSingleWaypointModeDefault() override { return singleDefault; }
        bool getLoadListSettings() override { return true; }
        void addPreferencesReceiver(PreferencesReceiver &r) override { receivers.push_back(&r); log.push_back("addReceiver"); }
        void removePreferencesReceiver(PreferencesReceiver &r) override
        {
            for (size_t i = 0; i < receivers.size(); ++i)
                if (receivers[i] == &r) { receivers.erase(receivers.begin() + static_cast<long>(i)); break; }
            log.push_back("removeReceiver");
        }
        void settingsSaveInteger(const std::string &o, const char *n, int v) override { ints[o + "/" + n] = v; }
        bool settingsLoadInteger(const std::string &o, const char *n, int &v) override { auto i = ints.find(o + "/" + n); if (i == ints.end()) return false; v = i->second; return true; }
        void settingsSaveBoolean(const std::string &o, const char *n, bool v) override { bools[o + "/" + n] = v; }
        bool settingsLoadBoolean(const std::string &o, const char *n, bool &v) override { auto i = bools.find(o + "/" + n); if (i == bools.end()) return false; v = i->second; return true; }
        void settingsSaveString(const std::string &o, const char *n, const UIString &v) override { strs[o + "/" + n] = v; }
        bool settingsLoadString(const std::string &o, const char *n, UIString &v) override { auto i = strs.find(o + "/" + n); if (i == strs.end()) return false; v = i->second; return true; }

        // the tree stand-in
        UIDataSourceContainer *treeGetContainer(UIWidget &t) override { return static_cast<TestTree &>(t).container; }
        void treeSetContainer(UIWidget &t, UIDataSourceContainer *c, bool) override
        {
            TestTree &tree = static_cast<TestTree &>(t);
            if (c == tree.container)
                return;
            if (c)
                c->Attach(&t);
            if (tree.container)
                tree.container->Detach(&t);
            tree.container = c;
            log.push_back(c ? "treeSet" : "treeSetNull");
        }
        int treeGetSelectedRow(UIWidget &t) override { return static_cast<TestTree &>(t).selectedRow; }
        void treeSelectRow(UIWidget &t, int row) override { static_cast<TestTree &>(t).selectedRow = row; log.push_back("treeSelect:" + std::to_string(row)); }
        UIBaseObject *treeGetNodeAt(UIWidget &t, int row) override
        {
            const std::vector<UIBaseObject *> r = static_cast<TestTree &>(t).rows();
            return row >= 0 && row < static_cast<int>(r.size()) ? r[static_cast<size_t>(row)] : nullptr;
        }
        int treeFindRowOfNode(UIWidget &t, const UIBaseObject *node, int *parentRow) override
        {
            const std::vector<UIBaseObject *> r = static_cast<TestTree &>(t).rows();
            for (size_t i = 0; i < r.size(); ++i)
                if (r[i] == node)
                {
                    if (parentRow)
                        *parentRow = static_cast<int>(i);
                    return 1;
                }
            if (parentRow)
                *parentRow = 0;
            return 0;
        }
        void treeExpandRow(UIWidget &t, int row) override { static_cast<TestTree &>(t).expandedRows.push_back(row); }
        void treeShowRow(UIWidget &t, int row) override { ++static_cast<TestTree &>(t).showRowCalls; log.push_back("treeShow:" + std::to_string(row)); }
        void treeClear(UIWidget &t) override { TestTree &tree = static_cast<TestTree &>(t); ++tree.clearCalls; if (tree.container) tree.container->Clear(); }
        bool treeHitTest(UIWidget &, const UIPoint &, int &row) override { row = hitRow; return hitRow >= 0; }
        int hitRow = -1;
        int volumeGetSelectedIndex(UIWidget &v) override { return static_cast<TestVolumePage &>(v).selectedIndex; }
        void volumeSetSelectedIndex(UIWidget &v, int i) override { static_cast<TestVolumePage &>(v).selectedIndex = i; }
        void effectorCancel(UIWidget &t, UIBaseObject &) override { log.push_back("effCancel:" + t.GetName()); }
        void effectorExecute(UIWidget &t, UIBaseObject &) override { log.push_back("effExec:" + t.GetName()); }

        CuiMediator *createContainerWindow(UIPage &page, int flags) override
        {
            window = new FakeMediator(page);
            windowFlags = flags;
            return window;
        }
        SwgCuiDatapadViewer *createViewer(UIPage &page, int type) override
        {
            FakeViewer *v = new FakeViewer(page, type);
            viewers.push_back(v);
            return v;
        }
        void addViewerToWindow(CuiMediator &, SwgCuiDatapadViewer &v) override { windowOps.push_back("add" + std::to_string(static_cast<FakeViewer &>(v).type)); }
        void removeViewerFromWindow(CuiMediator &, SwgCuiDatapadViewer &v) override { windowOps.push_back("remove" + std::to_string(static_cast<FakeViewer &>(v).type)); }

        bool loadLocations() override { locationsLoaded = !planets.empty(); log.push_back(locationsLoaded ? "load" : "loadFailed"); return locationsLoaded; }
        void unloadLocations() override { locationsLoaded = false; log.push_back("unload"); }
        int getPlanetCount() override { return static_cast<int>(planets.size()); }
        std::string getPlanetName(int p) override { return planets[static_cast<size_t>(p)].name; }
        std::string getPlanetTerrain(int p) override { return planets[static_cast<size_t>(p)].terrain; }
        int getLocationCount(int p) override { return static_cast<int>(planets[static_cast<size_t>(p)].names.size()); }
        std::string getLocationName(int p, int l) override { return planets[static_cast<size_t>(p)].names[static_cast<size_t>(l)]; }
        bool getLocationPosition(int p, int l, float &x, float &y, float &z) override
        {
            const Vector &v = planets[static_cast<size_t>(p)].positions[static_cast<size_t>(l)];
            x = v.x; y = v.y; z = v.z;
            return true;
        }
        std::string getLocationTerrain(int p, int l) override { return planets[static_cast<size_t>(p)].zones[static_cast<size_t>(l)]; }
        bool teleportOffline(const std::string &terrain, const std::string &zone, bool changed, const Vector &pos) override
        {
            char b[200];
            std::snprintf(b, sizeof(b), "teleport:%s:%s:%d:%g,%g,%g", terrain.c_str(), zone.c_str(), changed ? 1 : 0, pos.x, pos.y, pos.z);
            log.push_back(b);
            return offlineTeleportResult;
        }
        void activateLoadingScreen() override { log.push_back("loading"); }

        void getQuestCategories(bool excludeCompleted, std::vector<Unicode::String> &out) override { lastExcludeCompleted = excludeCompleted; out = questCategories; }
        void getQuestsOfCategory(const Unicode::String &c, bool, std::vector<SwgCuiDatapadQuestEntry> &out) override
        {
            out.clear();
            std::string name;
            for (char16_t ch : c)
                name += static_cast<char>(ch);
            const auto i = questsByCategory.find(name);
            if (i != questsByCategory.end())
                out = i->second;
        }
        void getQuestTasks(const std::string &q, bool, std::vector<SwgCuiDatapadQuestEntry> &out) override
        {
            out.clear();
            const auto i = tasksByQuest.find(q);
            if (i != tasksByQuest.end())
                out = i->second;
        }
        Unicode::String getQuestDescription(const std::string &q) override
        {
            const auto i = questDescriptions.find(q);
            return i == questDescriptions.end() ? Unicode::String() : i->second;
        }
        Unicode::String formatTimeDuration(int s) override { const std::string t = std::to_string(s) + "s"; return Unicode::String(t.begin(), t.end()); }
        bool questTaskIsComplete(uint32_t crc, int task) override { return completedTasks.count(std::make_pair(crc, task)) != 0; }
    };

    // ---- game objects -----------------------------------------------------------------------------------------------------------------------------------------------------------
    // a waypoint built from a synthetic template and filled through its shared baseline package (tests/datapad/planet_tests.inc)
    inline ClientWaypointObject *makeWaypoint(const std::string &planet, float x, float y, float z, bool visible, bool active, const std::string &color, const std::string &name)
    {
        ClientWaypointObjectTemplate *tpl = new ClientWaypointObjectTemplate("object/waypoint/test/shared_x.iff");
        ClientWaypointObject *w = new ClientWaypointObject(tpl);
        Archive::ByteStream p;
        Archive::put(p, static_cast<uint16_t>(12));
        Archive::put(p, 0.0f);
        Archive::put(p, std::string("obj_n")); Archive::put(p, static_cast<uint32_t>(0)); Archive::put(p, std::string("waypoint"));
        Archive::put(p, Unicode::String(name.begin(), name.end()));
        Archive::put(p, static_cast<int32_t>(1));
        Archive::put(p, static_cast<int32_t>(0));
        Archive::put(p, x); Archive::put(p, y); Archive::put(p, z);
        Archive::put(p, static_cast<uint8_t>(active ? 1 : 0));
        Archive::put(p, static_cast<int64_t>(0));
        Archive::put(p, planet);
        Archive::put(p, Unicode::String());
        Archive::put(p, static_cast<uint8_t>(visible ? 1 : 0));
        Archive::put(p, color);
        w->applyBaselines(ClientObject::PI_shared, p);
        static int64_t nextId = 7000;
        w->setNetworkId(NetworkId(nextId++));
        if (NetworkIdManager::getObjectById(w->getNetworkId()) != w)
            NetworkIdManager::addObject(*w);
        return w;
    }

    // a plain client object with a volume container (the datapad)
    inline ClientObject *makeContainerObject(int totalVolume)
    {
        ClientObjectTemplate *tpl = new ClientObjectTemplate("object/tangible/test/shared_x.iff");
        ClientObject *o = new ClientObject(tpl);
        static int64_t nextId = 9000;
        o->setNetworkId(NetworkId(nextId++));
        o->addProperty(*new VolumeContainer(*o, totalVolume));
        if (NetworkIdManager::getObjectById(o->getNetworkId()) != o)
            NetworkIdManager::addObject(*o);
        return o;
    }

    inline void putInContainer(Object &container, Object &item, int volume = 1)
    {
        VolumeContainer *vc = dynamic_cast<VolumeContainer *>(container.getContainerProperty());
        if (!item.getContainedByProperty())
            item.addProperty(*new ContainedByProperty(item, 0));
        if (!container.getContainedByProperty())
            container.addProperty(*new ContainedByProperty(container, 0));
        if (!dynamic_cast<VolumeContainmentProperty *>(item.getContainerProperty()))
            item.addProperty(*new VolumeContainmentProperty(item, volume));
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (vc)
            vc->add(item, error);
    }

    // an object (the player, the camera) at a position with a facing: the third column of the transform is the facing (kx, 0, kz)
    inline Object *makeObjectAt(float x, float y, float z, float yawRadians)
    {
        ClientObjectTemplate *tpl = new ClientObjectTemplate("object/tangible/test/shared_x.iff");
        ClientObject *o = new ClientObject(tpl);
        Transform t;
        t.setPosition_p(Vector(x, y, z));
        t.yaw_l(yawRadians);
        o->setTransform_o2p(t);
        return o;
    }
}

#endif
