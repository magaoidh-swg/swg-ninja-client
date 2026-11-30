// CommunityTestSupport.h -- TEST-ONLY helpers of the community window tests: a page loader with the widgets the six community pages use, the page documents, synthetic data tables, and the
// recording hosts (SwgCuiCommunityHost, SwgCuiCharacterHost, CuiManagersHost, CommunityManager::Host through tests/communityManagers).
#ifndef SWG_TESTS_SWGCUICOMMUNITY_SUPPORT_H
#define SWG_TESTS_SWGCUICOMMUNITY_SUPPORT_H

#include "AbstractFile.h"
#include "CuiManagersHost.h"
#include "CuiMediator.h"
#include "GameNetworkMessage.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedUtility.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCommunityHost.h"
#include "SyntheticTables.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIFontCharacter.h"
#include "UIList.h"
#include "UIListStyle.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace CommunityUi
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline UIString W(const std::string &s) { return UIString(s.begin(), s.end()); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // the localization manager every test installs: every table is missing, so StringId::localize gives "[table]:text"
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

    // the foundation services the data table loader needs (the per thread data, the block manager the cells come from, the data table manager)
    inline void installFoundation()
    {
        static bool done = false;
        if (done)
            return;
        done = true;
        PerThreadData::install();
        MemoryBlockManager::install(false);
        SetupSharedUtility::install();
    }

    // ---- synthetic data tables ----------------------------------------------------------------------------------------------------------------------------------
    class TableProvider : public IffProvider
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

    // datatables/matchmaking/matchmaking.iff: the columns "category" (0), "type" (1); the row number of a type is its match making bit
    struct MatchRow
    {
        const char *category;
        const char *type;
    };
    inline std::string matchmakingTable(const MatchRow *rows, size_t count)
    {
        std::vector<std::string> cols, types;
        cols.push_back("category");
        cols.push_back("type");
        types.push_back("s");
        types.push_back("s");
        std::vector<std::vector<std::string> > r;
        for (size_t i = 0; i < count; ++i)
        {
            std::vector<std::string> row;
            row.push_back(rows[i].category);
            row.push_back(rows[i].type);
            r.push_back(row);
        }
        return SyntheticTables::table(cols, types, r);
    }

    // datatables/player/pvp_factions.iff: one string column "stringIdLabel"
    inline std::string factionTable(const std::vector<std::string> &labels)
    {
        std::vector<std::string> cols, types;
        cols.push_back("stringIdLabel");
        types.push_back("s");
        std::vector<std::vector<std::string> > r;
        for (size_t i = 0; i < labels.size(); ++i)
            r.push_back(std::vector<std::string>(1, labels[i]));
        return SyntheticTables::table(cols, types, r);
    }

    // ---- pages ---------------------------------------------------------------------------------------------------------------------------------------
    // a text box / combo box style (UITextbox's text code needs one): a synthetic 12 pixel font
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

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("ComboBox", &m_combo);
            AddToken("List", &m_list);
            AddToken("Table", &m_table);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Sliderbar", &m_slider);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIComboBox> m_combo;
        UIStandardLoader<UIList> m_list;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UISliderbar> m_slider;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        if (!root)
            return nullptr;
        root->Link();
        return dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root);
    }

    inline UIWidget *widget(UIPage &page, const char *path) { return dynamic_cast<UIWidget *>(page.GetObjectFromPath(path)); }

    // a table model with `columns` empty column data sources, set on the table (as the page designer leaves the tables)
    inline UITableModelDefault *attachModel(UITable &table, int columns)
    {
        UITableModelDefault *const model = new UITableModelDefault;
        UIDataSourceContainer *const container = new UIDataSourceContainer;
        for (int i = 0; i < columns; ++i)
        {
            UIDataSource *const column = new UIDataSource;
            column->SetProperty(UILowerString("Type"), UIString(u"text"));       // the column's cell type
            container->AddChild(column);
        }
        model->SetDataSourceContainer(container);
        table.SetTableModel(model);
        return model;
    }

    // gives every combo box of the page tree a data source and a text box style (the real pages have both; the ComboBox constructor has neither); every text box a style
    inline void equip(UIBaseObject &o)
    {
        if (UIComboBox *const combo = dynamic_cast<UIComboBox *>(&o))
        {
            if (!combo->GetDataSource())
            {
                combo->SetDataSource(new UIDataSource);
                combo->SetTextboxStyle(sharedTextboxStyle());
            }
            return;
        }
        if (UITextbox *const box = dynamic_cast<UITextbox *>(&o))
        {
            if (!box->GetStyle())
                box->SetStyle(sharedTextboxStyle());
        }
        if (UIList *const list = dynamic_cast<UIList *>(&o))
        {
            if (!list->GetDataSource())
                list->SetDataSource(new UIDataSource);
            if (!list->GetStyle())
            {
                static UIListStyle *listStyle = nullptr;       // the real lists have a style (GetTotalRowExtents reads it unconditionally)
                if (!listStyle)
                {
                    listStyle = new UIListStyle;
                    listStyle->SetName("lstyle");
                    listStyle->Attach(nullptr);
                }
                list->SetStyle(listStyle);
            }
        }
        if (UITable *const table = dynamic_cast<UITable *>(&o))
        {
            if (!table->GetTableModel())
                attachModel(*table, 4);
        }
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            equip(**i);
    }

    // ---- the page documents (every widget the constructors of the original look up; the sub pages carry their own CodeData) ---------------------------------------
    const char *const kIgnorePage =
        "<Page Name='pageIgnore' Size='400,300'><Data Name='CodeData'/><Button Name='buttonRemove'/><Button Name='buttonAdd'/><Textbox Name='textboxName' Size='100,20'/>"
        "<List Name='listIgnore' Size='100,100'/></Page>";
    const char *const kFriendPage =
        "<Page Name='pageFriend' Size='400,300'><Data Name='CodeData'/><Button Name='buttonRemove'/><Button Name='buttonMailGroup'/><Button Name='buttonSelectAll'/>"
        "<Button Name='buttonAdd'/><Button Name='buttonClear'/><Textbox Name='textboxName' Size='100,20'/><Textbox Name='textboxGroup' Size='100,20'/>"
        "<ComboBox Name='comboGroup' Size='100,20'/><Textbox Name='textboxComment' Size='100,20'/><Checkbox Name='checkNotify'/><Checkbox Name='checkHideOffline'/>"
        "<Checkbox Name='checkRemoveConfirmation'/><Table Name='tableFriends' Size='300,100'/></Page>";
    const char *const kHistoryPage = "<Page Name='pageHistory' Size='400,300'><Data Name='CodeData'/><Table Name='TableHistory' Size='300,100'/></Page>";
    const char *const kSearchPage =
        "<Page Name='pageSearch' Size='400,300'><Data Name='CodeData'/><ComboBox Name='comboSpecies' Size='100,20'/><ComboBox Name='comboFaction' Size='100,20'/>"
        "<ComboBox Name='comboProfession' Size='100,20'/><ComboBox Name='comboTitle' Size='100,20'/><Button Name='buttonSearch'/><Checkbox Name='checkGroup'/>"
        "<Checkbox Name='checkNewbie'/><Checkbox Name='checkRolePlayer'/><List Name='listSearchResults' Size='300,100'/></Page>";
    const char *const kCharacterPage =
        "<Page Name='pageCharacter' Size='400,300'><Data Name='CodeData'/><Text Name='textName' Size='100,20'/><Text Name='textBirthDate' Size='100,20'/>"
        "<Text Name='textBirthPlanet' Size='100,20'/><Text Name='textSpecies' Size='100,20'/><Text Name='textBio' Size='200,100'/><Checkbox Name='checkGroup'/>"
        "<Checkbox Name='checkMakeSearchable'/><Checkbox Name='checkNewbie'/><Checkbox Name='checkRolePlayer'/><Checkbox Name='checkAwayFromKeyboard'/>"
        "<Checkbox Name='checkDisplayingFactionRank'/><ComboBox Name='comboTitle' Size='100,20'/><ComboBox Name='comboLanguage' Size='100,20'/>"
        "<List Name='listBadges' Size='100,100'/></Page>";
    const char *const kPersonalPage =
        "<Page Name='pagePersonal' Size='400,300'><Data Name='CodeData'/><Button Name='prefButtonRemove'/><Button Name='prefButtonAdd'/><Button Name='buttonPrefReset'/>"
        "<ComboBox Name='prefComboCategory' Size='100,20'/><ComboBox Name='prefComboType' Size='100,20'/><ComboBox Name='prefCombotime' Size='100,20'/>"
        "<List Name='prefListAll' Size='100,100'/><Button Name='profileButtonRemove'/><Button Name='profileButtonAdd'/><Button Name='buttonProfileReset'/>"
        "<ComboBox Name='profileComboCategory' Size='100,20'/><ComboBox Name='profileComboType' Size='100,20'/><Checkbox Name='profileCheck'/>"
        "<Text Name='sensitivePercent' Size='50,20'/><Sliderbar Name='sensitiveSlider' Size='100,20'/><List Name='profileListAll' Size='100,100'/></Page>";

    inline std::string communityDoc()
    {
        return std::string("<Page Name='top' Size='800,600'><Page Name='community' Size='600,400'><Data Name='CodeData'/>") + kPersonalPage + kHistoryPage + kCharacterPage +
               kSearchPage + kFriendPage + kIgnorePage +
               "<Button Name='buttonDone'/><TabbedPane Name='tabs' Size='400,20' DataSource='tabData'/>"
               "<DataSource Name='tabData'><Data Name='t0'/><Data Name='t1'/><Data Name='t2'/><Data Name='t3'/><Data Name='t4'/><Data Name='t5'/></DataSource></Page></Page>";
    }

    // ---- hosts -----------------------------------------------------------------------------------------------------------------------------------------
    struct RecordedCommand
    {
        std::string name;
        std::string params;
    };

    struct RecordingCommunityHost : public SwgCuiCommunityHost
    {
        RecordingCommunityHost()
        : playerObject(true), playerName(W("Test Player")), hasName(true), hasSpecies(true), speciesName(W("Human")), title("novice_x"), language(1), hasPersonalId(true),
          haveBio(false), creatureId(4242), hasCreature(true)
        {
        }
        bool playerObject;
        UIString playerName;
        bool hasName, hasSpecies;
        UIString speciesName;
        std::string title;
        int language;
        std::set<int> spoken;
        MatchMakingId personalId;
        bool hasPersonalId;
        bool haveBio;
        UIString bio;
        int64_t creatureId;
        bool hasCreature;
        std::vector<const SkillObject *> skills;
        std::vector<RecordedCommand> commands;
        std::vector<std::string> log;

        virtual void enqueueCommand(const std::string &name, const Unicode::String &params)
        {
            RecordedCommand c;
            c.name = name;
            c.params = N(params);
            commands.push_back(c);
        }
        virtual bool getPlayerCreatureId(NetworkId &id)
        {
            if (!hasCreature)
                return false;
            id = NetworkId(creatureId);
            return true;
        }
        virtual void getPlayerSkills(std::vector<const SkillObject *> &out) { out = skills; }
        virtual bool hasPlayerObject() { return playerObject; }
        virtual bool getPlayerName(Unicode::String &name)
        {
            if (!hasName)
                return false;
            name = playerName;
            return true;
        }
        virtual bool getPlayerSpeciesName(Unicode::String &name)
        {
            if (!hasSpecies)
                return false;
            name = speciesName;
            return true;
        }
        virtual std::string getPlayerTitle() { return title; }
        virtual void setPlayerTitle(const std::string &t)
        {
            log.push_back("title:" + t);
            title = t;
        }
        virtual int getPlayerSpokenLanguage() { return language; }
        virtual bool playerSpeaksLanguage(int id) { return spoken.count(id) != 0; }
        virtual void setPlayerSpokenLanguage(int id)
        {
            log.push_back("language:" + std::to_string(id));
            language = id;
        }
        virtual void toggleFlag(Flag flag) { log.push_back("toggle:" + std::to_string(static_cast<int>(flag))); }
        virtual bool getPlayerPersonalMatchMakingId(MatchMakingId &id)
        {
            if (!hasPersonalId)
                return false;
            id = personalId;
            return true;
        }
        virtual void requestBiography() { log.push_back("requestBiography"); }
        virtual bool haveBiography(Unicode::String &out)
        {
            if (!haveBio)
                return false;
            out = bio;
            return true;
        }
        virtual void setPlayerBiography(const Unicode::String &text, bool send) { log.push_back(std::string("setBiography:") + N(text) + (send ? ":send" : "")); }
        virtual void requestBadges() { log.push_back("requestBadges"); }
    };

    struct RecordingManagersHost : public CuiManagersHost
    {
        std::vector<std::string> actions;
        virtual void performAction(const std::string &id, const Unicode::String &params) { actions.push_back(id + ":" + N(params)); }
    };
}

#endif
