// CuiIconsTestSupport.h -- TEST-ONLY helpers of the icon manager tests: a scripted CuiIconHost, a recording icon viewer, and a small UI tree behind the UIManager root.
#ifndef SWG_TESTS_CUIICONS_SUPPORT_H
#define SWG_TESTS_CUIICONS_SUPPORT_H

#include "CuiIconHost.h"
#include "CuiIconManagerCallback.h"
#include "CuiIconViewer.h"
#include "Object.h"
#include "UIButtonStyle.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRectangleStyle.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace CuiIconsTest
{
    inline Unicode::String W(const char *s) { return Unicode::narrowToWide(s); }
    inline std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    // the world the icon manager asks about
    class ScriptedHost : public CuiIconHost
    {
    public:
        ScriptedHost() : player(nullptr), rotate(false), cursor(nullptr), createCount(0), created(nullptr), spriteAppearance(false) {}

        const Object *player;
        bool rotate;
        std::map<std::string, uint32_t> socialIds;       // command name -> social id
        std::map<uint32_t, std::string> socialNames;     // social id -> canonical name
        Unicode::String moodCommand = Unicode::narrowToWide("mood");
        std::map<std::string, uint32_t> moods;           // lower case localized name -> mood id
        std::map<uint32_t, std::string> moodNames;       // mood id -> canonical name
        std::map<std::string, uint32_t> commandGroups;   // command name -> display group
        std::map<std::string, std::string> macroIcons;   // macro name -> icon name
        std::set<std::string> combatCommands;
        UICursor *cursor;
        std::vector<std::string> log;

        struct Description { bool ok; Unicode::String header, desc, attribs; };
        std::map<int64_t, Description> descriptions;     // network id -> description (a lastUpdate of 0 is "older")
        Description draft;

        int createCount;
        CuiIconViewer *created;
        bool spriteAppearance;

        virtual const Object *getPlayerCreature() { return player; }
        virtual bool getRotateInventoryObjects() { return rotate; }
        virtual uint32_t getSocialIdForCommandName(const std::string &name)
        {
            std::map<std::string, uint32_t>::const_iterator it = socialIds.find(name);
            return it == socialIds.end() ? 0 : it->second;
        }
        virtual bool getSocialNameByType(uint32_t type, std::string &name)
        {
            std::map<uint32_t, std::string>::const_iterator it = socialNames.find(type);
            if (it == socialNames.end())
                return false;
            name = it->second;
            return true;
        }
        virtual const Unicode::String &getMoodCommand() { return moodCommand; }
        virtual uint32_t getMoodByName(const Unicode::String &localizedName)
        {
            std::map<std::string, uint32_t>::const_iterator it = moods.find(Unicode::toLower(Unicode::wideToNarrow(localizedName)));
            return it == moods.end() ? 0 : it->second;
        }
        virtual bool getMoodCanonicalName(uint32_t id, std::string &name)
        {
            std::map<uint32_t, std::string>::const_iterator it = moodNames.find(id);
            if (it == moodNames.end())
                return false;
            name = it->second;
            return true;
        }
        virtual bool getCommandDisplayGroup(const std::string &name, uint32_t &group)
        {
            std::map<std::string, uint32_t>::const_iterator it = commandGroups.find(name);
            if (it == commandGroups.end())
                return false;
            group = it->second;
            return true;
        }
        virtual bool findMacroIcon(const std::string &name, std::string &icon)
        {
            std::map<std::string, std::string>::const_iterator it = macroIcons.find(name);
            if (it == macroIcons.end())
                return false;
            icon = it->second;
            return true;
        }
        virtual bool isCombatCommand(const std::string &name) { return combatCommands.count(name) != 0; }
        virtual UICursor *findDefaultCursor(const ClientObject &) { log.push_back("cursor"); return cursor; }
        virtual bool formatDescriptionIfNewer(const NetworkId &id, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool minimal, int &lastUpdate)
        {
            log.push_back(std::string("describe:") + (minimal ? "min" : "full"));
            std::map<int64_t, Description>::const_iterator it = descriptions.find(id.getValue());
            if (it == descriptions.end() || !it->second.ok || lastUpdate >= 7)
                return false;
            header = it->second.header;
            desc = it->second.desc;
            attribs = it->second.attribs;
            lastUpdate = 7;
            return true;
        }
        virtual bool formatDraftSchematicDescriptionIfNewer(ClientObject &, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs, bool, int &lastUpdate)
        {
            log.push_back("draft");
            if (!draft.ok || lastUpdate >= 7)
                return false;
            header = draft.header;
            desc = draft.desc;
            attribs = draft.attribs;
            lastUpdate = 7;
            return true;
        }
        virtual bool hasSpriteAppearance(const Object &) { return spriteAppearance; }
        virtual CuiIconViewer *createObjectListViewer() { ++createCount; return created; }
    };

    // a page that records everything the icon manager does to the viewer
    class RecordingViewer : public UIPage, public CuiIconViewer
    {
    public:
        RecordingViewer() : object(nullptr), overlay(nullptr), cursor(nullptr), customDragWidget(nullptr), cursorSets(0), overlaySets(0) { texts[0] = texts[1] = false; }

        virtual UIWidget &widget() { return *this; }
        virtual Object *getLastObject() const { return object; }
        virtual void addObject(Object &o) { object = &o; calls.push_back("addObject"); }
        virtual void setText(TextOrigin origin, const Unicode::String &t, const UIColor &color)
        {
            shown[origin] = t;
            shownColor[origin] = color;
            texts[origin] = true;
            ++textSets[origin];
        }
        virtual void setOverlay(UIRectangleStyle *o) { overlay = o; ++overlaySets; }
        virtual void setMouseCursor(UICursor *c) { cursor = c; ++cursorSets; }
        virtual void setCustomDragWidget(CuiIconViewer *d) { customDragWidget = d; calls.push_back("customDrag"); }
        virtual void setAlterObjects(bool b) { calls.push_back(std::string("alter:") + (b ? "1" : "0")); }
        virtual void setCameraPitch(float f) { pitch = f; calls.push_back("pitch"); }
        virtual void setCameraLookAtCenter(bool b) { calls.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { calls.push_back(std::string("dragYaw:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float f) { rotateSpeed = f; calls.push_back("rotate"); }
        virtual void setCameraLodBias(float f) { lodBias = f; calls.push_back("lodBias"); }
        virtual void setCameraForceTarget(bool b) { calls.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setAutoZoomOutOnly(bool b) { calls.push_back(std::string("zoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObj(bool b) { calls.push_back(std::string("transformToObj:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { calls.push_back(std::string("lodBiasOverride:") + (b ? "1" : "0")); }
        virtual void setDrawName(bool b) { calls.push_back(std::string("drawName:") + (b ? "1" : "0")); }
        virtual void setFitDistanceFactor(float f) { calls.push_back("fitDistanceFactor:" + std::to_string(f)); }

        // the duplicate the icon manager makes for the drag widget (UIBaseObject::DuplicateObject -> Clone)
        virtual UIBaseObject *Clone() const { RecordingViewer *c = new RecordingViewer; c->pitch = pitch; return c; }

        Object *object;
        UIRectangleStyle *overlay;
        UICursor *cursor;
        CuiIconViewer *customDragWidget;
        Unicode::String shown[2];
        UIColor shownColor[2];
        bool texts[2];
        int textSets[2] = {0, 0};
        int cursorSets, overlaySets;
        float pitch = 0.0f, rotateSpeed = -1.0f, lodBias = 0.0f;
        std::vector<std::string> calls;
    };

    class TextCallback : public CuiIconManagerCallback
    {
    public:
        TextCallback() : tooltips(0), cursors(0) {}
        virtual void overrideTooltip(const ClientObject &, Unicode::String &str) const { ++tooltips; str += Unicode::narrowToWide("[cb]"); }
        virtual void overrideCursor(const ClientObject &, UICursor *&c) const { ++cursors; c = nullptr; }
        mutable int tooltips, cursors;
    };

    // the UI tree behind the UIManager root: "/styles.icon.command.<name>" ...
    struct Tree
    {
        UIPage *root;
        Tree() : root(new UIPage)
        {
            root->SetName("root");
            root->Attach(nullptr);
            UIManager::gUIManager().SetRootPage(root);
        }
        ~Tree() { UIManager::gUIManager().SetRootPage(nullptr); }

        UIPage *ensure(const std::string &dotted)
        {
            UIPage *page = root;
            size_t start = 0;
            while (start <= dotted.size())
            {
                size_t dot = dotted.find('.', start);
                const std::string name = dotted.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
                if (!name.empty())
                {
                    UIPage *child = dynamic_cast<UIPage *>(page->GetChild(name.c_str()));
                    if (!child)
                    {
                        child = new UIPage;
                        child->SetName(name);
                        page->AddChild(child);
                    }
                    page = child;
                }
                if (dot == std::string::npos)
                    break;
                start = dot + 1;
            }
            return page;
        }

        template <class T> T *add(const std::string &parentDotted, const std::string &name)
        {
            T *style = new T;
            style->SetName(name);
            ensure(parentDotted)->AddChild(style);
            return style;
        }
    };
}

#endif
