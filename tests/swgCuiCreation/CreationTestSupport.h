// CreationTestSupport.h -- TEST-ONLY helpers of the character creation tests: a page loader that knows the REAL widgets the creation pages use (Page, Button, Text
// Textbox, Checkbox, Image, Data, DataSource, ComboBox, List, Table, TabbedPane, VolumePage) plus a stand-in for the 3D viewer widget (CuiWidget3dObjectListViewer is
// not implemented), and a scripted world behind SwgCuiCreationHost / SwgCuiLoginHost (creatures as plain structs, a recording viewer / turntable, captured network
// messages).
#ifndef SWG_TESTS_SWGCUICREATION_SUPPORT_H
#define SWG_TESTS_SWGCUICREATION_SUPPORT_H

#include "CharacterMessages.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiLoginHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataLoaders.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UIList.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIVolumePage.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace CreationTest
{
    inline std::vector<std::string> &events()
    {
        static std::vector<std::string> e;
        return e;
    }
    inline void record(const std::string &s) { events().push_back(s); }
    inline std::string joined()
    {
        std::string s;
        for (size_t i = 0; i < events().size(); ++i)
            s += (i ? "," : "") + events()[i];
        return s;
    }

    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }
    inline Unicode::String U(const char *s) { return Unicode::narrowToWide(std::string(s)); }
    inline std::string UN(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    // CuiWidget3dObjectListViewer stand-in
    class TestViewer : public UIUnknown
    {
    public:
        virtual const char *GetTypeName() const { return "Viewer"; }
        virtual UIBaseObject *Clone() const { return new TestViewer; }
        virtual ~TestViewer() {}
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader() { AddToken("Viewer", &m_viewer); }

    private:
        UIStandardLoader<TestViewer> m_viewer;
    };

    inline void registerLoaders()
    {
        UIDataLoaders::registerAll();
        UIMenuSetup::install();
        UIVolumePage::registerLoader();
    }

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        registerLoaders();
        TestLoader *loader = new TestLoader;
        UILoader::UIObjectList tops;
        if (!loader->LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // a creature of the scripted world
    struct FakeCreature
    {
        std::string templateName;           // shared name
        Unicode::String name;
        float scale = 1.0f;
        bool hasCustomization = true;
        std::string customization;
        FakeCreature *hair = nullptr;
        std::vector<std::string> skills;
        int attributes[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        bool destroyed = false;
        bool concluded = false;
        bool detailsAvailable = true;
        float radius = 1.0f;
        std::string setupProfession;
        std::string emote;
        int id = 0;
    };

    // a copy of the fields of a sent ClientCreateCharacter (the message class cannot be copied)
    struct CreateRecord
    {
        std::u16string name;
        std::string appearanceData, raceTemplate, startingLocation, hairTemplate, hairData, profession;
        bool jedi = false;
        float height = 0.0f;
        std::u16string biography;
        bool newbie = false;
    };

    struct World
    {
        std::vector<FakeCreature *> all;
        std::vector<const GameNetworkMessage *> sent;       // pointers are only valid inside the send call: the world copies what the tests read
        std::vector<CreateRecord> createMessages;
        std::vector<std::string> randomNameRequests;
        std::string loginUser = "acct";
        std::string clusterName = "TestCluster";
        bool newbieTutorial = false;
        int duplicates = 0;
        std::vector<void *> viewerObjects;
        std::vector<std::string> viewerLog;
        std::vector<void *> turntableObjects;
        int turntableCurrent = -1;
        float lookAt[3] = { 0, 0, 0 };
        std::vector<std::string> transitions;

        FakeCreature *make(const char *templateName)
        {
            FakeCreature *c = new FakeCreature;
            c->templateName = templateName;
            c->id = static_cast<int>(all.size()) + 1;
            all.push_back(c);
            return c;
        }
    };

    inline World *&worldPtr()
    {
        static World *w = nullptr;
        return w;
    }

    inline FakeCreature *C(const void *p) { return const_cast<FakeCreature *>(static_cast<const FakeCreature *>(p)); }

    // installs the scripted world behind SwgCuiCreationHost / SwgCuiLoginHost (both are reset first)
    inline void installWorld(World &w)
    {
        worldPtr() = &w;
        SwgCuiLoginHost::reset();
        SwgCuiCreationHost::reset();
        SwgCuiLoginHost::Services &l = SwgCuiLoginHost::services();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        l.send = [](const GameNetworkMessage &m, bool reliable) {
            World &world = *worldPtr();
            if (const ClientCreateCharacter *c = dynamic_cast<const ClientCreateCharacter *>(&m))
            {
                CreateRecord r;
                r.name = c->getCharacterName();
                r.appearanceData = c->getAppearanceData();
                r.raceTemplate = c->getRaceTemplate();
                r.startingLocation = c->getStartingLocation();
                r.hairTemplate = c->getHairTemplate();
                r.hairData = c->getHairData();
                r.profession = c->getProfession();
                r.jedi = c->getJedi();
                r.height = c->getHeight();
                r.biography = c->getBiography();
                r.newbie = c->getUseNewbieTutorial();
                world.createMessages.push_back(r);
                record(std::string("send:ClientCreateCharacter") + (reliable ? "" : "(unreliable)"));
            }
            else if (const ClientRandomNameRequest *r = dynamic_cast<const ClientRandomNameRequest *>(&m))
            {
                world.randomNameRequests.push_back(r->getRaceTemplate());
                record("send:ClientRandomNameRequest");
            }
            else
                record("send:other");
        };
        l.getLoginUserName = []() { return worldPtr()->loginUser; };
        l.startTransition = [](const std::string &from, const std::string &to) { record("transition:" + from + ">" + to); };
        l.signalTransitionReady = [](const std::string &name) { record("ready:" + name); };
        l.setCharacterSelectedFlag = [](bool b) { record(std::string("selectedFlag:") + (b ? "1" : "0")); };
        l.disconnectConnectionServer = []() { record("disconnectConnectionServer"); };

        h.getObjectTemplateName = [](const void *c) { return C(c)->templateName; };
        h.getObjectName = [](const void *c) { return C(c)->name; };
        h.setObjectName = [](void *c, const Unicode::String &n) { C(c)->name = n; };
        h.getScaleFactor = [](const void *c) { return C(c)->scale; };
        h.setScaleFactor = [](void *c, float s) { C(c)->scale = s; };
        h.getCustomization = [](const void *c, std::string &s) {
            if (!C(c)->hasCustomization)
                return false;
            s = C(c)->customization;
            return true;
        };
        h.setCustomization = [](void *c, const std::string &s) { C(c)->customization = s; C(c)->hasCustomization = true; };
        h.getHairObject = [](const void *c) -> void * { return C(c)->hair; };
        h.copyHair = [](void *src, void *dst) {
            record("copyHair");
            C(dst)->hair = C(src)->hair;
        };
        h.createCreatureLike = [](const void *base) -> void * {
            World &world = *worldPtr();
            ++world.duplicates;
            FakeCreature *c = world.make(C(base)->templateName.c_str());
            return c;
        };
        h.alterCreature = [](void *, float seconds) { record(std::string("alter:") + (seconds >= 0.1f && seconds <= 3.0f ? "ok" : "range")); return true; };
        h.concludeCreature = [](void *c) { C(c)->concluded = true; };
        h.areAllDetailLevelsAvailable = [](void *c) { return C(c)->detailsAvailable; };
        h.destroyCreature = [](void *c) { C(c)->destroyed = true; };
        h.resetRotateTranslate = [](void *) { record("resetRT"); };
        h.copyObjectScale = [](void *, const void *) {};
        h.getAppearanceSphereRadius = [](const void *c) { return C(c)->radius; };
        h.createCreature = [](const std::string &t) -> void * { return worldPtr()->make(t.c_str()); };
        h.setupPlayer = [](void *c, const std::string &profession) { C(c)->setupProfession = profession; };
        h.getSkillNames = [](const void *c) { return C(c)->skills; };
        h.getAttribute = [](const void *c, int i) { return C(c)->attributes[i]; };
        h.randomReal = [](float lo, float) { return lo; };
        h.getDefaultStartLocation = []() { return std::string("bestine"); };
        h.getUseNewbieTutorial = []() { return worldPtr()->newbieTutorial; };
        h.setUseNewbieTutorial = [](bool b) { worldPtr()->newbieTutorial = b; };
        h.getCentralServerName = []() { return worldPtr()->clusterName; };
        h.getPlayerName = []() { return std::string("player"); };

        h.viewerAddObject = [](void *, void *o) { worldPtr()->viewerObjects.push_back(o); worldPtr()->viewerLog.push_back("add"); };
        h.viewerRemoveObject = [](void *, void *o) {
            World &world = *worldPtr();
            for (size_t i = 0; i < world.viewerObjects.size(); ++i)
                if (world.viewerObjects[i] == o)
                {
                    world.viewerObjects.erase(world.viewerObjects.begin() + static_cast<long>(i));
                    break;
                }
            world.viewerLog.push_back("remove");
        };
        h.viewerClearObjects = [](void *) { worldPtr()->viewerObjects.clear(); worldPtr()->viewerLog.push_back("clear"); };
        h.viewerSetPaused = [](void *, bool p) { worldPtr()->viewerLog.push_back(p ? "paused" : "unpaused"); };
        h.viewerSetViewDirty = [](void *, bool) { worldPtr()->viewerLog.push_back("dirty"); };
        h.viewerSetCameraForceTarget = [](void *, bool b) { worldPtr()->viewerLog.push_back(b ? "force" : "unforce"); };
        h.viewerRecomputeZoom = [](void *) { worldPtr()->viewerLog.push_back("zoom"); };
        h.viewerSetCameraLookAt = [](void *, float x, float y, float z) { worldPtr()->lookAt[0] = x; worldPtr()->lookAt[1] = y; worldPtr()->lookAt[2] = z; };
        h.turntableCreate = [](void *) -> void * { static int token; return &token; };
        h.turntableDestroy = [](void *) {};
        h.turntableArrange = [](void *) { record("arrange"); };
        h.turntableTurnTo = [](void *, int index, bool sound) {
            worldPtr()->turntableCurrent = index;
            record(std::string("turnTo:") + std::to_string(index) + (sound ? "s" : ""));
        };
        h.turntableGetCurrentObject = [](void *) -> void * {
            World &world = *worldPtr();
            const int i = world.turntableCurrent;
            return i >= 0 && i < static_cast<int>(world.turntableObjects.size()) ? world.turntableObjects[static_cast<size_t>(i)] : nullptr;
        };
    }

    inline std::string widestr(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
}

#endif
