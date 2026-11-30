// ImageDesignerTestSupport.h -- TEST-ONLY helpers of the image designer tests: the process environment (object / creature install, slot definitions, localization, shared game
// config), real CreatureObjects, a page loader that knows the widgets of the image designer pages (with a stand-in for the 3D viewer widget), the recording host and the
// SwgCuiCreationHost / SwgCuiCustomizationHost services the REAL SwgCuiAvatarCustomizationBase (the designer window's base class) reaches.
#ifndef SWG_TESTS_IMAGEDESIGNER_SUPPORT_H
#define SWG_TESTS_IMAGEDESIGNER_SUPPORT_H

#include "AbstractFile.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "CellProperty.h"
#include "ConfigFile.h"
#include "ConfigSharedGame.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiMediator.h"
#include "Fatal.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "SharedImageDesignerManager.h"
#include "SlotIdManager.h"
#include "SwgCuiAvatarCustomizationBase.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiImageDesignerDesigner.h"
#include "SwgCuiImageDesignerHost.h"
#include "SwgCuiImageDesignerViewer.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIFontCharacter.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UIVolumePage.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "WorldControllerMessages.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace IdTest
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }
    inline Unicode::String U(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string localized(const StringId &id) { return N(id.localize()); }

    // ---- localization: every table is missing, so StringId::localize gives "[table]:text"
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

    // ---- the process environment of the creature tests (an in-memory IFF provider with the slot definitions; "hair" is a slot of the 2005 creature)
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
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
    inline MemoryProvider &provider() { static MemoryProvider p; return p; }
    inline void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }
    inline void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hair", "hair");
        addSlot(slots, "hold_r", "hold_r");
        provider().files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&provider());
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        CreatureBuildingInstall::installCreatureBuilding();
        installLocalization();
    }

    // ---- creatures as the server sends them: package 3 (tangible + creature tail with the nine attribute wounds), package 4 (with the skill mods)
    inline void putWide(Archive::ByteStream &s, const char *text) { Archive::put(s, Unicode::narrowToWide(std::string(text))); }
    inline void putTano3(Archive::ByteStream &s)
    {
        Archive::put(s, static_cast<uint16_t>(18));
        Archive::put(s, 1.0f);
        Archive::put(s, std::string("obj_n"));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string("creature"));
        putWide(s, "Test Creature");
        Archive::put(s, static_cast<int32_t>(1));
        Archive::put(s, std::string(""));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<int32_t>(0));
        Archive::put(s, static_cast<int32_t>(0));
        Archive::put(s, static_cast<int32_t>(100));
        Archive::put(s, static_cast<uint8_t>(1));
    }
    inline void putCreo3Tail(Archive::ByteStream &s, const std::vector<int> &wounds)
    {
        Archive::put(s, static_cast<uint8_t>(0));          // server posture
        Archive::put(s, static_cast<uint8_t>(0));          // rank
        put(s, NetworkId(0));                              // master
        Archive::put(s, 1.0f);                             // scale
        Archive::put(s, static_cast<int32_t>(0));          // shock wounds
        Archive::put(s, static_cast<uint64_t>(0));         // states
        Archive::put(s, static_cast<uint32_t>(wounds.size()));
        Archive::put(s, static_cast<uint32_t>(0));
        for (size_t i = 0; i < wounds.size(); ++i)
            Archive::put(s, static_cast<int32_t>(wounds[i]));
    }
    inline void putCreo4(Archive::ByteStream &s, const std::map<std::string, int> &skillMods)
    {
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));         // attributeBonus: empty vector
        Archive::put(s, static_cast<uint32_t>(skillMods.size()));
        Archive::put(s, static_cast<uint32_t>(0));         // skillMods: baseline command count
        for (std::map<std::string, int>::const_iterator i = skillMods.begin(); i != skillMods.end(); ++i)
        {
            Archive::put(s, static_cast<uint8_t>(0));      // ADD
            Archive::put(s, i->first);
            Archive::put(s, static_cast<int32_t>(i->second));
            Archive::put(s, static_cast<int32_t>(0));
        }
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, 5.0f);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.5f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
    }

    struct Creature
    {
        ClientCreatureObjectTemplate *tmpl;
        CreatureObject *object;
    };
    inline std::vector<Creature> &allCreatures() { static std::vector<Creature> v; return v; }
    // a real CreatureObject with the given network id, attribute wounds and skill mods (template name "object/creature/player/shared_<name>.iff")
    inline CreatureObject *makeCreature(int64_t id, const std::map<std::string, int> &skillMods = std::map<std::string, int>(), const std::vector<int> &wounds = std::vector<int>(9, 0),
                                        const char *templateName = "object/creature/player/shared_human_male.iff")
    {
        Creature c;
        c.tmpl = new ClientCreatureObjectTemplate(templateName);
        Object *o = c.tmpl->createObject();
        c.object = dynamic_cast<CreatureObject *>(o);
        Archive::ByteStream shared;
        putTano3(shared);
        putCreo3Tail(shared, wounds);
        Archive::ReadIterator ri = shared.begin();
        c.object->beginBaselines();
        c.object->applyBaselines(ClientObject::PI_shared, ri);
        Archive::ByteStream np;
        putCreo4(np, skillMods);
        ri = np.begin();
        c.object->applyBaselines(ClientObject::PI_clientServerNp, ri);
        c.object->endBaselines();
        c.object->setNetworkId(NetworkId(id));
        allCreatures().push_back(c);
        return c.object;
    }

    // deletes a creature made by makeCreature (the object first, then its template)
    inline void destroyCreature(CreatureObject *c)
    {
        std::vector<Creature> &v = allCreatures();
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (v[i].object == c)
            {
                delete v[i].object;
                delete v[i].tmpl;
                v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
                return;
            }
        }
    }

    // ---- UI: a styled text box (the caret code of UITextbox needs a style), a 3D viewer stand-in, the loader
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
    class StyledTextbox : public UITextbox
    {
    public:
        StyledTextbox() { SetStyle(sharedTextboxStyle()); SetSize(UISize(200, 20)); }
        virtual UIBaseObject *Clone() const { return new StyledTextbox; }
        virtual ~StyledTextbox() {}
    };

    // CuiWidget3dObjectListViewer as the recipient window uses it: records every call
    class FakeViewer : public UIPage, public SwgCuiImageDesignerViewer
    {
    public:
        FakeViewer() : pitch(0.25f), yaw(0.5f), object(nullptr) {}
        virtual const char *GetTypeName() const { return "Viewer"; }
        virtual UIBaseObject *Clone() const { return new FakeViewer; }
        virtual UIWidget &widget() { return *this; }
        virtual float getCameraPitch() const { return pitch; }
        virtual float getCameraYaw() const { return yaw; }
        virtual void setCameraPitch(float f) { pitch = f; log.push_back("pitch:" + std::to_string(static_cast<int>(f * 100))); }
        virtual void setCameraYaw(float f, bool b) { yaw = f; log.push_back(std::string("yaw:") + std::to_string(static_cast<int>(f * 100)) + (b ? ":1" : ":0")); }
        virtual void setPaused(bool b) { log.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void addObject(Object &o) { object = &o; log.push_back("addObject"); }
        virtual void setCameraLookAtBone(const std::string &s) { log.push_back("lookAtBone:" + s); }
        virtual void setFitDistanceFactor(float f) { log.push_back("fit:" + std::to_string(static_cast<int>(f * 100))); }
        virtual void setCameraCompensateScale(bool b) { log.push_back(std::string("compensateScale:") + (b ? "1" : "0")); }
        virtual void setViewDirty(bool b) { log.push_back(std::string("viewDirty:") + (b ? "1" : "0")); }
        virtual void setCameraLookAtBoneDirty(bool b) { log.push_back(std::string("lookAtBoneDirty:") + (b ? "1" : "0")); }
        virtual void setAutoZoomOutOnly(bool b) { log.push_back(std::string("autoZoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraForceTarget(bool b) { log.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { log.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        virtual void recomputeZoom() { log.push_back("recomputeZoom"); }
        float pitch, yaw;
        Object *object;
        std::vector<std::string> log;
        virtual ~FakeViewer() {}
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Textbox", &m_styledTextbox);
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Sliderbar", &m_slider);
            AddToken("Composite", &m_composite);
            AddToken("Viewer", &m_viewer);
            AddToken("VolumePage", &m_volumePage);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<StyledTextbox> m_styledTextbox;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<FakeViewer> m_viewer;
        UIStandardLoader<UIVolumePage> m_volumePage;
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

    // ---- the page documents of the two windows.  The recipient's CodeData is empty (the mediator finds its widgets by name); the designer's has the holo emote check boxes, the stat
    // migration check box and, since, the widgets of the REAL base class (SwgCuiAvatarCustomizationBase): the group tabs, the hair styles, the morph sliders (three
    // pages per direction, the horizontal ones with the designer's "Overlay" black out), the two colour pickers and the 3D view.
    inline std::string recipientPageXml(const char *name)
    {
        return std::string("<Page Name='") + name + "' Size='400,300'><Data Name='CodeData'/>"
               "<Viewer Name='viewerBefore'/><Viewer Name='viewerAfter'/><Button Name='buttonReject'/><Button Name='buttonAccept'/>"
               "<Text Name='labelTimeLeft'/><Text Name='labelAcceptedByDesigner'/><Text Name='labelCost'/><Text Name='labelDoingStatMigration'/><Text Name='labelPurchasedHoloEmotes'/>"
               "<Textbox Name='paymentTextBox'/><Checkbox Name='bodyCheckBox'/><Checkbox Name='faceCheckBox'/><Composite Name='dataComposite'/><Text Name='caption'/></Page>";
    }
    inline std::string recipientDocument() { return "<Page Name='top' Size='800,600'>" + recipientPageXml("rec") + "</Page>"; }

    inline std::string designerPageXml(const char *name)
    {
        std::string doc = std::string("<Page Name='") + name + "' Size='400,300'><Data Name='CodeData' parameterDataFolder='ui_cust' compositeGroups='compositeGroups'"
                          " sampleGroupButton='sampleGroupButton' hairVolumePage='hairVolumePage' pageMorph='pageMorph' pageHair='pageHair' compositeColorPicker='compositeColorPicker'"
                          " textCurrentGroup='textCurrentGroup' sampleHairBox='sampleHairBox' viewer='viewer'";
        for (int i = 0; i < SwgCuiImageDesignerDesigner::c_holoEmoteCount; ++i)
        {
            const std::string n = SwgCuiImageDesignerDesigner::getHoloEmoteName(i);
            doc += " " + n + "='g" + std::to_string(i) + "." + n + "'";
        }
        doc += " checkboxDoStatMigration='gm.checkboxDoStatMigration'/>";
        doc += "<Text Name='timeRemaining'/><Button Name='buttonCancel'/><Button Name='buttonRevert'/><Button Name='buttonCommit'/><Textbox Name='costTextBox'/><Text Name='offeredMoney'/>";
        for (int i = 0; i < SwgCuiImageDesignerDesigner::c_holoEmoteCount; ++i)
        {
            const std::string n = SwgCuiImageDesignerDesigner::getHoloEmoteName(i);
            doc += "<Page Name='g" + std::to_string(i) + "'><Checkbox Name='" + n + "' holoemote='" + n + "'/><Page Name='Overlay' Visible='false'/></Page>";
        }
        doc += "<Page Name='gm'><Checkbox Name='checkboxDoStatMigration'/><Page Name='Overlay' Visible='false'/></Page>";
        doc += "<Page Name='overlaymorphpage'/>";
        for (int i = 1; i <= 7; ++i)
            doc += "<Page Name='overlayslider" + std::to_string(i) + "'/>";
        doc += "<Page Name='overlaycolorpicker0'/><Page Name='overlaycolorpicker1'/><Page Name='overlayhairpage'/><Text Name='nameText'/>";
        doc += "<Composite Name='compositeGroups' Size='200,300'/><Button Name='sampleGroupButton' Size='100,20'/><VolumePage Name='hairVolumePage' Size='300,100' CellSize='48,32'/>";
        doc += "<Page Name='pageMorph' Size='300,200'><Page Name='h' Size='300,100'>";
        doc += "<Page Name='m0' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/><Page Name='Overlay' Visible='false'/></Page>";
        doc += "<Page Name='m1' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/><Page Name='Overlay' Visible='false'/></Page>";
        doc += "<Page Name='m2' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/><Page Name='Overlay' Visible='false'/></Page></Page>";
        doc += "<Page Name='v' Size='300,100'><Page Name='m0' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/></Page></Page></Page>";
        doc += "<Page Name='pageHair' Size='300,100'/><Composite Name='compositeColorPicker' Size='300,100'>";
        doc += "<Page Name='picker0' Size='100,50'><Data Name='CodeData' volumePage='volumePage'/><VolumePage Name='volumePage' Size='100,40'/><Page Name='Overlay' Visible='false'/></Page>";
        doc += "<Page Name='picker1' Size='100,50'><Data Name='CodeData' volumePage='volumePage'/><VolumePage Name='volumePage' Size='100,40'/><Page Name='Overlay' Visible='false'/></Page></Composite>";
        doc += "<Text Name='textCurrentGroup'/><Viewer Name='sampleHairBox'/><Viewer Name='viewer'/>";
        doc += "</Page>";
        return doc;
    }
    inline std::string designerDocument() { return "<Page Name='top' Size='800,600'>" + designerPageXml("des") + "</Page>"; }

    // ---- the recording host
    struct SentMessage
    {
        int messageId;
        int64_t sender;
        ImageDesignChangeFields fields;
    };
    struct HairCall
    {
        CreatureObject *doll;
        TangibleObject *hair;
        bool deleteOld;
    };
    struct TestHost : public SwgCuiImageDesignerHost
    {
        TestHost() : player(nullptr), playerObject(nullptr), singlePlayer(false), now(5000), cash(0), bank(0), hasNovice(true), nextDoll(0) {}
        CreatureObject *player;
        Object *playerObject;
        bool singlePlayer;
        int now;
        int cash, bank;
        bool hasNovice;
        std::set<CreatureObject *> inCombat;
        std::vector<CreatureObject *> dolls;
        size_t nextDoll;
        std::vector<SentMessage> sent;
        std::vector<std::string> systemMessages, infoBoxes, log;
        std::vector<HairCall> hairCalls;
        std::vector<CreatureObject *> destroyed, detail;

        virtual Object *getPlayer() { return playerObject ? playerObject : player; }
        virtual CreatureObject *getPlayerCreature() { return player; }
        virtual bool getSinglePlayer() { return singlePlayer; }
        virtual int getRealSystemTime() { return now; }
        virtual CreatureObject *duplicateCreatureWithClothesAndCustomization(CreatureObject &) { return nextDoll < dolls.size() ? dolls[nextDoll++] : nullptr; }
        virtual void replaceHair(CreatureObject &doll, TangibleObject *hair, bool deleteOld) { HairCall c = {&doll, hair, deleteOld}; hairCalls.push_back(c); }
        virtual void destroyDoll(CreatureObject *doll) { destroyed.push_back(doll); }
        virtual void setDollMaximumDetail(CreatureObject &doll) { detail.push_back(&doll); }
        virtual bool isInCombat(CreatureObject &c) { return inCombat.count(&c) != 0; }
        virtual void showInfoBox(const Unicode::String &text) { infoBoxes.push_back(N(text)); }
        virtual void sendSystemMessage(const Unicode::String &text, bool) { systemMessages.push_back(N(text)); }
        virtual bool getPlayerMoney(int &c, int &b) { c = cash; b = bank; return true; }
        virtual bool hasNoviceImageDesignerSkill(CreatureObject &) { return hasNovice; }
        virtual void sendImageDesignMessage(Object &sender, int messageId, ImageDesignChangeFields const &fields)
        {
            SentMessage m = {messageId, sender.getNetworkId().getValue(), fields};
            sent.push_back(m);
        }
    };

    // the services the REAL SwgCuiAvatarCustomizationBase reaches: the 3D viewer of the designer page is a FakeViewer, the objects are the real Objects.  Every viewer
    // call the base class makes is recorded in baseEvents() ("add", "clear", "paused:0" ...).
    inline std::vector<std::string> &baseEvents() { static std::vector<std::string> e; return e; }
    inline FakeViewer *fakeViewerOf(void *widget) { return widget ? dynamic_cast<FakeViewer *>(static_cast<UIWidget *>(widget)) : nullptr; }
    inline Object *objectOf(void *handle) { return static_cast<Object *>(handle); }
    inline void resetBaseHooks()
    {
        SwgCuiCreationHost::reset();
        SwgCuiCustomizationHost::reset();
        baseEvents().clear();
    }
    inline void installBaseHooks()
    {
        resetBaseHooks();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        SwgCuiCustomizationHost::Services &c = SwgCuiCustomizationHost::services();
        h.viewerAddObject = [](void *w, void *o) { if (FakeViewer *const v = fakeViewerOf(w)) { v->object = objectOf(o); baseEvents().push_back("add"); } };
        h.viewerClearObjects = [](void *w) { if (FakeViewer *const v = fakeViewerOf(w)) { v->object = nullptr; baseEvents().push_back("clear"); } };
        h.viewerSetPaused = [](void *w, bool paused) { if (fakeViewerOf(w)) baseEvents().push_back(paused ? "paused:1" : "paused:0"); };
        h.resetRotateTranslate = [](void *) {};
        h.getObjectTemplateName = [](const void *o) -> std::string { return o ? static_cast<const Object *>(o)->getObjectTemplateName() : std::string(); };
        h.destroyCreature = [](void *) { baseEvents().push_back("destroyCreature"); };
        c.isViewerWidget = [](const UIBaseObject *w) { return dynamic_cast<const FakeViewer *>(w) != nullptr; };
        c.viewerGetLastObject = [](const void *w) -> void * { const FakeViewer *const v = w ? dynamic_cast<const FakeViewer *>(static_cast<const UIWidget *>(w)) : nullptr; return v ? v->object : nullptr; };
        c.isCreature = [](void *o) { return dynamic_cast<CreatureObject *>(objectOf(o)) != nullptr; };
        c.fetchCustomizationData = [](void *o) -> CustomizationData * { return o ? TangibleCustomization::fetchCustomizationData(*objectOf(o)) : nullptr; };
        c.getObjectInSlot = [](void *o, const std::string &slot) -> void * { CreatureObject *const creature = dynamic_cast<CreatureObject *>(objectOf(o)); return creature ? static_cast<Object *>(creature->getObjectInSlot(slot.c_str())) : nullptr; };
        c.getNetworkId = [](const void *o) { return o ? static_cast<const Object *>(o)->getNetworkId() : NetworkId(); };
    }
}

#endif
