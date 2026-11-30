// CombatHudTestSupport.h -- TEST-ONLY helpers shared by the combat HUD tests: a page loader that knows the REAL widgets the combat HUD pages use (Page,
// Composite, Text, Button, Image, Data) plus a stand-in for the VolumePage widget (this code base has no UIVolumePage yet), a status panel
// stand-in for SwgCuiStatusGround, and a scripted world behind CombatHud::services().
#ifndef SWG_TESTS_COMBATHUD_SUPPORT_H
#define SWG_TESTS_COMBATHUD_SUPPORT_H

#include "CombatHudHost.h"
#include "UnicodeUtils.h"
#include "CuiMediator.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace CombatHudTest
{
    inline UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }
    inline Unicode::String U(const char *s) { return Unicode::narrowToWide(std::string(s)); }

    // UIVolumePage (TUIVolumePage): a page that answers IsA for its type id (the real one lays its children out as a grid; the combat HUD only asks for the page)
    class TestVolumePage : public UIPage
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIVolumePage || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "VolumePage"; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }
        virtual ~TestVolumePage() {}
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
            AddToken("VolumePage", &m_volumePage);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<TestVolumePage> m_volumePage;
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

    // SwgCuiStatusGround stand-in: a mediator that records what SwgCuiTargets asks of it
    class FakeStatus : public CuiMediator, public CombatHud::TargetStatusPanel
    {
    public:
        explicit FakeStatus(UIPage &page) : CuiMediator("FakeStatus", page), target(0), full(false) {}
        virtual CuiMediator *getMediator() { return this; }
        virtual CombatHud::ObjectId getTargetId() { return target; }
        virtual void setTarget(CombatHud::ObjectId id) { target = id; log.push_back("target:" + std::to_string(id)); }
        virtual void setFullStatus(bool on) { full = on; log.push_back(on ? "full1" : "full0"); }
        virtual void setBarsVisible(bool h, bool a, bool m) { log.push_back(std::string("bars:") + (h ? "1" : "0") + (a ? "1" : "0") + (m ? "1" : "0")); }
        virtual void updateNow() { log.push_back("update0"); }
        CombatHud::ObjectId target;
        bool full;
        std::vector<std::string> log;

    protected:
        virtual ~FakeStatus() {}
    };

    // the scripted world behind CombatHud::services()
    struct World
    {
        World() : player(true), playerCreature(true), space(false), now(100.0f), profanity(false), newbieHall(false), incapacitated(false), incapCount(0),
                  lookAt(0), defender(0), engaged(false), showSystemMessages(true), duration(2.0f), isPlayerHandle(nullptr) {}
        bool player, playerCreature, space;
        float now;
        bool profanity, newbieHall, incapacitated;
        int incapCount;
        CombatHud::ObjectId lookAt, defender;
        bool engaged;
        bool showSystemMessages;
        float duration;
        const void *isPlayerHandle;
        std::map<int64_t, CombatHud::ObjectFacts> facts;
        std::map<int64_t, std::string> names;
        std::vector<std::string> log;
        std::map<std::string, CombatHud::Action *> actions;
        FakeStatus *status = nullptr;
        std::vector<FakeStatus *> statuses;
    };
    inline World *&worldPtr() { static World *w = nullptr; return w; }

    inline void installWorld(World &w)
    {
        worldPtr() = &w;
        CombatHud::reset();
        CombatHud::Services &s = CombatHud::services();
        s.hasPlayer = [] { return worldPtr()->player; };
        s.hasPlayerCreature = [] { return worldPtr()->playerCreature; };
        s.isSpace = [] { return worldPtr()->space; };
        s.getElapsedTime = [] { return worldPtr()->now; };
        s.isProfanityFiltered = [] { return worldPtr()->profanity; };
        s.isPlayerInNewbieHall = [] { return worldPtr()->newbieHall; };
        s.isPlayerIncapacitated = [] { return worldPtr()->incapacitated; };
        s.getPlayerIncapacitationCount = [] { return worldPtr()->incapCount; };
        s.getPlayerLookAtTarget = [] { return worldPtr()->lookAt; };
        s.getPlayerPrimaryDefender = [] { return worldPtr()->defender; };
        s.getIntendedTargetAndCombat = [](CombatHud::ObjectId &id) { id = worldPtr()->defender; return worldPtr()->engaged; };
        s.isPlayerCreature = [](const void *c) { return c == worldPtr()->isPlayerHandle; };
        s.getObjectFacts = [](CombatHud::ObjectId id) {
            std::map<int64_t, CombatHud::ObjectFacts>::const_iterator it = worldPtr()->facts.find(id);
            return it == worldPtr()->facts.end() ? CombatHud::ObjectFacts() : it->second;
        };
        s.getObjectLocalizedName = [](CombatHud::ObjectId id) {
            std::map<int64_t, std::string>::const_iterator it = worldPtr()->names.find(id);
            return it == worldPtr()->names.end() ? Unicode::String() : U(it->second.c_str());
        };
        s.getShowSystemMessages = [] { return worldPtr()->showSystemMessages; };
        s.getSystemMessageDuration = [] { return worldPtr()->duration; };
        s.enqueuePeaceCommand = [] { worldPtr()->log.push_back("peace"); };
        s.performAction = [](const std::string &id) { worldPtr()->log.push_back("action:" + id); };
        s.addAction = [](const std::string &name, CombatHud::Action *a) { worldPtr()->actions[name] = a; worldPtr()->log.push_back("add:" + name); };
        s.removeAction = [](CombatHud::Action *a) {
            for (std::map<std::string, CombatHud::Action *>::iterator it = worldPtr()->actions.begin(); it != worldPtr()->actions.end();)
                if (it->second == a)
                    worldPtr()->actions.erase(it++);
                else
                    ++it;
            worldPtr()->log.push_back("remove");
        };
        s.setCommandIcon = [](UIImage &, const std::string &name) { worldPtr()->log.push_back("icon:" + name); };
        s.createStatusPanel = [](bool, UIPage &page) -> CombatHud::TargetStatusPanel * {
            worldPtr()->status = new FakeStatus(page);
            worldPtr()->statuses.push_back(worldPtr()->status);
            return worldPtr()->status;
        };
    }
}

#endif
