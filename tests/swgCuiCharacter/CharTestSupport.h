// CharTestSupport.h -- TEST-ONLY helpers of the character sheet tests: a page loader that knows the REAL control widgets plus stand-ins for the widgets other libraries own
// (UITable, UIComboBox, UITreeView), and a SwgCuiCharacterHost that records what the screens ask of the rest of the game and answers from plain data.
#ifndef SWG_TESTS_SWGCUICHARACTER_SUPPORT_H
#define SWG_TESTS_SWGCUICHARACTER_SUPPORT_H

#include "SwgCuiCharacterHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <cstring>
#include <list>
#include <set>
#include <map>
#include <string>
#include <vector>

namespace CharTest
{
    // UITable stand-in: the model the screens fill
    class TestTable : public UIUnknown
    {
    public:
        TestTable() : model(nullptr) {}
        virtual bool IsA(const UITypeID t) const { return t == TUITable || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "Table"; }
        virtual UIBaseObject *Clone() const { return new TestTable; }
        UITableModelDefault *model;
        virtual ~TestTable() {}
    };

    // UIComboBox stand-in
    class TestCombo : public UIUnknown
    {
    public:
        TestCombo() : selected(-1) {}
        virtual bool IsA(const UITypeID t) const { return t == TUIComboBox || UIUnknown::IsA(t); }
        virtual const char *GetTypeName() const { return "ComboBox"; }
        virtual UIBaseObject *Clone() const { return new TestCombo; }
        std::vector<std::pair<UIString, std::string> > items;
        int selected;
        virtual ~TestCombo() {}
    };

    // UITreeView stand-in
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
        virtual ~TestTree() {}
    };

    // UIImage that remembers the last argument of SetWidth (the widget clamps what it stores)
    class RecordingImage : public UIImage
    {
    public:
        RecordingImage() : lastSetWidth(-999999), setWidthCalls(0) {}
        virtual void SetWidth(const UIScalar w) { lastSetWidth = static_cast<int>(w); ++setWidthCalls; UIImage::SetWidth(w); }
        int lastSetWidth;
        int setWidthCalls;
    protected:
        virtual ~RecordingImage() {}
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
            AddToken("Table", &m_table);
            AddToken("ComboBox", &m_combo);
            AddToken("TreeView", &m_tree);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<RecordingImage> m_image;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIButtonStyle> m_buttonStyle;
        UIStandardLoader<TestTable> m_table;
        UIStandardLoader<TestCombo> m_combo;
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

    inline UIString UiW(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string UiN(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // a table model with two text columns, already linked to its container
    inline UITableModelDefault *makeModel()
    {
        UIDataSourceContainer *container = new UIDataSourceContainer;
        container->Attach(nullptr);
        for (int c = 0; c < 2; ++c)
        {
            UIDataSource *ds = new UIDataSource;
            ds->Attach(nullptr);
            ds->SetName(std::string("col") + std::to_string(c));
            ds->SetProperty(UILowerString("Type"), UiW("text"));
            container->AddChild(ds);
        }
        UITableModelDefault *model = new UITableModelDefault;
        model->Attach(nullptr);
        model->SetDataSourceContainer(container);
        return model;
    }

    // the host the screens run against
    struct TestHost : SwgCuiCharacterHost
    {
        std::vector<std::string> log;
        bool ghost = true;
        bool ghostInitialized = true;
        int totalSkillPoints = 0;
        std::vector<SkillMod> skillMods;
        std::vector<Experience> experience;
        std::vector<std::string> commands;
        bool creatureOk = true;
        SwgCuiCharacterCreatureInfo creature;
        SwgCuiCharacterGhostInfo ghostInfo;
        bool useExpMonitor = false;
        std::map<std::string, std::string> commandIcons;
        // badges: bit number -> name
        std::map<int, std::string> badgeNames, badgeDescriptions;
        std::set<std::string> hiddenBadges;

        bool hasPlayerGhost() override { return ghost; }
        bool playerGhostInitialized() override { return ghostInitialized; }
        int getTotalSkillPoints() override { return totalSkillPoints; }
        void getSkillMods(std::vector<SkillMod> &out) override { out = skillMods; }
        void getExperience(std::vector<Experience> &out) override { out = experience; }
        void getCommands(std::vector<std::string> &out) override { out = commands; }
        bool getPlayerCreatureInfo(SwgCuiCharacterCreatureInfo &out) override { out = creature; return creatureOk; }
        bool getPlayerGhostInfo(SwgCuiCharacterGhostInfo &out) override { out = ghostInfo; return ghost; }
        void requestBiography() override { log.push_back("requestBiography"); }
        void requestBadges() override { log.push_back("requestBadges"); }
        void getBadgeNames(const std::vector<uint32_t> &words, bool unearned, std::vector<Unicode::String> &out) override
        {
            out.clear();
            if (words.size() != 15)
                return;
            const std::map<int, std::string> &names = unearned ? badgeDescriptions : badgeNames;
            for (size_t w = 0; w < words.size(); ++w)
                for (int b = 0; b < 32; ++b)
                    if (words[w] & (1u << b))
                    {
                        std::map<int, std::string>::const_iterator f = names.find(static_cast<int>(w) * 32 + b);
                        if (f != names.end())
                            out.push_back(UiW(f->second.c_str()));
                    }
        }
        bool isBadgeNameDisplayed(const Unicode::String &name) override { return hiddenBadges.count(UiN(name)) == 0; }

        void comboClear(UIWidget &c) override { static_cast<TestCombo &>(c).items.clear(); static_cast<TestCombo &>(c).selected = -1; }
        void comboAddItem(UIWidget &c, const Unicode::String &text, const std::string &value) override { static_cast<TestCombo &>(c).items.push_back(std::make_pair(UIString(text.begin(), text.end()), value)); }
        bool comboGetSelectedValue(UIWidget &c, std::string &value) override
        {
            TestCombo &t = static_cast<TestCombo &>(c);
            if (t.selected < 0 || t.selected >= static_cast<int>(t.items.size()))
                return false;
            value = t.items[static_cast<size_t>(t.selected)].second;
            return true;
        }
        void comboSetSelectedIndex(UIWidget &c, int index, bool) override { static_cast<TestCombo &>(c).selected = index; }
        UITableModelDefault *tableGetModel(UIWidget &t) override { return static_cast<TestTable &>(t).model; }
        void tableSetModel(UIWidget &t, UITableModelDefault *m) override { static_cast<TestTable &>(t).model = m ? m : static_cast<TestTable &>(t).model; log.push_back(m ? "tableSet" : "tableClear"); }
        UIDataSourceContainer *treeGetContainer(UIWidget &t) override { return static_cast<TestTree &>(t).container; }
        void treeSetContainer(UIWidget &t, UIDataSourceContainer *c, bool) override { static_cast<TestTree &>(t).container = c ? c : static_cast<TestTree &>(t).container; }
        int treeGetSelectedRow(UIWidget &t) override { return static_cast<TestTree &>(t).selectedRow; }
        void treeSelectRow(UIWidget &t, int row) override { static_cast<TestTree &>(t).selectedRow = row; }
        UIBaseObject *treeGetNodeAt(UIWidget &t, int row) override
        {
            TestTree &tree = static_cast<TestTree &>(t);
            return row >= 0 && row < static_cast<int>(tree.rows.size()) ? tree.rows[static_cast<size_t>(row)] : nullptr;
        }
        void setUseExpMonitor(bool on) override { useExpMonitor = on; log.push_back(on ? "useExpMonitor:1" : "useExpMonitor:0"); }
        bool getUseExpMonitor() override { return useExpMonitor; }
        std::string getCommandIconPath(const std::string &command) override
        {
            std::map<std::string, std::string>::const_iterator f = commandIcons.find(command);
            return f == commandIcons.end() ? std::string() : f->second;
        }
    };
}

#endif
