// TravelTestSupport.h -- TEST-ONLY helpers shared by the travel tests: a page loader that knows the widgets the travel terminal and popup help pages use, a synthetic
// datatables/travel/travel.iff for TravelManager, and the recording hosts (CuiManagersHost, SwgCuiTravelHost).
#ifndef SWG_TESTS_SWGCUITRAVEL_SUPPORT_H
#define SWG_TESTS_SWGCUITRAVEL_SUPPORT_H

#include "AbstractFile.h"
#include "CuiManagersHost.h"
#include "CuiMediator.h"
#include "GameNetworkMessage.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedUtility.h"
#include "SwgCuiTravelHost.h"
#include "TravelManager.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIFontCharacter.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace TravelTest
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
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

    // ---- a synthetic datatables/travel/travel.iff ---------------------------------------------------------------------------------------------------------
    namespace iffw
    {
        inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        inline std::string chunk(const char *tag, const std::string &payload)
        {
            std::string s(tag, 4);
            be32(s, static_cast<uint32_t>(payload.size()));
            s += payload;
            return s;
        }
        inline std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
    }

    class TravelTableProvider : public IffProvider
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

    // The planets (the columns) and the square fare matrix (row = "from" planet, column = "to" planet; 0 = no direct route) of a travel table; loads it into TravelManager.
    inline void loadTravelTable(const std::vector<std::string> &planets, const std::vector<std::vector<int> > &fares)
    {
        static TravelTableProvider provider;
        installFoundation();
        std::string cols;
        iffw::le32(cols, static_cast<uint32_t>(planets.size() + 1));
        iffw::cstr(cols, "from");
        for (size_t c = 0; c < planets.size(); ++c)
            iffw::cstr(cols, planets[c]);
        std::string types;
        iffw::cstr(types, "s");
        for (size_t c = 0; c < planets.size(); ++c)
            iffw::cstr(types, "i");
        std::string rows;
        iffw::le32(rows, static_cast<uint32_t>(planets.size()));
        for (size_t r = 0; r < planets.size(); ++r)
        {
            iffw::cstr(rows, planets[r]);
            for (size_t c = 0; c < planets.size(); ++c)
                iffw::le32(rows, static_cast<uint32_t>(fares[r][c]));
        }
        provider.files["datatables/travel/travel.iff"] = iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", rows)));
        IffSource::setProvider(&provider);
        TravelManager::load("datatables/travel/travel.iff");
        IffSource::setProvider(nullptr);
    }

    // ---- pages ---------------------------------------------------------------------------------------------------------------------------------------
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
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("ComboBox", &m_combo);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIComboBox> m_combo;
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

    // the ticket page of the unit test: every widget the constructor asks for; the planet buttons are direct children of the page
    const char *const kTicketDoc =
        "<Page Name='top' Size='800,600'><Page Name='ticket' Size='400,300'><Data Name='CodeData'/>"
        "<ComboBox Name='comboArrivePlanet'/><ComboBox Name='comboArriveLocation'/>"
        "<Checkbox Name='checkRoundTrip'/><Checkbox Name='checkNameToggle'/>"
        "<Text Name='labelNumericCost'/><Button Name='buttonPurchase'/><Button Name='buttonCancel'/><Button Name='buttonSample' Size='20,10'/>"
        "<Page Name='pageGalacticMap'/>"
        "<Page Name='pagePlanets' Size='300,200'>"
        "<Page Name='corellia' Size='300,200'/><Page Name='naboo' Size='300,200'/><Page Name='tatooine' Size='300,200'/></Page>"
        "<Page Name='pagePlanetNames'/><Text Name='textSample' Size='40,10'/>"
        "<Button Name='buttonShowGalaxy'/><Button Name='buttonShowPlanet'/><Text Name='textLoadingStatus'/>"
        "<Page Name='pageCost'/><Checkbox Name='buttonRoundTrip'/><Button Name='buttonTravel'/>"
        "<Button Name='buttonCorellia'/><Button Name='buttonNaboo'/><Button Name='buttonTatooine'/>"
        "</Page></Page>";

    // gives every combo box of the page tree a data source and a text box style (the real pages have both; the ComboBox constructor has neither)
    inline void equipCombos(UIBaseObject &o)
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
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            equipCombos(**i);
    }

    // ---- hosts -----------------------------------------------------------------------------------------------------------------------------------------
    struct Command
    {
        Command() : hash(0), target(0) {}
        uint32_t hash;                  // by-hash enqueue
        std::string name;               // by-name enqueue
        int64_t target;
        std::string params;
    };

    struct RecordingManagersHost : public CuiManagersHost
    {
        RecordingManagersHost() : offline(false), playerId(4242) {}
        bool offline;
        int64_t playerId;
        std::vector<Command> commands;
        std::vector<std::string> sent;             // "<message type> <planet>"
        std::vector<std::string> sentPlanets;

        virtual bool isOfflineMode() { return offline; }
        virtual NetworkId getPlayerNetworkId() { return NetworkId(playerId); }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            Command c;
            c.hash = hash;
            c.target = target.getValue();
            for (size_t i = 0; i < params.size(); ++i)
                c.params += static_cast<char>(params[i]);
            commands.push_back(c);
            return 1;
        }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params)
        {
            Command c;
            c.name = name;
            c.target = target.getValue();
            for (size_t i = 0; i < params.size(); ++i)
                c.params += static_cast<char>(params[i]);
            commands.push_back(c);
            return 1;
        }
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool)
        {
            sent.push_back(message.getCmdName());
        }
    };

    struct RecordingTravelHost : public SwgCuiTravelHost
    {
        RecordingTravelHost() : hasTerrain(true), width(16384.0f), terrainCalls(0), scheduleAccepts(false) {}
        bool hasTerrain;
        float width;
        int terrainCalls;
        bool scheduleAccepts;
        std::vector<std::function<void()> > scheduled;
        std::vector<NetworkId> members;

        virtual bool getTerrainMapWidth(float &w)
        {
            ++terrainCalls;
            if (!hasTerrain)
                return false;
            w = width;
            return true;
        }
        virtual bool scheduleCallback(const std::function<void()> &callback)
        {
            if (!scheduleAccepts)
                return false;
            scheduled.push_back(callback);
            return true;
        }
        virtual void getSpaceGroupLaunchMembers(std::vector<NetworkId> &out) { out = members; }
    };
    // a workspace that only counts the closes the mediators ask for
    struct FakeWorkspace : public CuiWorkspaceHost
    {
        FakeWorkspace() : page(nullptr), closes(0), focuses(0) {}
        UIPage *page;
        int closes, focuses;
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &) const { return false; }
        virtual void addMediator(CuiMediator &) {}
        virtual void focusMediator(CuiMediator &, bool) { ++focuses; }
        virtual void close(CuiMediator &) { ++closes; }
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return *page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return nullptr; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}
    };
}

#endif
