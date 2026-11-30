// DroidTestSupport.h -- TEST-ONLY helpers of the tests: a page loader with the real control widgets of the droid command page, in-memory string tables, a scripted
// SwgCuiDroidCommandHost and the document of a synthetic "/PDA.droidcommand" page.
#ifndef SWG_TESTS_DROIDCOMMAND_SUPPORT_H
#define SWG_TESTS_DROIDCOMMAND_SUPPORT_H

#include "ClientObject.h"
#include "CuiMediator.h"
#include "LocalizationManager.h"
#include "SwgCuiDroidCommandHost.h"
#include "TreeFileFactory.h"
#include "UIButton.h"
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
#include <vector>

namespace DroidTest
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

    // ---- the page ----------------------------------------------------------------------------------------------------------------------------------------------------------------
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
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIList> m_list;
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

    // the page of the screen: the CodeData names are the widget names (the real page uses the same ones, the assets test proves it); the volume holster is 100 high
    inline const char *pageDocument()
    {
        return "<Page Name='root' Size='800,600'><Page Name='PDA' Size='800,600'><Page Name='droidcommand' Size='400,300'>"
               "<Data Name='CodeData' listLeft='listLeft' listRight='listRight' buttonLoad='buttonLoad' buttonUnload='buttonUnload' buttonCancel='buttonCancel' buttonOk='buttonOk' "
               "textLeft='textLeft' textRight='textRight' volumeHolster='volumeHolster' volumeBar='volumeBar' volumeBarDelta='volumeBarDelta'/>"
               "<List Name='listLeft' Size='100,100'/><List Name='listRight' Size='100,100'/>"
               "<Button Name='buttonLoad'/><Button Name='buttonUnload'/><Button Name='buttonCancel'/><Button Name='buttonOk'/>"
               "<Text Name='textLeft'/><Text Name='textRight'/>"
               "<Page Name='volumeHolster' Location='300,10' Size='20,100'/><Page Name='volumeBar' Location='300,10' Size='20,0'/><Page Name='volumeBarDelta' Location='300,10' Size='20,0'/>"
               "</Page></Page></Page>";
    }

    // ---- the scripted host -------------------------------------------------------------------------------------------------------------------------------------------------------
    class ScriptedHost : public SwgCuiDroidCommandHost
    {
    public:
        ScriptedHost() : player(nullptr), bank(nullptr), sendResult(true) {}
        ClientObject *player;
        ClientObject *bank;
        std::vector<std::string> commands;
        bool sendResult;
        std::vector<Programming> sent;

        ClientObject *getPlayerCreature() override { return player; }
        ClientObject *getPlayerBank() override { return bank; }
        const std::vector<std::string> &getPlayerCommands() override { return commands; }
        bool playerHasCommand(const std::string &name) override
        {
            for (size_t i = 0; i < commands.size(); ++i)
                if (commands[i] == name)
                    return true;
            return false;
        }
        bool sendProgramming(const Programming &p) override
        {
            sent.push_back(p);
            return sendResult;
        }
    };
}

#endif
