// ResourceTestSupport.h -- TEST-ONLY helpers shared by the survey and harvester tests: a page loader that knows the widgets the survey and harvester pages use (the pie, runner and tree widgets
// are recording stand-ins: they are not implemented), the recording hosts, the object world (an InstallationObject with its synchronized ui) and the wire encoders for the
// harvester baseline.
#ifndef SWG_TESTS_SWGCUIRESOURCE_SUPPORT_H
#define SWG_TESTS_SWGCUIRESOURCE_SUPPORT_H

#include "AbstractFile.h"
#include "Archive.h"
#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientInstallationSynchronizedUi.h"
#include "ClientObjectExternals.h"
#include "CraftResultHost.h"
#include "CuiMediator.h"
#include "CuiWidgetGroundRadar.h"
#include "InstallationObject.h"
#include "LocalizationManager.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ResourceTestSupportEnc.h"
#include "SwgCuiResourceHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSourceContainer.h"
#include "UIFontCharacter.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITable.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ResTest
{
    inline UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    // every string table is missing: StringId::localize gives the "[table]:text" form
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    // ---- widget stand-ins ----------------------------------------------------------------------------------------------------------------------------
    // a recording UIPie: only the properties the harvester page sets
    class TestPie : public UIWidget
    {
    public:
        static const char *const TypeName;
        TestPie() {}
        virtual const char *GetTypeName() const { return "Pie"; }
        virtual UIBaseObject *Clone() const { return new TestPie; }
        virtual UIStyle *GetStyle() const { return nullptr; }
        virtual void Render(UICanvas &) const {}
        virtual bool SetProperty(const UILowerString &name, const UIString &value)
        {
            if (name == UILowerString("PieValue"))
            {
                pieValue = N(value);
                return true;
            }
            if (name == UILowerString("Font"))
            {
                font = N(value);
                return true;
            }
            return UIWidget::SetProperty(name, value);
        }
        std::string pieValue, font;

    protected:
        virtual ~TestPie() {}
    };

    // the 3D object list viewer: the face the bound widget implements (CraftResultHost::ObjectListViewer), recording
    class TestViewer : public UIPage, public CraftResultHost::ObjectListViewer
    {
    public:
        static const char *const TypeName;
        TestViewer() : object(nullptr), pitch(0.0f) {}
        virtual const char *GetTypeName() const { return "CuiWidget3dObjectListViewer"; }
        virtual UIBaseObject *Clone() const { return new TestViewer; }
        virtual UIWidget &widget() { return *this; }
        virtual float getCameraPitch() const { return pitch; }
        virtual void setCameraLodBias(float) { calls.push_back("lodBias"); }
        virtual void setAutoZoomOutOnly(bool b) { calls.push_back(std::string("zoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { calls.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        virtual void setAlterObjects(bool b) { calls.push_back(std::string("alter:") + (b ? "1" : "0")); }
        virtual void setCameraLookAtCenter(bool b) { calls.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { calls.push_back(std::string("dragYaw:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float f) { calls.push_back(f == 0.0f ? "rotate:0" : "rotate:x"); }
        virtual void setCameraForceTarget(bool b) { calls.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObj(bool b) { calls.push_back(std::string("transformToObj:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { calls.push_back(std::string("lodBiasOverride:") + (b ? "1" : "0")); }
        virtual void setCameraPitch(float f) { pitch = f; }
        virtual void setObject(Object *o) { object = o; calls.push_back(std::string("setObject:") + (o ? "obj" : "null")); }
        virtual void recomputeZoom() { calls.push_back("recomputeZoom"); }
        virtual void clearObjects() { object = nullptr; calls.push_back("clearObjects"); }
        virtual void addObject(Object &o) { object = &o; calls.push_back("addObject"); }
        virtual void setViewDirty(bool b) { calls.push_back(std::string("viewDirty:") + (b ? "1" : "0")); }
        bool called(const std::string &c) const
        {
            for (size_t i = 0; i < calls.size(); ++i)
                if (calls[i] == c)
                    return true;
            return false;
        }
        Object *object;
        float pitch;
        std::vector<std::string> calls;

    protected:
        virtual ~TestViewer() {}
    };

    // the strobe: a placeholder whose type name is "Runner" (CraftWidgets::isRunner)
    class TestRunner : public UIWidget
    {
    public:
        static const char *const TypeName;
        TestRunner() {}
        virtual const char *GetTypeName() const { return "Runner"; }
        virtual UIBaseObject *Clone() const { return new TestRunner; }
        virtual UIStyle *GetStyle() const { return nullptr; }
        virtual void Render(UICanvas &) const {}

    protected:
        virtual ~TestRunner() {}
    };

    // the tree view: rows are the descendants of the data source container in depth first order (everything is expanded)
    class TestTree : public UIPage, public ResourceTreeFace
    {
    public:
        static const char *const TypeName;
        TestTree() : container(nullptr), selected(-1), expanded(false), scrolls(0), scrolledTo(-1), sets(0), clears(0), removedRow(-2) {}
        virtual bool IsA(const UITypeID t) const { return t == TUITreeView || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "TreeView"; }
        virtual UIBaseObject *Clone() const { return new TestTree; }

        virtual void clearData() { ++clears; }
        virtual void removeRowSelection(int row) { removedRow = row; selected = -1; }
        virtual UIDataSourceContainer *getDataSourceContainer() { return container; }
        virtual void setDataSourceContainer(UIDataSourceContainer *c, bool) { container = c; ++sets; selected = -1; }
        virtual void setAllRowsExpanded(bool e) { expanded = e; }
        virtual bool findDataNodeByDataSource(const UIDataSourceContainer &dsc, int &row)
        {
            std::vector<const UIDataSourceContainer *> rows;
            flatten(container, rows);
            for (size_t i = 0; i < rows.size(); ++i)
                if (rows[i] == &dsc)
                {
                    row = static_cast<int>(i);
                    return true;
                }
            return false;
        }
        virtual void selectRow(int row) { selected = row; }
        virtual int getLastSelectedRow() { return selected; }
        virtual void scrollToRow(int row) { ++scrolls; scrolledTo = row; }
        virtual const UIDataSourceContainer *getDataSourceContainerAtRow(int row)
        {
            std::vector<const UIDataSourceContainer *> rows;
            flatten(container, rows);
            return row >= 0 && row < static_cast<int>(rows.size()) ? rows[static_cast<size_t>(row)] : nullptr;
        }
        virtual bool getRowFromPoint(const UIPoint &, int &, bool &) { return false; }

        static void flatten(const UIDataSourceContainer *c, std::vector<const UIDataSourceContainer *> &rows)
        {
            if (!c)
                return;
            const UIDataSourceContainer::DataSourceBaseList &list = c->GetDataSourceBaseList();
            for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = list.begin(); it != list.end(); ++it)
            {
                const UIDataSourceContainer *child = dynamic_cast<const UIDataSourceContainer *>(*it);
                if (child)
                {
                    rows.push_back(child);
                    flatten(child, rows);
                }
            }
        }

        UIDataSourceContainer *container;
        int selected;
        bool expanded;
        int scrolls, scrolledTo, sets, clears, removedRow;

    protected:
        virtual ~TestTree() {}
    };

    // a text box with a style (UITextbox's text code needs one): a synthetic 12 pixel font
    inline UITextboxStyle *sharedTextboxStyle()
    {
        static UITextboxStyle *style = nullptr;
        if (!style)
        {
            UITextStyle *font = new UITextStyle;
            font->SetName("fnt");
            font->SetProperty(UILowerString("Leading"), W("12"));
            for (int c = 32; c < 127; ++c)
            {
                UIFontCharacter *g = new UIFontCharacter;
                g->SetName("g" + std::to_string(c));
                g->SetProperty(UILowerString("Code"), W(std::to_string(c).c_str()));
                g->SetProperty(UILowerString("Advance"), W(std::to_string(5 + (c * 7) % 6).c_str()));
                g->SetProperty(UILowerString("SourceRect"), W("0,0,5,12"));
                g->Attach(nullptr);
                font->AddChild(g);
            }
            font->Attach(nullptr);
            style = new UITextboxStyle;
            style->SetName("tbs");
            style->SetTextStyle(0, font);
        }
        return style;
    }

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Table", &m_table);
            AddToken("Sliderbar", &m_slider);
            AddToken("Textbox", &m_textbox);
            AddToken("Pie", &m_pie);
            AddToken("Runner", &m_runner);
            AddToken("TreeView", &m_tree);
            AddToken("CuiWidget3dObjectListViewer", &m_viewer);
            AddToken("CuiWidgetGroundRadar", &m_radar);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<TestPie> m_pie;
        UIStandardLoader<TestRunner> m_runner;
        UIStandardLoader<TestTree> m_tree;
        UIStandardLoader<TestViewer> m_viewer;
        UIStandardLoader<CuiWidgetGroundRadar> m_radar;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        UIPage *page = root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
        return page;
    }

    // gives the text boxes of a page tree the style their text code needs
    inline void equipTextboxes(UIBaseObject &o)
    {
        if (UITextbox *const box = dynamic_cast<UITextbox *>(&o))
            box->SetStyle(sharedTextboxStyle());
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            equipTextboxes(**i);
    }

    // ---- the pages ---------------------------------------------------------------------------------------------------------------------------------
    const char *const kQuantityDoc =
        "<Page Name='top' Size='800,600'><Page Name='q' Size='300,200'><Data Name='CodeData'/>"
        "<Button Name='buttonOk'/><Button Name='buttonCancel'/><Sliderbar Name='slider'/><Textbox Name='box.textBox' Size='80,20'/>"
        "<Text Name='textResourceName'/><Text Name='textRetrieval'/><Text Name='textDiscard'/></Page></Page>";

    const char *const kHopperDoc =
        "<Page Name='top' Size='800,600'><Page Name='h' Size='400,300'><Data Name='CodeData'/>"
        "<Button Name='buttonOk'/><Button Name='buttonDump'/><Button Name='buttonRetrieve'/><Button Name='buttonDumpAll'/>"
        "<Text Name='textDisplay'/><Table Name='hopperTable' Size='300,200'/></Page></Page>";

    const char *const kSetResourceDoc =
        "<Page Name='top' Size='800,600'><Page Name='s' Size='400,300'><Data Name='CodeData'/>"
        "<Table Name='SetResourceTable' Size='300,200'/><Button Name='buttonOk'/><Button Name='buttonCancel'/></Page></Page>";

    const char *const kExtractionDoc =
        "<Page Name='top' Size='800,600'><Page Name='e' Size='400,300'><Data Name='CodeData'/>"
        "<Page Name='window'/><Button Name='switchon'/><Button Name='switchoff'/><Button Name='buttonchangeresource'/><Button Name='buttonaccesshopper'/>"
        "<Text Name='titlebar'/><Text Name='percentActual'/><Text Name='percentSpec'/><Text Name='piecapacitypercent'/><Text Name='piehealthpercent'/>"
        "<Pie Name='piehealth'/><Pie Name='piecapacity'/><Text Name='nameresource'/>"
        "<Page Name='barresource' Size='0,10'/><Page Name='barbackresource' Size='200,10'/>"
        "<Runner Name='strobeL'/><Runner Name='strobeR'/><Button Name='buttonok'/>"
        "<CuiWidget3dObjectListViewer Name='iconresource' Size='64,64'/><Text Name='efficiencytext'/></Page></Page>";

    const char *const kSurveyDoc =
        "<Page Name='top' Size='800,600'><Page Name='s' Size='500,400'><Data Name='CodeData'/>"
        "<Text Name='resourcetype'/><Button Name='buttonSurvey'/><Button Name='buttonGetSample'/><TreeView Name='resourcetree'/>"
        "<CuiWidget3dObjectListViewer Name='viewer' Size='64,64'/>"
        "<Page Name='mapback' Size='200,100'/><Page Name='sampleIcon' Size='10,10'><Text Name='text'/></Page>"
        "<Page Name='hereIcon' Size='8,6'/><Text Name='textRange'/>"
        "<CuiWidgetGroundRadar Name='map' Size='200,100' Location='20,10'/></Page></Page>";

    // ---- hosts -----------------------------------------------------------------------------------------------------------------------------------
    struct SentCommand
    {
        uint32_t sequence, hash;
        int64_t target;
        std::string params;
    };

    class RecordingQueueHost : public ClientCommandQueue::Host
    {
    public:
        RecordingQueueHost() : playerId(4242) {}
        int64_t playerId;
        std::vector<SentCommand> sent;
        std::vector<std::string> messages;

        virtual bool hasPlayer() const { return true; }
        virtual bool hasPlayerCreature() const { return true; }
        virtual NetworkId getPlayerNetworkId() const { return NetworkId(playerId); }
        virtual NetworkId getPlayerIntendedTarget() const { return NetworkId(); }
        virtual NetworkId findObjectByName(const Unicode::String &) const { return NetworkId(); }
        virtual bool isTestIoWinMode() const { return false; }
        virtual void sendCommandToServer(uint32_t seq, uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            SentCommand c = { seq, hash, target.getValue(), N(params) };
            sent.push_back(c);
        }
        virtual void sendRemoveToServer(uint32_t) {}
        virtual void sendSystemMessage(const Unicode::String &text) { messages.push_back(N(text)); }
        virtual Unicode::String localizeProse(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) { return Unicode::String(); }
        virtual Unicode::String localizeProseTargetStringId(const StringId &, const StringId &) { return Unicode::String(); }
        virtual Unicode::String localize(const StringId &id) { return id.localize(); }
        virtual bool tryLocalize(const StringId &, Unicode::String &) { return false; }
        virtual Unicode::String getLocomotionText(int) { return Unicode::String(); }
        virtual Unicode::String getStateText(int) { return Unicode::String(); }
    };

    class RecordingResourceHost : public SwgCuiResourceHost
    {
    public:
        RecordingResourceHost() : controller(true) {}
        struct Sent { int64_t player, harvester, resource; int amount; bool discard; uint8_t sequence; };
        bool controller;
        std::vector<Sent> sends;
        virtual bool playerHasController(const Object &) { return controller; }
        virtual bool sendEmptyHopper(const NetworkId &player, const NetworkId &harvester, const NetworkId &resource, int amount, bool discard, uint8_t sequence)
        {
            Sent s = { player.getValue(), harvester.getValue(), resource.getValue(), amount, discard, sequence };
            sends.push_back(s);
            return true;
        }
    };

    // records the strobe calls of the harvester page
    class RecordingCraftHost : public CraftResultHost::Host
    {
    public:
        std::vector<std::string> calls;
        virtual void runnerToggleAll(UIWidget &runner, bool on) { calls.push_back(runner.GetName() + (on ? ":toggleAll1" : ":toggleAll0")); }
        virtual void runnerSetPaused(UIWidget &runner, bool paused) { calls.push_back(runner.GetName() + (paused ? ":paused1" : ":paused0")); }
    };

    // ---- the object world ----------------------------------------------------------------------------------------------------------------------
    // the real NetworkIdManager stands behind the object hooks
    inline void installIdHooks()
    {
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
        ClientObjectExternals::hooks().enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); };
    }
}

#endif
