// ShipTestSupport.h -- TEST-ONLY helpers of the ship management tests: a page loader with the real control widgets, in-memory string tables, the documents of synthetic "/space.*" pages and
// a scripted SwgCuiShipManagementHost that records what the screens ask of the game.
#ifndef SWG_TESTS_SHIPMANAGEMENT_SHIPTESTSUPPORT_H
#define SWG_TESTS_SHIPMANAGEMENT_SHIPTESTSUPPORT_H

#include "LocalizationManager.h"
#include "SwgCuiShipManagementHost.h"
#include "TreeFileFactory.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ShipTest
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }
    inline std::string NU(const UIString &s) { return Unicode::wideToNarrow(s); }

    // ---- in-memory string tables: string/en/<table>.stf from a memory file factory -----------------------------------------------------------------------------------------------
    typedef std::map<std::string, std::map<std::string, std::string> > StringTables;
    inline void installLocalization(const StringTables &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (StringTables::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<uint8_t> v;
            auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
            put32(0xabcd);
            v.push_back(1);
            put32(100);
            put32(static_cast<uint32_t>(t->second.size()));
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(0);
                put32(static_cast<uint32_t>(i->second.size()));
                for (size_t k = 0; k < i->second.size(); ++k)
                {
                    v.push_back(static_cast<uint8_t>(i->second[k]));
                    v.push_back(0);
                }
            }
            id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(static_cast<uint32_t>(i->first.size()));
                for (size_t k = 0; k < i->first.size(); ++k)
                    v.push_back(static_cast<uint8_t>(i->first[k]));
            }
            f->add("string/en/" + t->first + ".stf", v);
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ---- the pages ----------------------------------------------------------------------------------------------------------------------------------------------------------------
    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("List", &m_list);
            AddToken("Composite", &m_composite);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIList> m_list;
        UIStandardLoader<UIComposite> m_composite;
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

    // gives the lists of a page tree the data source the real pages have
    inline void equipLists(UIBaseObject &o)
    {
        if (UIList *const list = dynamic_cast<UIList *>(&o))
        {
            if (!list->GetDataSource())
                list->SetDataSource(new UIDataSource);
            return;
        }
        UIBaseObject::UIObjectList kids;
        o.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            equipLists(**i);
    }

    // "/space.shipchoose": the CodeData names are the widget names the constructor looks up (the assets test proves the real page uses the same ones)
    inline const char *shipChooseDocument()
    {
        return "<Page Name='root' Size='800,600'><Page Name='space' Size='800,600'><Page Name='shipchoose' Size='400,300'>"
               "<Data Name='CodeData' shipComp='shipComp' sampleShip='sampleShip' closeButton='closeButton'/>"
               "<Composite Name='shipComp' Size='300,200'/><Page Name='sampleShip' Size='300,100'/><Button Name='closeButton'/>"
               "</Page></Page></Page>";
    }

    // "/space.weapongroupassignment"
    inline const char *weaponGroupDocument()
    {
        return "<Page Name='root' Size='800,600'><Page Name='space' Size='800,600'><Page Name='weapongroupassignment' Size='400,300'>"
               "<Data Name='CodeData' leftlist='leftlist' toplist='toplist' bottomlist='bottomlist' addbutton='addbutton' removebutton='removebutton' "
               "topTextAttribs='topTextAttribs' bottomTextAttribs='bottomTextAttribs'/>"
               "<List Name='leftlist' Size='100,100'/><List Name='toplist' Size='100,100'/><List Name='bottomlist' Size='100,100'/>"
               "<Button Name='addbutton'/><Button Name='removebutton'/><Text Name='topTextAttribs'/><Text Name='bottomTextAttribs'/>"
               "</Page></Page></Page>";
    }

    // ---- the scripted host -------------------------------------------------------------------------------------------------------------------------------------------------------
    class ScriptedHost : public SwgCuiShipManagementHost
    {
    public:
        ScriptedHost() : admin(false), validate(true), pilotedShip(nullptr), performResult(true), playerCreature(nullptr), certified(true) {}
        bool admin;
        bool validate;
        ShipObject *pilotedShip;
        bool performResult;
        CreatureObject *playerCreature;                                                              // null: a client without a game world
        bool certified;                                                                              // the answer of hasCertificationsForItem
        std::vector<std::string> infoBoxes;
        std::vector<std::string> fakeMessages;
        std::vector<std::pair<std::string, std::string> > actions;
        struct Enqueued { std::string command; NetworkId target; std::string params; };
        std::vector<Enqueued> commands;
        struct Ticket { bool shipPresent; NetworkId terminal; bool hasContainer; NetworkId device; };
        std::vector<Ticket> tickets;

        CreatureObject *getPlayerCreature() override { return playerCreature; }
        bool hasCertificationsForItem(const TangibleObject &) override { return certified; }
        ShipObject *getPlayerPilotedShip() override { return pilotedShip; }
        bool isAdmin() override { return admin; }
        bool getValidateShipParkingLocation() override { return validate; }
        void enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params) override
        {
            Enqueued e;
            e.command = name;
            e.target = target;
            e.params = Unicode::wideToNarrow(params);
            commands.push_back(e);
        }
        bool performAction(const std::string &action, const Unicode::String &params) override
        {
            actions.push_back(std::make_pair(action, Unicode::wideToNarrow(params)));
            return performResult;
        }
        void createInfoBox(const Unicode::String &text) override { infoBoxes.push_back(Unicode::wideToNarrow(text)); }
        void sendFakeSystemMessage(const Unicode::String &text) override { fakeMessages.push_back(Unicode::wideToNarrow(text)); }
        void openTicketPurchaseForShip(bool shipPresent, const NetworkId &terminal, bool hasContainer, const NetworkId &device) override
        {
            Ticket t;
            t.shipPresent = shipPresent;
            t.terminal = terminal;
            t.hasContainer = hasContainer;
            t.device = device;
            tickets.push_back(t);
        }
    };
}

#endif
