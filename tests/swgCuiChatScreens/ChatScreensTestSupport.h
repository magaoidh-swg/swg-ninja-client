// ChatScreensTestSupport.h -- TEST-ONLY helpers of the chat screen tests: a page loader that knows the widgets the chat room screens ask for (with a stand-in for
// UITreeView, which is not implemented), a recording workspace and a tree host that stands in for UITreeView.
#ifndef SWG_TESTS_SWGCUICHATSCREENS_SUPPORT_H
#define SWG_TESTS_SWGCUICHATSCREENS_SUPPORT_H

#include "CuiChatHost.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "SwgCuiChatRoomsHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIFontCharacter.h"
#include "UIImageStyle.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIList.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UIUnknown.h"

#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <typeinfo>
#include <vector>

namespace ChatScreensTest
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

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

    // UITreeView stand-in: a widget of type TUITreeView holding the data source container and the selection
    class TestTree : public UIUnknown
    {
    public:
        TestTree() : container(nullptr), selectedRow(-1) {}
        virtual bool IsA(const UITypeID t) const { return t == TUITreeView || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "TreeView"; }
        virtual UIBaseObject *Clone() const { return new TestTree; }
        UIDataSourceContainer *container;
        int selectedRow;
        std::vector<UIBaseObject *> rows;      // the node of every row
        int setCalls = 0;
        virtual ~TestTree() {}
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
            AddToken("List", &m_list);
            AddToken("Table", &m_table);
            AddToken("Sliderbar", &m_slider);
            AddToken("ImageStyle", &m_imageStyle);
            AddToken("TreeView", &m_tree);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIList> m_list;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<UIImageStyle> m_imageStyle;
        UIStandardLoader<TestTree> m_tree;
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

    template <class T> T *child(UIBaseObject &page, const char *name) { return dynamic_cast<T *>(page.GetObjectFromPath(name)); }

    // gives the text boxes, lists and tables of a page tree what the real pages have (a style, a data source / a table model with its four columns)
    inline void equipWidgets(UIBaseObject &o)
    {
        if (UITextbox *const tb = dynamic_cast<UITextbox *>(&o))
        {
            tb->SetStyle(sharedTextboxStyle());
            return;
        }
        if (UIList *const list = dynamic_cast<UIList *>(&o))
        {
            if (!list->GetDataSource())
                list->SetDataSource(new UIDataSource);
            return;
        }
        if (UITable *const table = dynamic_cast<UITable *>(&o))
        {
            if (!table->GetTableModel())
            {
                UITableModelDefault *const model = new UITableModelDefault;
                UIDataSourceContainer *const columns = new UIDataSourceContainer;
                for (int i = 0; i < 4; ++i)
                {
                    UIDataSource *const column = new UIDataSource;
                    column->SetName("c" + std::to_string(i));
                    column->SetProperty(UILowerString("Type"), W(i == 0 ? "text" : "image"));
                    columns->AddChild(column);
                }
                model->SetDataSourceContainer(columns);
                table->SetTableModel(model);
            }
            return;
        }
        if (TestTree *const tree = dynamic_cast<TestTree *>(&o))
        {
            if (!tree->container)
            {
                tree->container = new UIDataSourceContainer;
                tree->container->Attach(nullptr);              // the tree view owns its container
            }
            return;
        }
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            equipWidgets(**i);
    }


    // a CuiChatHost that forwards everything to the host that was installed before it, except localize (the text is "ch:<name>" / "<id>") and findChatRoomShortPath (the part after
    // the last dot of the room path) -- the two leaves the channel ids of the chat window need
    class TabEditorChatHost : public CuiChatHost
    {
    public:
        explicit TabEditorChatHost(CuiChatHost &base) : m_base(base) {}
        CuiChat::ObjectHandle getObjectById(int64_t id) override { return m_base.getObjectById(id); }
        Unicode::String getLocalizedName(CuiChat::ObjectHandle object) override { return m_base.getLocalizedName(object); }
        int64_t getNetworkId(CuiChat::ObjectHandle object) override { return m_base.getNetworkId(object); }
        CuiChat::ObjectHandle asCreature(CuiChat::ObjectHandle object) override { return m_base.asCreature(object); }
        bool creatureHasPlayerObject(CuiChat::ObjectHandle creature) override { return m_base.creatureHasPlayerObject(creature); }
        bool creatureIsAwayFromKeyBoard(CuiChat::ObjectHandle creature) override { return m_base.creatureIsAwayFromKeyBoard(creature); }
        uint32_t getCreatureMood(CuiChat::ObjectHandle creature) override { return m_base.getCreatureMood(creature); }
        void clientSetMoodTemporary(CuiChat::ObjectHandle creature, uint32_t mood, float seconds) override { m_base.clientSetMoodTemporary(creature, mood, seconds); }
        CuiChat::ObjectHandle getLookAtTarget(CuiChat::ObjectHandle creature) override { return m_base.getLookAtTarget(creature); }
        CuiChat::ObjectHandle getPlayer() override { return m_base.getPlayer(); }
        CuiChat::ObjectHandle getPlayerCreature() override { return m_base.getPlayerCreature(); }
        CuiChat::ObjectHandle getPlayerPilotedShip() override { return m_base.getPlayerPilotedShip(); }
        CuiChat::ObjectHandle getClientPlayer() override { return m_base.getClientPlayer(); }
        bool isNetworkScene() override { return m_base.isNetworkScene(); }
        bool getSinglePlayer() override { return m_base.getSinglePlayer(); }
        bool isSpaceScene() override { return m_base.isSpaceScene(); }
        bool isProfanityFiltered() override { return m_base.isProfanityFiltered(); }
        Unicode::String filterText(const Unicode::String &text) override { return m_base.filterText(text); }
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, int64_t &id) override { return m_base.getPlayerPath(loginId, clusterName, playerName, id); }
        std::string getGameChatCode() override { return m_base.getGameChatCode(); }
        bool hasPlayerObject() override { return m_base.hasPlayerObject(); }
        bool playerComprehendsLanguage(uint32_t language) override { return m_base.playerComprehendsLanguage(language); }
        bool playerSpeaksLanguage(uint32_t language) override { return m_base.playerSpeaksLanguage(language); }
        uint32_t getPlayerSpokenLanguage() override { return m_base.getPlayerSpokenLanguage(); }
        bool getShowAFKSpeech() override { return m_base.getShowAFKSpeech(); }
        bool getShowNPCSpeech() override { return m_base.getShowNPCSpeech(); }
        bool getChatAutoEmote() override { return m_base.getChatAutoEmote(); }
        uint32_t getChatBubbleFlags() override { return m_base.getChatBubbleFlags(); }
        std::string getUiLocale() override { return m_base.getUiLocale(); }
        Unicode::String processRaw(const Unicode::String &text, CuiChat::ObjectHandle source, CuiChat::ObjectHandle target, CuiChat::ObjectHandle other) override { return m_base.processRaw(text, source, target, other); }
        Unicode::String processStringId(const StringId &id, const Unicode::String &sourceName, const Unicode::String &targetName, const Unicode::String &otherName) override { return m_base.processStringId(id, sourceName, targetName, otherName); }
        void enqueueSpatialChatCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) override { m_base.enqueueSpatialChatCommand(commandHash, targetId, params); }
        void sendFakeSystemMessage(const Unicode::String &message) override { m_base.sendFakeSystemMessage(message); }
        void sendSocial(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk) override { m_base.sendSocial(targetId, socialType, animationOk, textOk); }
        void processWhisperMessage(int64_t sourceId, int64_t targetId, bool otherPlayersWhisper) override { m_base.processWhisperMessage(sourceId, targetId, otherPlayersWhisper); }
        void sendToRoom(uint32_t roomId, const Unicode::String &text, const Unicode::String &outOfBand) override { m_base.sendToRoom(roomId, text, outOfBand); }
        CuiChat::ObjectHandle findObjectByLocalizedAbbrev(CuiChat::ObjectHandle around, const Unicode::String &abbrev) override { return m_base.findObjectByLocalizedAbbrev(around, abbrev); }
        void enqueueChatBubble(CuiChat::ObjectHandle speaker, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint32_t volume) override { m_base.enqueueChatBubble(speaker, text, chatType, mood, volume); }
        void enterChatRoom(const std::string &roomName, const Unicode::String &password) override { m_base.enterChatRoom(roomName, password); }
        void getLocalTime(int &hour, int &minute, int &second) override { m_base.getLocalTime(hour, minute, second); }
        void settingsSaveInteger(const std::string &owner, const std::string &name, int value) override { m_base.settingsSaveInteger(owner, name, value); }
        void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value) override { m_base.settingsSaveData(owner, name, value); }
        void settingsSaveBoolean(const std::string &owner, const std::string &name, bool value) override { m_base.settingsSaveBoolean(owner, name, value); }
        void settingsSaveString(const std::string &owner, const std::string &name, const Unicode::String &value) override { m_base.settingsSaveString(owner, name, value); }
        bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value) override { return m_base.settingsLoadInteger(owner, name, value); }
        bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value) override { return m_base.settingsLoadData(owner, name, value); }
        bool settingsLoadBoolean(const std::string &owner, const std::string &name, bool &value) override { return m_base.settingsLoadBoolean(owner, name, value); }
        bool settingsLoadString(const std::string &owner, const std::string &name, Unicode::String &value) override { return m_base.settingsLoadString(owner, name, value); }
        Unicode::String localize(const StringId &id) override { return Unicode::narrowToWide("ch:" + id.getText()); }
        bool findChatRoomShortPath(const std::string &roomName, std::string &shortPath) override
        {
            const size_t dot = roomName.rfind('.');
            shortPath = dot == std::string::npos ? roomName : roomName.substr(dot + 1);
            return true;
        }
    private:
        CuiChatHost &m_base;
    };

    // a workspace that remembers what the screens do with it
    struct FakeWorkspace : public CuiWorkspaceHost
    {
        FakeWorkspace() : page(nullptr), closes(0), focuses(0) {}
        UIPage *page;
        int closes, focuses;
        std::vector<CuiMediator *> mediators;
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &m) const
        {
            for (size_t i = 0; i < mediators.size(); ++i)
                if (mediators[i] == &m)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &m) { mediators.push_back(&m); m.setContainingWorkspace(this); }
        virtual void focusMediator(CuiMediator &, bool) { ++focuses; }
        virtual void close(CuiMediator &) { ++closes; }
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return *page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &t)
        {
            for (size_t i = 0; i < mediators.size(); ++i)
                if (typeid(*mediators[i]) == t)
                    return mediators[i];
            return nullptr;
        }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}
    };

    // the tree host: the TestTree stand-in answers every question; actions are recorded
    struct TestTreeHost : public SwgCuiChatRoomsHost
    {
        std::vector<std::string> actions;
        virtual UIDataSourceContainer *treeGetContainer(UIWidget &tree) { TestTree *t = dynamic_cast<TestTree *>(&tree); return t ? t->container : nullptr; }
        virtual void treeSetContainer(UIWidget &tree, UIDataSourceContainer *c, bool rebuild)
        {
            TestTree *t = dynamic_cast<TestTree *>(&tree);
            if (!t)
                return;
            ++t->setCalls;
            if (c)
                t->container = c;
            (void)rebuild;
        }
        virtual int treeGetSelectedRow(UIWidget &tree) { TestTree *t = dynamic_cast<TestTree *>(&tree); return t ? t->selectedRow : -1; }
        virtual UIBaseObject *treeGetNodeAt(UIWidget &tree, int row)
        {
            TestTree *t = dynamic_cast<TestTree *>(&tree);
            return t && row >= 0 && row < static_cast<int>(t->rows.size()) ? t->rows[static_cast<size_t>(row)] : nullptr;
        }
        virtual bool performAction(const std::string &action, const Unicode::String &parameter) { actions.push_back(action + "(" + N(parameter) + ")"); return true; }
    };
}

#endif
